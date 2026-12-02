#include "app/app.h"
#include <opencv2/imgproc.hpp>
#include <chrono>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {void require(bool v,const std::string& message){if(!v)throw std::runtime_error(message);}}
int main(){
 namespace fs=std::filesystem;
 const auto dir=fs::temp_directory_path()/("feature-learning-app-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 try{
  cv::setNumThreads(1);std::string err;
  cv::Mat ref(320,384,CV_8UC3,cv::Scalar(100,185,220));
  for(int y=32;y<300;y+=20)cv::putText(ref,"LABEL 1234567",{24,y},cv::FONT_HERSHEY_SIMPLEX,.45,{25,30,35},1,cv::LINE_AA);
  cv::Mat normal=ref.clone();for(int y=0;y<normal.rows;++y)for(int x=0;x<normal.cols;++x){const double dx=(x-145.)/35,dy=(y-140.)/35;const double d=65*std::exp(-.5*(dx*dx+dy*dy));auto& pixel=normal.at<cv::Vec3b>(y,x);for(int c=0;c<3;++c)pixel[c]=cv::saturate_cast<uchar>(pixel[c]-d);}
  std::string id;
  {
   cd::App app(dir/"frames",dir/"config"/"test.json",dir/"logs");
   require(app.setReferenceFromImage(0,ref,err),err);
   require(!app.state()["cameras_info"][0]["feature_learning_enabled"].get<bool>(),"legacy default");
   require(app.setCamera(0,{{"feature_learning_enabled",true},{"feature_learning_max_tiles",16},{"sensitivity",.8},{"reject_threshold",10},{"min_blob_area",3}},err),err);
   const auto before=app.state()["cameras_info"][0];
   require(!app.setCamera(0,{{"feature_learning_distance",.3},{"feature_learning_max_tiles",2.5}},err),"fractional budget rejected");
   require(app.state()["cameras_info"][0]==before,"invalid update atomic");err.clear();
   auto raw=app.inspectUpload(0,normal,"normal",false,err);require(err.empty(),err);
   require(raw["reject"].get<bool>()&&raw["learning_bbox"].is_object(),"learning source has anomaly");
   auto saved=app.learnRegion(0,{{"version",raw["ver"]}},err);require(err.empty(),err);
   require(saved["features"]["ready"].get<bool>(),saved.dump());id=saved["accepted_cases"][0]["id"];
   require(app.learnRegion(0,{{"version",raw["ver"]}},err)["accepted_cases"][0]["id"]==id,"save retry idempotent");
   auto accepted=app.inspectUpload(0,normal,"accepted",false,err);
   std::cout<<"app accepted: "<<accepted["learning_diagnostics"].dump()<<" raw="<<accepted["raw_anomaly_score"]<<" final="<<accepted["anomaly_score"]<<"\n";
   require(accepted["learning_engine"]=="mobilenetv2-local-v1"&&accepted["learned_normal_matches_count"].get<int>()>0,"feature mode applied");
   require(accepted["anomaly_score"].get<double>()<accepted["raw_anomaly_score"].get<double>(),"raw versus adjusted score");
   auto variant=ref.clone();for(int y=0;y<variant.rows;++y)for(int x=0;x<variant.cols;++x){const double dx=(x-152.)/43,dy=(y-128.)/24;const double d=65*std::exp(-.5*(dx*dx+dy*dy));auto& pixel=variant.at<cv::Vec3b>(y,x);for(int c=0;c<3;++c)pixel[c]=cv::saturate_cast<uchar>(pixel[c]-d);}
   const auto changedShape=app.inspectUpload(0,variant,"changed-shape",false,err);
   std::cout<<"app changed shape: raw="<<changedShape["raw_anomaly_score"]<<" final="<<changedShape["anomaly_score"]<<" diagnostics="<<changedShape["learning_diagnostics"].dump()<<"\n";
   require(!changedShape["reject"].get<bool>(),"held-out smooth-shadow shape is accepted");
   require(app.learnRegion(0,{{"version",raw["ver"]}},err).empty()&&!err.empty(),"stale save rejected");err.clear();
   auto defect=variant.clone();cv::rectangle(defect,{136,124,28,28},{0,0,0},cv::FILLED);
   const auto damaged=app.inspectUpload(0,defect,"damaged",false,err);require(damaged["reject"].get<bool>(),"new defect still rejected");
   require(app.learnedCases(1).empty(),"camera isolation");
   require(app.setCamera(0,{{"feature_learning_enabled",false}},err),err);require(app.learnedCases(0).empty(),"legacy bank separate");
   require(app.setCamera(0,{{"feature_learning_enabled",true},{"downscale",.73},{"exclusions",{{{0,0},{50,0},{50,50},{0,50}}}}},err),err);
   require(app.learnedCases(0).size()==1,"feature bank survives mode switching");
   const auto scaled=app.inspectUpload(0,normal,"scaled",false,err);require(scaled["learning_diagnostics"][0]["status"]!="feature_error","scaled and excluded inspection works");
   auto injected=app.inspectUpload(0,normal,"injected",true,err);app.learnRegion(0,{{"version",injected["ver"]}},err);require(!err.empty(),"injected source forbidden");err.clear();
  }
  {
   cd::App app(dir/"frames",dir/"config"/"test.json",dir/"logs");
   require(app.state()["cameras_info"][0]["feature_learning_enabled"].get<bool>(),"mode survives restart");
   require(app.learnedCases(0).size()==1&&app.learnedCases(0)[0]["id"]==id,"sample survives restart");
   require(app.inspectUpload(0,normal,"restart",false,err)["learned_normal_matches_count"].get<int>()>0,"bank reconstructed on startup");
   auto changed=ref.clone();cv::circle(changed,{300,200},10,{0,0,0},cv::FILLED);
   require(app.setReferenceFromImage(0,changed,err),err);
   require(!app.learnedCases(0)[0]["active"].get<bool>(),"new reference disables old bank");
   require(app.inspectUpload(0,normal,"changed",false,err)["learning_diagnostics"][0]["status"]=="no_samples","no stale descriptors after reference change");
   require(app.deleteLearned(0,id,err),err);require(app.learnedCases(0).empty(),"deletion persists");
  }
  const auto resolved=fs::weakly_canonical(dir);require(resolved.parent_path()==fs::weakly_canonical(fs::temp_directory_path())&&resolved.filename().string().rfind("feature-learning-app-",0)==0,"safe cleanup");fs::remove_all(resolved);
  std::cout<<"Feature learning app persistence/scope/coordinates/guard checks passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<" data="<<dir.string()<<"\n";return 1;}
}
