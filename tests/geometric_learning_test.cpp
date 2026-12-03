#include "app/app.h"
#include <opencv2/imgproc.hpp>
#include <chrono>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool ok,const std::string& message){if(!ok)throw std::runtime_error(message);}
cv::Mat reference(){
    cv::Mat image(480,640,CV_8UC3,cv::Scalar(180,170,160));cv::RNG random(42);
    for(int i=0;i<300;++i){cv::Point p(random.uniform(12,628),random.uniform(12,468));cv::rectangle(image,{p.x,p.y,random.uniform(3,15),random.uniform(3,14)},{double(random.uniform(20,240)),double(random.uniform(20,240)),double(random.uniform(20,240))},-1);}
    for(int y=55;y<440;y+=65)cv::putText(image,"BUCKET 1234 LABEL",{30,y},cv::FONT_HERSHEY_SIMPLEX,.72,{25,25,25},2);return image;
}
cv::Mat transformed(const cv::Mat& image,const std::array<double,7>& m){
    cv::Mat mx(image.size(),CV_32F),my(image.size(),CV_32F);
    for(int y=0;y<image.rows;++y)for(int x=0;x<image.cols;++x){const double tx=double(x)/image.cols-.5,ty=double(y)/image.rows-.5;double rx=tx;
        for(int k=0;k<10;++k){const double ry=(ty-m[4]-m[5]*rx)/m[6];rx-=(m[0]+m[1]*rx+m[2]*ry+m[3]*rx*rx-tx)/(m[1]+2*m[3]*rx-m[2]*m[5]/m[6]);}
        const double ry=(ty-m[4]-m[5]*rx)/m[6];mx.at<float>(y,x)=float((rx+.5)*image.cols);my.at<float>(y,x)=float((ry+.5)*image.rows);}
    cv::Mat result;cv::remap(image,result,mx,my,cv::INTER_LINEAR,cv::BORDER_CONSTANT,{240,240,240});return result;
}
}
int main(){
    namespace fs=std::filesystem;const auto dir=fs::temp_directory_path()/("geometric-learning-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try{
        cv::setNumThreads(1);const auto ref=reference();auto normal=ref.clone();cv::rectangle(normal,{215,185,90,65},{75,120,165},cv::FILLED);
        const std::array<double,7> pose{.025,.98,.014,.08,-.012,-.01,1.005};const auto moved=transformed(normal,pose);std::string err,id;
        {
            cd::App app(dir/"frames",dir/"config"/"test.json",dir/"logs");require(app.setReferenceFromImage(0,ref,err),err);
            require(app.setCamera(0,{{"adaptive_roi_enabled",true},{"geometric_learning_enabled",true},{"photometric_enabled",true},{"sensitivity",.7},{"reject_threshold",10},{"min_blob_area",3},{"shift_tolerance_x",3},{"shift_tolerance_y",3},{"roi",{{12,12},{627,12},{627,467},{12,467}}}},err),err);
            const auto before=app.state()["cameras_info"][0];require(!app.setCamera(0,{{"geometric_learning_enabled",true},{"feature_learning_enabled",true}},err),"mutually exclusive modes");require(app.state()["cameras_info"][0]==before,"invalid mode update atomic");err.clear();
            auto raw=app.inspectUpload(0,normal,"accepted-normal",false,err);require(err.empty(),err);
            std::cout<<"raw "<<raw["verdict"]<<" score="<<raw["score"]<<" adaptive="<<raw["adaptive_roi"]<<"\n";
            require(raw["control_complete"].get<bool>()&&raw["geometric_learning_available"].get<bool>()&&raw["reject"].get<bool>(),"fixture is registered and initially rejects");
            std::vector<uchar> original;require(app.inspectedJpeg(0,raw["ver"],original),"snapshot exists");
            auto saved=app.learnRegion(0,{{"version",raw["ver"]}},err);require(err.empty(),err);std::cout<<"saved "<<saved<<"\n";
            require(saved["saved"].get<bool>()&&saved["geometric"]["ready"].get<bool>()&&saved["geometric"]["prepared_cases"]==1,"geometric sample prepared");id=saved["accepted_cases"][0]["id"];
            require(app.learnRegion(0,{{"version",raw["ver"]}},err)["accepted_cases"][0]["id"]==id,"save retry idempotent");
            std::vector<uchar> unchanged;require(app.inspectedJpeg(0,raw["ver"],unchanged)&&original==unchanged,"saving does not mutate inspected pixels");
            for(int i=0;i<3;++i){const auto same=app.inspectUpload(0,normal,"same-frame",false,err);std::cout<<"same score="<<same["score"]<<" diagnostics="<<same["learning_diagnostics"]<<"\n";require(!same["reject"].get<bool>()&&same["learned_normal_matches_count"].get<int>()==1,"same learned frame passes");}
            app.learnRegion(0,{{"version",raw["ver"]}},err);require(!err.empty(),"stale save rejected");err.clear();
            const auto shifted=app.inspectUpload(0,moved,"moved-normal",false,err);std::cout<<"moved score="<<shifted["score"]<<" learning="<<shifted["learning_diagnostics"]<<" adaptive="<<shifted["adaptive_roi"]<<"\n";
            require(shifted["control_complete"].get<bool>()&&!shifted["reject"].get<bool>(),"rotated/sheared/curved normal uses the same canonical extra reference");
            auto damaged=normal.clone();cv::rectangle(damaged,{246,205,27,27},{0,0,0},cv::FILLED);
            const auto inside=app.inspectUpload(0,transformed(damaged,pose),"new-defect-inside",false,err);require(inside["control_complete"].get<bool>()&&inside["reject"].get<bool>(),"new defect inside learned area still rejects after transform");
            auto outside=normal.clone();cv::rectangle(outside,{500,350,27,27},{0,0,0},cv::FILLED);
            require(app.inspectUpload(0,transformed(outside,pose),"outside",false,err)["reject"].get<bool>(),"unlearned surface remains inspected");
            auto injected=app.inspectUpload(0,normal,"injected",true,err);app.learnRegion(0,{{"version",injected["ver"]}},err);require(!err.empty(),"injected sample rejected");err.clear();
            cv::Mat unrelated(ref.size(),CV_8UC3,cv::Scalar(120,120,120));const auto failed=app.inspectUpload(0,unrelated,"missing-geometry",false,err);app.learnRegion(0,{{"version",failed["ver"]},{"bbox",{{"x",20},{"y",20},{"width",100},{"height",100}}}},err);require(!err.empty(),"failed geometry cannot be learned");err.clear();
            require(app.learnedCases(1).empty(),"camera scope");
            require(app.setCamera(0,{{"adaptive_roi_enabled",false}},err),err);require(!app.state()["cameras_info"][0]["geometric_learning_enabled"].get<bool>()&&app.learnedCases(0).empty(),"classic samples separate");
            require(app.setCamera(0,{{"adaptive_roi_enabled",true},{"geometric_learning_enabled",true},{"downscale",.73},{"exclusions",{{{40,40},{90,40},{90,90},{40,90}}}}},err),err);
            const auto scaled=app.inspectUpload(0,moved,"scaled",false,err);require(scaled["control_complete"].get<bool>()&&!scaled["reject"].get<bool>(),"rebuild sample preparation for scale and exclusions");
            require(app.learnedCases(0).size()==1,"mode switch preserves geometric sample");
        }
        {
            cd::App app(dir/"frames",dir/"config"/"test.json",dir/"logs");require(app.state()["cameras_info"][0]["geometric_learning_enabled"].get<bool>(),"mode survives restart");require(app.learnedCases(0).size()==1&&app.learnedCases(0)[0]["active"].get<bool>(),"masks/sample active after restart");
            require(!app.inspectUpload(0,moved,"restart",false,err)["reject"].get<bool>(),"restart reconstructs comparison cache");
            require(app.deleteLearned(0,id,err),err);require(app.inspectUpload(0,normal,"deleted",false,err)["reject"].get<bool>(),"deletion restores original comparison");
            const auto manualSource=app.inspectUpload(0,moved,"manual-posed",false,err);
            const auto manual=app.learnRegion(0,{{"version",manualSource["ver"]},{"bbox",manualSource["learning_bbox"]}},err);require(err.empty(),err);
            require(manual["geometric"]["ready"].get<bool>(),"manual current-coordinate box prepared");
            require(!app.inspectUpload(0,moved,"manual-same",false,err)["reject"].get<bool>(),"same warped source passes after manually mapped region");
            require(!app.inspectUpload(0,normal,"manual-new-pose",false,err)["reject"].get<bool>(),"sample captured at a deformed pose also works at the reference pose");
            auto newRef=ref.clone();newRef.at<cv::Vec3b>(30,30)={0,0,0};require(app.setReferenceFromImage(0,newRef,err),err);
            require(!app.learnedCases(0)[0]["active"].get<bool>(),"primary fingerprint invalidates samples");
            require(app.setReferenceFromImage(0,ref,err),err);require(app.learnedCases(0)[0]["active"].get<bool>(),"restoring primary restores its own samples");
            auto edge=normal.clone();cv::rectangle(edge,{12,150,24,65},{75,120,165},cv::FILLED);
            const auto edgeSource=app.inspectUpload(0,edge,"roi-edge",false,err);require(edgeSource["geometric_learning_available"].get<bool>()&&edgeSource["reject"].get<bool>(),"ROI-edge fixture inspected");
            const auto edgeSaved=app.learnRegion(0,{{"version",edgeSource["ver"]}},err);require(err.empty()&&edgeSaved["geometric"]["ready"].get<bool>(),"ROI-edge sample prepared");
            require(!app.inspectUpload(0,edge,"roi-edge-repeat",false,err)["reject"].get<bool>(),"same source at fractional-scale ROI boundary is not lost by mask round trips");
        }
        {
            cd::GeometricStore store(dir/"capacity");cv::Mat image(96,96,CV_8UC3,cv::Scalar(150,160,170)),valid(image.size(),CV_8U,cv::Scalar(255));
            store.setReference("camera-0",image);std::string first;
            for(int i=0;i<32;++i){auto item=store.add("camera-0",image,valid,valid,"capacity-"+std::to_string(i));if(!i)first=item["id"];}
            bool rejected=false;try{store.add("camera-0",image,valid,valid,"capacity-33");}catch(const std::exception&){rejected=true;}
            require(rejected,"capacity refuses an additional case rather than forgetting old normals");
            require(store.add("camera-0",image,valid,valid,"capacity-0")["id"]==first,"retry still allowed at capacity");
        }
        const auto resolved=fs::weakly_canonical(dir);require(resolved.parent_path()==fs::weakly_canonical(fs::temp_directory_path())&&resolved.filename().string().rfind("geometric-learning-test-",0)==0,"safe cleanup");fs::remove_all(resolved);
        std::cout<<"Geometric same-frame/pose/defect/scope/persistence checks passed\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<" data="<<dir.string()<<"\n";return 1;}
}
