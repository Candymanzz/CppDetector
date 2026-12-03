#include "inspect/inspector.h"
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <chrono>
#include <future>
#include <iostream>

int main(int argc,char** argv){
 try{
    if(argc<2)throw std::runtime_error("Usage: geometric_learning_benchmark IMAGE [SAMPLES=1]");
    const int count=argc>2?std::stoi(argv[2]):1;if(count<1||count>32)throw std::runtime_error("Samples must be 1..32");
    cv::setNumThreads(1);const auto ref=cv::imread(argv[1]);if(ref.empty())throw std::runtime_error("Cannot read reference");
    const cv::Rect box(ref.cols/2-50,ref.rows/2-35,100,70);auto current=ref.clone();cv::rectangle(current,box,{80,140,170},cv::FILLED);
    cd::InspectParams off;off.adaptiveRoi.enabled=true;off.photometric.enabled=true;off.sensitivity=.7;
    auto on=off;on.geometricLearningEnabled=true;
    cd::Inspector capture;capture.setReference(ref,{},off);const auto registered=capture.inspect(current,off);
    if(!registered.adaptive.valid||!registered.controlComplete)throw std::runtime_error("Timing sample does not register");
    cv::Mat scope=cv::Mat::zeros(ref.size(),CV_8U);cv::Rect area=box;area.x-=20;area.y-=20;area.width+=40;area.height+=40;area&=cv::Rect({},ref.size());scope(area).setTo(255);scope&=registered.adaptive.validReference;
    std::vector<cd::GeometricCase> cases;
    for(int n=0;n<count;++n){auto sample=registered.adaptive.aligned;if(n<count-1){sample=sample.clone();cv::rectangle(sample,box,{double(n*3),double(n*3),double(n*3)},cv::FILLED);}cases.push_back({"timing-"+std::to_string(n),sample,registered.adaptive.validReference,scope});}
    std::vector<std::unique_ptr<cd::Inspector>> baseline,learned;double preparationMs=0;
    for(int i=0;i<10;++i){
        auto a=std::make_unique<cd::Inspector>();a->setReference(ref,{},off);baseline.push_back(std::move(a));
        auto b=std::make_unique<cd::Inspector>();b->setReference(ref,{},on);const auto preparation=b->setGeometricLearned(cases);
        if(!preparation.at("ready").get<bool>())throw std::runtime_error(preparation.dump());preparationMs+=preparation.at("prepare_ms").get<double>();learned.push_back(std::move(b));
    }
    std::vector<double> baseTimes,learnedTimes,stage,singleStage;auto last=nlohmann::json::array();
    for(int n=0;n<12;++n){const auto r=learned[0]->inspect(current,on);if(n>1)singleStage.push_back(r.learningMs);}
    for(int n=0;n<22;++n)for(bool enabled:{false,true}){
        const auto started=std::chrono::steady_clock::now();std::vector<std::future<cd::InspectResult>> tasks;
        for(int i=0;i<10;++i)tasks.push_back(std::async(std::launch::async,[&,i,enabled]{return (enabled?learned[i]:baseline[i])->inspect(current,enabled?on:off);}));
        for(auto& task:tasks){const auto result=task.get();if(enabled){last=result.learningDiagnostics;if(n>1)stage.push_back(result.learningMs);}}
        if(n>1)(enabled?learnedTimes:baseTimes).push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count());
    }
    auto stats=[](std::vector<double> v){std::sort(v.begin(),v.end());return nlohmann::json{{"median_ms",v[v.size()/2]},{"p95_ms",v[std::min(v.size()-1,size_t(v.size()*.95))]},{"max_ms",v.back()}};};
    std::cout<<nlohmann::json{{"size",{ref.cols,ref.rows}},{"cameras",10},{"samples_per_camera",count},{"mean_prepare_ms",preparationMs/10},{"adaptive_photometric_batch",stats(baseTimes)},{"with_geometric_samples_batch",stats(learnedTimes)},{"learning_stage_under_load",stats(stage)},{"single_camera_learning_stage",stats(singleStage)},{"last",last},{"scope","same real photo repeated 10 times with synthetic accepted patch; native core + heatmap, excludes camera/HTTP/PLC"}}.dump(2)<<"\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
