// Reproducible timing workload on a real photograph with synthetic illumination.
// It is not a labelled-defect accuracy evaluation or a camera/PLC deadline measurement.
#include "inspect/inspector.h"
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <future>
#include <iostream>

int main(int argc,char** argv){
 try{
  if(argc!=2)throw std::runtime_error("Usage: feature_learning_benchmark IMAGE");
  cv::setNumThreads(1);const auto ref=cv::imread(argv[1]);
  if(ref.empty()||ref.cols<320||ref.rows<320)throw std::runtime_error("Need a readable image at least 320x320");
  cv::Mat normal=ref.clone(),current=ref.clone();
  for(int y=0;y<ref.rows;++y)for(int x=0;x<ref.cols;++x)for(int v=0;v<2;++v){
   const double dx=(x-ref.cols*.5-(v?12:0))/(v?65.:50.),dy=(y-ref.rows*.5)/(v?45.:70.);
   const double delta=75*std::exp(-.5*(dx*dx+dy*dy));auto& pixel=(v?current:normal).at<cv::Vec3b>(y,x);
   for(int c=0;c<3;++c)pixel[c]=cv::saturate_cast<uchar>(pixel[c]-delta);
  }
  const auto box=cd::featureLearningBounds({ref.cols/2-128,ref.rows/2-128,256,256},ref.size());
  cd::InspectParams classic;classic.sensitivity=.8;classic.rejectThreshold=10;
  cd::InspectParams neural=classic;neural.featureLearning.enabled=true;
  std::vector<std::unique_ptr<cd::Inspector>> baseline,cameras;
  for(int i=0;i<10;++i){
   auto a=std::make_unique<cd::Inspector>();a->setReference(ref,{},classic);baseline.push_back(std::move(a));
   auto b=std::make_unique<cd::Inspector>();b->setReference(ref,{},neural);
   const auto preparation=b->setFeatureLearned({{"timing-normal",box,normal(box).clone()}});
   if(!preparation.at("ready").get<bool>())throw std::runtime_error(preparation.dump());cameras.push_back(std::move(b));
  }
  std::vector<double> baseTimes,featureTimes,learningTimes;
  nlohmann::json last;
  for(int repeat=0;repeat<22;++repeat)for(bool feature:{false,true}){
   const auto start=std::chrono::steady_clock::now();std::vector<std::future<cd::InspectResult>> tasks;
   for(int i=0;i<10;++i)tasks.push_back(std::async(std::launch::async,[&,i,feature]{return (feature?cameras[i]:baseline[i])->inspect(current,feature?neural:classic);}));
   for(auto& task:tasks){auto result=task.get();if(feature){if(repeat>1)learningTimes.push_back(result.learningMs);last=result.learningDiagnostics;}}
   const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
   if(repeat>1)(feature?featureTimes:baseTimes).push_back(ms);
  }
  auto summary=[](std::vector<double> values){std::sort(values.begin(),values.end());return nlohmann::json{{"median_ms",values[values.size()/2]},{"p95_ms",values[std::min(values.size()-1,size_t(values.size()*.95))]},{"max_ms",values.back()}};};
  std::cout<<nlohmann::json{{"image",argv[1]},{"size",{ref.cols,ref.rows}},{"cameras",10},{"max_tiles_per_camera",neural.featureLearning.maxTiles},
   {"scope","native core + heatmap, synthetic lighting on repeated real image; excludes acquisition/HTTP/PLC"},
   {"classic_batch",summary(baseTimes)},{"feature_batch",summary(featureTimes)},{"feature_stage_per_camera_including_lock_wait",summary(learningTimes)},{"last_diagnostics",last}}.dump(2)<<"\n";
  return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
