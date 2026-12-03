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
    if(argc!=2&&argc!=3)throw std::runtime_error("Usage: comparison_benchmark IMAGE [--residual|--color]");
    const bool residual=argc==3&&std::string(argv[2])=="--residual";
    const bool color=argc==3&&std::string(argv[2])=="--color";
    cv::setNumThreads(1);const auto ref=cv::imread(argv[1]);if(ref.empty())throw std::runtime_error("Cannot read image");
    auto current=ref.clone();for(int y=0;y<ref.rows;++y)for(int x=0;x<ref.cols;++x){const double dx=(x-ref.cols*.45)/(ref.cols*.18),dy=(y-ref.rows*.5)/(ref.rows*.25);const double g=.96-.08*std::exp(-.5*(dx*dx+dy*dy));auto& p=current.at<cv::Vec3b>(y,x);for(int c=0;c<3;++c)p[c]=cv::saturate_cast<uchar>(p[c]*g);}
    if(residual) {
        cv::Mat mapX(ref.size(),CV_32F),mapY(ref.size(),CV_32F),warped;
        for(int y=0;y<ref.rows;++y)for(int x=0;x<ref.cols;++x) {
            mapX.at<float>(y,x)=float(x+1.5*std::sin(y/19.));
            mapY.at<float>(y,x)=float(y+1.5*std::sin(x/23.));
        }
        cv::remap(current,warped,mapX,mapY,cv::INTER_LINEAR,cv::BORDER_REPLICATE);current=warped;
    }
    cd::InspectParams off,on;off.photometric.enabled=true;off.adaptiveRoi.enabled=true;on=off;on.comparison.paired=true;on.comparison.roiGuard=true;
    if(color){on.comparison.paired=false;on.comparison.color=true;}
    std::vector<std::unique_ptr<cd::Inspector>> inspectors;
    for(int i=0;i<10;++i){auto item=std::make_unique<cd::Inspector>();item->setReference(ref,{},on);inspectors.push_back(std::move(item));}
    std::vector<double> baseTimes,localTimes,stage,singleStage;auto last=nlohmann::json::object();
    for(int n=0;n<12;++n){const auto result=inspectors[0]->inspect(current,on);if(n>1)singleStage.push_back(result.native.comparison["ms"]);}
    for(int n=0;n<12;++n)for(bool enabled:{false,true}){
        auto started=std::chrono::steady_clock::now();std::vector<std::future<cd::InspectResult>> tasks;
        for(int i=0;i<10;++i)tasks.push_back(std::async(std::launch::async,[&,i,enabled]{return inspectors[i]->inspect(current,enabled?on:off);}));
        for(auto& task:tasks){auto result=task.get();if(enabled){last=result.native.comparison;if(n>1)stage.push_back(last["ms"]);}}
        if(n>1)(enabled?localTimes:baseTimes).push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count());
    }
    auto stats=[](std::vector<double> v){std::sort(v.begin(),v.end());return nlohmann::json{{"median_ms",v[v.size()/2]},{"p95_ms",v[std::min(v.size()-1,size_t(v.size()*.95))]},{"max_ms",v.back()}};};
    std::cout<<nlohmann::json{{"size",{ref.cols,ref.rows}},{"cameras",10},{"residual_warp",residual},{"color_enabled",color},{"adaptive_photometric_batch",stats(baseTimes)},{"paired_comparison_batch",stats(localTimes)},{"stage_per_camera",stats(stage)},{"comparison_single_camera_stage",stats(singleStage)},{"last",last},{"scope","native comparison + heatmap, same real image repeated 10 times with synthetic shadow and optional residual warp; no acquisition/PLC/diagnostic PNG"}}.dump(2)<<"\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
