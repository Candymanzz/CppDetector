#include "inspect/feature_learning.h"
#include <opencv2/imgproc.hpp>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <cmath>
#include <future>

namespace {
void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
cv::Mat shadow(const cv::Mat& reference,int variant) {
    cv::Mat image=reference.clone();
    for(int y=0;y<image.rows;++y)for(int x=0;x<image.cols;++x) {
        const double dx=(x-(variant?152.:135.))/(variant?43.:30.),dy=(y-(variant?128.:145.))/(variant?24.:40.);
        const double delta=65.*std::exp(-.5*(dx*dx+dy*dy));
        auto& pixel=image.at<cv::Vec3b>(y,x);for(int c=0;c<3;++c)pixel[c]=cv::saturate_cast<uchar>(pixel[c]-delta);
    }
    return image;
}
cv::Mat difference(const cv::Mat& a,const cv::Mat& b) {
    cv::Mat x,y,diff;cv::cvtColor(a,x,cv::COLOR_BGR2GRAY);cv::cvtColor(b,y,cv::COLOR_BGR2GRAY);cv::absdiff(x,y,diff);return diff;
}
void modelOverride(const char* path) {
#ifdef _WIN32
    _putenv_s("CPPDETECTOR_FEATURE_MODEL",path);
#else
    if(*path)setenv("CPPDETECTOR_FEATURE_MODEL",path,1);else unsetenv("CPPDETECTOR_FEATURE_MODEL");
#endif
}
}
int main() {
 try {
    cv::setNumThreads(1);
    cv::Mat reference(320,384,CV_8UC3,cv::Scalar(100,185,220));
    for(int y=32;y<300;y+=20)cv::putText(reference,"LABEL 1234567",{24,y},cv::FONT_HERSHEY_SIMPLEX,.45,{25,30,35},1,cv::LINE_AA);
    const auto normal=shadow(reference,0),variant=shadow(reference,1);
    cas::Reference ref(reference);auto prepared=ref.prepared(1);
    cd::FeatureLearning learner;const auto box=cd::featureLearningBounds({90,90,110,110},reference.size());
    learner.setCases({{"normal-1",box,normal(box).clone()}});
    const auto ready=learner.prepare(reference.size());require(ready.at("ready"),ready.dump().c_str());
    cas::Settings settings;settings.sensitivity=.8;
    cd::FeatureLearningOptions options;options.maxTiles=16;
    auto run=[&](const cv::Mat& image,cd::FeatureLearningOptions opts) {
        auto diff=difference(reference,image);cas::InspectOutcome out;
        learner.compare(image,*prepared,diff,prepared->region,1,opts,settings,out);
        return std::make_pair(diff,out);
    };
    auto same=run(normal,options);
    require(same.second.learningDiagnostics.at(0).at("status")=="matched","same normal sample is applied");
    require(!same.second.matchedCaseIds.empty(),"confirmed source IDs propagated");
    auto changed=run(variant,options);
    const auto& d=changed.second.learningDiagnostics.at(0);
    std::cout<<"changed-shape diagnostic: "<<d.dump()<<"\n";
    require(d.at("removed_pixels").get<int>()>200,"different smooth-shadow shape is generalized");
    auto defect=variant.clone();cv::rectangle(defect,{135,125,24,24},{0,0,0},cv::FILLED);
    auto damaged=run(defect,options);
    require(cv::countNonZero(damaged.first({130,120,40,40})>12)>100,"new defect retains significant anomaly evidence");
    auto guardOnly=options;guardOnly.distance=2.;auto guarded=run(defect,guardOnly);
    require(guarded.second.learningDiagnostics.at(0).at("detail_blocked_cells").get<int>()>0,"detail guard independently blocks a new sharp defect even if features allow it");
    auto budget=options;budget.maxTiles=1;auto limited=run(variant,budget);
    require(limited.second.learningDiagnostics.at(0).at("tiles_checked").get<int>()<=1,"bounded inference count");
    require(limited.second.learningDiagnostics.at(0).at("tiles_deferred").get<int>()>0,"excess tiles explicitly deferred");
    auto outside=variant.clone();cv::rectangle(outside,{300,240,24,24},{0,0,0},cv::FILLED);
    auto unlearned=run(outside,options);
    require(cv::norm(unlearned.first({300,240,24,24}),difference(reference,outside)({300,240,24,24}),cv::NORM_INF)==0,"unlearned area unchanged");
    std::vector<double> timings;
    for(int i=0;i<30;++i){const auto start=std::chrono::steady_clock::now();run(variant,options);timings.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());}
    std::sort(timings.begin(),timings.end());std::cout<<"feature warm median_ms="<<timings[15]<<" p95_ms="<<timings[28]<<" prepare="<<ready.dump()<<"\n";
    std::vector<std::unique_ptr<cd::FeatureLearning>> cameras;
    for(int i=0;i<10;++i){auto camera=std::make_unique<cd::FeatureLearning>();camera->setCases({{"normal-1",box,normal(box).clone()}});require(camera->prepare(reference.size()).at("ready"),"batch bank ready");cameras.push_back(std::move(camera));}
    std::vector<double> batches;
    for(int repeat=0;repeat<10;++repeat){
        const auto start=std::chrono::steady_clock::now();std::vector<std::future<void>> tasks;
        for(int i=0;i<10;++i)tasks.push_back(std::async(std::launch::async,[&,i]{auto diff=difference(reference,variant);cas::InspectOutcome out;cameras[i]->compare(variant,*prepared,diff,prepared->region,1,options,settings,out);require(out.learningDiagnostics.at(0).at("status")=="matched","parallel match");}));
        for(auto& task:tasks)task.get();batches.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
    }
    std::sort(batches.begin(),batches.end());std::cout<<"10-camera feature-only batch median_ms="<<batches[5]<<" max_ms="<<batches.back()<<"\n";
    // Missing model must preserve the entire original diff, without a partially applied bank.
    modelOverride("Z:/missing/mobilenetv2.onnx");
    cd::FeatureLearning missing;missing.setCases({{"missing",box,normal(box).clone()}});
    require(!missing.prepare(reference.size()).at("ready").get<bool>(),"missing model explicit");
    auto original=difference(reference,variant),untouched=original.clone();cas::InspectOutcome error;
    missing.compare(variant,*prepared,untouched,prepared->region,1,options,settings,error);
    require(error.learningDiagnostics.at(0).at("status")=="feature_error"&&cv::norm(original,untouched,cv::NORM_INF)==0,"failure preserves raw diff");
    modelOverride("");
    learner.setCases({});auto empty=run(variant,options);
    require(empty.second.learningDiagnostics.at(0).at("status")=="no_samples","deleted examples cannot remain active");
    std::cout<<"Feature learning shape/detail/budget/scope/failure/deletion checks passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
