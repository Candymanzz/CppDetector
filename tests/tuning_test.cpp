#include "app/app.h"
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <chrono>
#include <fstream>
#include <iostream>
#include <thread>

namespace {
void require(bool ok,const std::string& message){if(!ok)throw std::runtime_error(message);}
std::string bytes(const cd::fs::path& path){std::ifstream in(path,std::ios::binary);return {std::istreambuf_iterator<char>(in),{}};}
void fixtures(const cd::fs::path& root){
    cv::Mat base(256,256,CV_8UC3,cv::Scalar::all(180));cv::RNG rng(941);
    for(int y=15;y<240;y+=17)for(int x=15;x<240;x+=13)
        cv::rectangle(base,{x,y,rng.uniform(3,8),rng.uniform(3,8)},cv::Scalar::all(rng.uniform(30,120)),-1);
    auto cut=base.clone();cv::rectangle(cut,{110,110,8,7},cv::Scalar::all(0),-1);
    for(const auto& name:{"reference","good","bad","same-bad"}){
        const auto dir=root/"frames"/"camera_3"/name;cd::fs::create_directories(dir);
        cv::imwrite((dir/"frame.jpg").string(),std::string(name)=="bad"?cut:base);
    }
    cv::imwrite((root/"reference.png").string(),base);cv::imwrite((root/"bad.png").string(),cut);
}
cd::json wait(cd::App& app){
    std::string error;for(int i=0;i<1000;++i){auto job=app.tuningStatus(3,error);require(error.empty(),error);
        if(job["state"]!="running")return job;std::this_thread::sleep_for(std::chrono::milliseconds(10));}
    throw std::runtime_error("tuning job timeout");
}
cd::json labels(const std::string& ref,const std::string& bad="bad",bool region=true){
    return {{"reference_fingerprint",ref},{"labels",cd::json::array({{{"frame","good"},{"label","good"}},
        {{"frame",bad},{"label","bad"},{"regions",region?cd::json{{108,108,14,12}}:cd::json::array()}}})}};
}
void assessment(){
    using cd::TuningObservation;TuningObservation good,bad;good.frame="g";good.label="good";good.score=7.21;good.ms=40;
    bad.frame="b";bad.label="bad";bad.score=7.4;bad.ms=60;bad.regionPixels={3,4};
    auto exact=cd::chooseTuningThreshold({good,bad},80,80);require(exact.feasible&&exact.threshold>7.21&&exact.threshold<=7.4,"fractional score gap must be tunable");
    require(exact.meanMs==50,"mean timing");
    require(cd::assessTuning({good,bad},7.21,80).falseRejects==1,"reject boundary is inclusive");
    bad.regionPixels={20,2};require(cd::assessTuning({good,bad},7.3,80).missed==1,"every marked region must be detected");
    bad.regionPixels={3};bad.score=6;auto conflict=cd::chooseTuningThreshold({good,bad},8,80);
    require(!conflict.feasible&&conflict.errors()>0,"overlapping classes remain conflicts");
    bad.score=9;bad.complete=false;require(cd::chooseTuningThreshold({good,bad},8,80).incomplete==1,"incomplete inspection cannot pass");
    bad.complete=true;require(!cd::chooseTuningThreshold({good,bad},8,49).feasible,"timing limit is required");
    good.fixedReject=true;require(cd::chooseTuningThreshold({good,bad},8,80).falseRejects==1,"threshold cannot hide a pose or seam rejection");
}
void coupledSearch(){
    cv::Mat reference(256,256,CV_8UC3,cv::Scalar::all(180));cv::RNG rng(47);
    for(int i=0;i<60;++i)cv::circle(reference,{rng.uniform(20,140),rng.uniform(20,140)},3,cv::Scalar::all(rng.uniform(30,120)),-1);
    auto marked=reference.clone();const cv::Rect box(190,190,8,7);cv::rectangle(marked,box,cv::Scalar::all(165),-1);
    cd::TuningSnapshot snapshot;snapshot.reference=reference;snapshot.params.sensitivity=.35;snapshot.params.minBlobArea=200;
    snapshot.frames={{"good","g","good",reference,{}},{"bad","b","bad",marked,{box}}};
    std::atomic<bool> cancel{false};
    auto sensitivityOnly=snapshot.params;sensitivityOnly.sensitivity=.95;
    auto areaOnly=snapshot.params;areaOnly.minBlobArea=3;
    require(!cd::chooseTuningThreshold(cd::evaluateTuning(snapshot,sensitivityOnly,cancel),60,1000).feasible,"sensitivity alone cannot expose a filtered small component");
    require(!cd::chooseTuningThreshold(cd::evaluateTuning(snapshot,areaOnly,cancel),60,1000).feasible,"area alone cannot expose a faint component");
    cd::TuningController controller;auto job=controller.start(snapshot,64,1000);
    for(int i=0;i<1000;++i){const auto state=job->json();if(state["state"]!="running"){require(state["state"]=="ready",state.dump());return;}std::this_thread::sleep_for(std::chrono::milliseconds(5));}
    throw std::runtime_error("combined search timeout");
}
}
int main(int argc,char** argv){
    cv::setNumThreads(1);
    if(argc==3&&std::string(argv[1])=="--fixtures"){fixtures(argv[2]);return 0;}
    const auto root=cd::fs::temp_directory_path()/("cpp-tuning-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try{
        assessment();coupledSearch();fixtures(root);std::string error;const auto profile=root/"config/settings.json";
        {
            cd::App app(root/"frames",profile,root/"logs");
            require(app.setReferenceFromFrame(3,"reference",error),error);
            require(app.setCamera(3,{{"sensitivity",.5},{"reject_threshold",100},{"shift_tolerance_x",0},{"shift_tolerance_y",0},
                {"min_blob_area",3},{"downscale",1},{"label_tracking_enabled",false}},error),error);
            const auto state=app.state();const auto profileBefore=bytes(profile);const auto ref=app.tuningState(3,error).at("reference_fingerprint").get<std::string>();
            require(app.tuningState(3,error)["frames"].size()==3,"reference excluded from frame list");
            auto saved=app.tuningLabels(3,labels(ref,"bad",false),error);require(error.empty()&&saved["saved"],"save unfinished annotation");
            app.tuningStart(3,{{"reference_fingerprint",ref}},error);require(!error.empty(),"bad draft without region cannot start");error.clear();
            app.tuningLabels(3,{{"reference_fingerprint",ref},{"labels",{{{"frame","../bad"},{"label","good"}}}}},error);
            require(!error.empty(),"frame whitelist");error.clear();
            auto invalid=labels(ref);invalid["labels"][1]["regions"]={{250,250,10,10}};app.tuningLabels(3,invalid,error);require(!error.empty(),"region bounds");error.clear();
            require(app.tuningLabels(3,labels(ref),error).value("saved",false),error);
            auto preview=app.tuningPreview(3,{{"reference_fingerprint",ref},{"frames",{"good","bad"}}},error);
            require(error.empty()&&preview["rows"].size()==2,error);
            require(app.state()==state,"preview never changes live inspection state");
            require(bytes(profile)==profileBefore,"annotations and preview never write camera profile");
            app.tuningStart(3,{{"reference_fingerprint",ref},{"max_trials",1},{"max_mean_ms",1000}},error);require(error.empty(),error);
            auto job=wait(app);require(job["state"]=="ready",job.dump());
            require(job["baseline"]["missed_defects"]==1,"baseline contains missed defect");
            require(job["result"]["rows"][0].contains("region_pixels"),"region evidence available");
            require(app.state()==state&&bytes(profile)==profileBefore,"search never changes live state or profile");
            const auto id=job.at("id").get<std::string>();
            require(app.tuningApply(3,id,error).value("applied",false),error);
            require(bytes(profile)!=profileBefore,"explicit apply persists proposal");
            require(app.state()["cameras_info"][4]==state["cameras_info"][4],"other camera unchanged");
            require(app.tuningStatus(3,error)["state"]=="applied"&&!app.tuningStatus(3,error)["stale"].get<bool>(),"applied job is not stale");
            const auto inspected=app.inspectFrame(3,"bad",false,error);require(inspected.value("reject",false),"real live inspector agrees with proposal");
            require(app.setCamera(3,{{"min_blob_area",200},{"sensitivity",.5}},error),error);
            app.tuningStart(3,{{"reference_fingerprint",ref},{"max_trials",64},{"max_mean_ms",1000}},error);job=wait(app);
            require(job["state"]=="ready",job.dump());
            require(job["proposed_params"]["min_blob_area"]!=200||job["proposed_params"]["sensitivity"]!=.5,"search must vary detector settings when threshold alone cannot recover a region");
            require(app.setCamera(3,{{"min_blob_area",3}},error),error);
            app.tuningStart(3,{{"reference_fingerprint",ref},{"max_trials",1},{"max_mean_ms",1000}},error);job=wait(app);
            require(app.setCamera(3,{{"reject_threshold",99}},error),error);
            app.tuningApply(3,job["id"],error);require(!error.empty(),"parameter changes invalidate apply");error.clear();
            app.tuningStart(3,{{"reference_fingerprint",ref},{"max_trials",1},{"max_mean_ms",1000}},error);job=wait(app);
            auto extra=labels(ref);extra["labels"]={{{"frame","reference"},{"label","good"}}};app.tuningLabels(3,extra,error);
            app.tuningApply(3,job["id"],error);require(!error.empty(),"annotation changes invalidate apply");error.clear();
            app.tuningStart(3,{{"reference_fingerprint",ref},{"max_trials",1},{"max_mean_ms",1000}},error);job=wait(app);
            auto changed=cv::imread((root/"frames/camera_3/bad/frame.jpg").string());changed.at<cv::Vec3b>(4,4)=cv::Vec3b(0,0,0);cv::imwrite((root/"frames/camera_3/bad/frame.jpg").string(),changed);
            app.tuningApply(3,job["id"],error);require(!error.empty(),"changed source image invalidates apply");error.clear();
            auto replacement=labels(ref,"same-bad");replacement["labels"].push_back({{"frame","bad"},{"label","unknown"}});
            app.tuningLabels(3,replacement,error);require(error.empty(),error);
            app.tuningStart(3,{{"reference_fingerprint",ref},{"max_trials",2},{"max_mean_ms",1000}},error);job=wait(app);
            require(job["state"]=="conflict"&&job["result"]["errors"].get<int>()>0,"identical good/bad images produce visible conflict");
            app.tuningApply(3,job["id"],error);require(!error.empty(),"conflicting result cannot apply");error.clear();
            app.tuningStart(3,{{"reference_fingerprint",ref},{"max_trials",128},{"max_mean_ms",1000}},error);
            job=app.tuningStatus(3,error);app.tuningCancel(3,job["id"],error);require(wait(app)["state"]=="cancelled","job cancellation");
        }
        {
            cd::App app(root/"frames",profile,root/"logs");auto state=app.tuningState(3,error);
            require(error.empty()&&state["labels"]["same-bad"]["label"]=="bad","annotations survive restart");
            auto image=cv::imread((root/"bad.png").string());require(app.setReferenceFromImage(3,image,error),error);
            require(app.tuningState(3,error)["labels"].empty(),"annotations are reference scoped");
        }
        const auto resolved=cd::fs::weakly_canonical(root);
        if(resolved.parent_path()==cd::fs::weakly_canonical(cd::fs::temp_directory_path())&&resolved.filename().string().rfind("cpp-tuning-",0)==0)cd::fs::remove_all(resolved);
        std::cout<<"Tuning: threshold, pixel regions, conflicts, isolated preview/search, explicit apply, stale guards, cancellation and restart passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<" fixtures: "<<root<<'\n';return 1;}
}
