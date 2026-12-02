#include "inspect/inspector.h"
#include <opencv2/imgcodecs.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <future>
#include <iostream>

int main(int argc,char** argv){
 try{
    if(argc!=2)throw std::runtime_error("Usage: photometric_benchmark IMAGE");
    cv::setNumThreads(1);const auto ref=cv::imread(argv[1]);if(ref.empty())throw std::runtime_error("Cannot read image");
    auto current=ref.clone();for(int y=0;y<ref.rows;++y)for(int x=0;x<ref.cols;++x){const double dx=(x-ref.cols*.45)/(ref.cols*.18),dy=(y-ref.rows*.5)/(ref.rows*.25);const double g=.96-.08*std::exp(-.5*(dx*dx+dy*dy));auto& p=current.at<cv::Vec3b>(y,x);for(int c=0;c<3;++c)p[c]=cv::saturate_cast<uchar>(p[c]*g);}
    cd::InspectParams off,on;on.photometric.enabled=true;
    std::vector<std::unique_ptr<cd::Inspector>> inspectors;
    for(int i=0;i<10;++i){auto item=std::make_unique<cd::Inspector>();item->setReference(ref,{},off);inspectors.push_back(std::move(item));}
    std::vector<double> baseTimes,localTimes,stage,singleStage;auto last=nlohmann::json::object();
    for(int n=0;n<12;++n){const auto result=inspectors[0]->inspect(current,on);if(n>1)singleStage.push_back(result.native.photometric["ms"]);}
    for(int n=0;n<22;++n)for(bool enabled:{false,true}){
        auto started=std::chrono::steady_clock::now();std::vector<std::future<cd::InspectResult>> tasks;
        for(int i=0;i<10;++i)tasks.push_back(std::async(std::launch::async,[&,i,enabled]{return inspectors[i]->inspect(current,enabled?on:off);}));
        for(auto& task:tasks){auto result=task.get();if(enabled){last=result.native.photometric;if(n>1)stage.push_back(last["ms"]);}}
        if(n>1)(enabled?localTimes:baseTimes).push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count());
    }
    auto stats=[](std::vector<double> v){std::sort(v.begin(),v.end());return nlohmann::json{{"median_ms",v[v.size()/2]},{"p95_ms",v[std::min(v.size()-1,size_t(v.size()*.95))]},{"max_ms",v.back()}};};
    std::cout<<nlohmann::json{{"size",{ref.cols,ref.rows}},{"cameras",10},{"classic_batch",stats(baseTimes)},{"photometric_batch",stats(localTimes)},{"stage_per_camera",stats(stage)},{"single_camera_stage",stats(singleStage)},{"last",last},{"scope","native comparison + heatmap, same real image repeated 10 times with synthetic shadow; no acquisition/PLC"}}.dump(2)<<"\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
