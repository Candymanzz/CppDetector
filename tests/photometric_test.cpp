#include "app/app.h"
#include <opencv2/imgproc.hpp>
#include <chrono>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool v,const std::string& message){if(!v)throw std::runtime_error(message);}
cv::Mat fixture() {
    cv::Mat ref(320,384,CV_8UC3,cv::Scalar(95,180,215));
    for(int y=30;y<300;y+=22)cv::putText(ref,"LABEL 1234567",{25,y},cv::FONT_HERSHEY_SIMPLEX,.45,{25,30,35},1,cv::LINE_AA);
    return ref;
}
cv::Mat shadow(const cv::Mat& ref) {
    auto image=ref.clone();for(int y=0;y<image.rows;++y)for(int x=0;x<image.cols;++x) {
        const double dx=(x-145.)/70,dy=(y-140.)/80;
        const double gain=.96-.08*std::exp(-.5*(dx*dx+dy*dy));
        auto& p=image.at<cv::Vec3b>(y,x);for(int c=0;c<3;++c)p[c]=cv::saturate_cast<uchar>(p[c]*gain);
    }return image;
}
}
int main(){
 namespace fs=std::filesystem;const auto dir=fs::temp_directory_path()/("photometric-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 try{
    cv::setNumThreads(1);const auto ref=fixture(),normal=shadow(ref);
    cd::InspectParams off;off.sensitivity=.9;off.rejectThreshold=10;off.minBlobArea=3;
    cd::InspectParams on=off;on.photometric.enabled=true;
    cd::Inspector inspector;inspector.setReference(ref,{},off);
    const auto raw=inspector.inspect(normal,off),corrected=inspector.inspect(normal,on);
    std::cout<<"normal raw="<<raw.score<<" corrected="<<corrected.score<<" diagnostics="<<corrected.native.photometric.dump()<<"\n";
    require(raw.reject,"fixture must produce a false reject without correction");
    require(!corrected.reject,"mild smooth shadow accepted without normal learning");
    auto bright=ref.clone();for(int y=0;y<bright.rows;++y)for(int x=0;x<bright.cols;++x){auto& pixel=bright.at<cv::Vec3b>(y,x);const auto source=normal.at<cv::Vec3b>(y,x);const auto original=ref.at<cv::Vec3b>(y,x);for(int c=0;c<3;++c)pixel[c]=cv::saturate_cast<uchar>(2*int(original[c])-source[c]);}
    require(!inspector.inspect(bright,on).reject,"mild smooth brightening also accepted");
    require(corrected.native.photometric["enabled"].get<bool>()&&corrected.learningDiagnostics.empty(),"correction independent of learning");
    auto defect=normal.clone();cv::rectangle(defect,{135,125,24,24},{0,0,0},cv::FILLED);
    require(inspector.inspect(defect,on).reject,"sharp new defect still rejects");
    auto erased=normal.clone();cv::rectangle(erased,{80,94,60,10},{95,180,215},cv::FILLED);
    require(inspector.inspect(erased,on).reject,"erased printed detail still rejects");
    const auto again=inspector.inspect(normal,off);require(again.score==raw.score&&cv::norm(again.native.diff,raw.native.diff,cv::NORM_INF)==0,"toggle leaves native/reference state unchanged");
    auto scaled=on;scaled.downscale=.73;const auto reduced=inspector.inspect(normal,scaled);
    require(reduced.native.photometric["status"]!="error","odd fractional scale supported");

    cv::Mat r(320,384,CV_8U,cv::Scalar(180)),c(320,384,CV_8U,cv::Scalar(100));
    cv::Mat mask=cv::Mat::zeros(r.size(),CV_8U);mask({40,40,260,220}).setTo(255);mask({100,100,30,30}).setTo(0);
    cv::Mat output;cd::PhotometricOptions opt;opt.enabled=true;
    auto d=cd::correctLocalLighting(r,c,mask,1,opt,output);
    require(d["max_abs_correction"].get<double>()<=20,"hard cap is honoured");
    require(cv::norm(output,c,cv::NORM_INF,mask==0)==0,"excluded pixels unchanged");
    auto outside=c.clone();outside.setTo(255,mask==0);cv::Mat isolated;
    cd::correctLocalLighting(r,outside,mask,1,opt,isolated);
    require(cv::norm(output,isolated,cv::NORM_INF,mask)==0,"excluded values cannot influence fit");
    auto fractional=opt;fractional.maxChange=3.5;cv::Mat bounded;
    require(cd::correctLocalLighting(r,c,mask,1,fractional,bounded)["max_abs_correction"].get<double>()<=3.5,"fractional cap also respected after integer rounding");
    cv::Mat tiny=cv::Mat::zeros(mask.size(),CV_8U);tiny({0,0,8,8}).setTo(255);cv::Mat missing;
    require(cd::correctLocalLighting(r,c,tiny,1,opt,missing)["status"]=="insufficient_support"&&missing.empty(),"insufficient support preserves original path");
    auto p=on;p.maxAlignmentShiftX=1;p.maxAlignmentShiftY=1;
    cv::Mat moved;cv::Mat transform=(cv::Mat_<double>(2,3)<<1,0,12,0,1,0);cv::warpAffine(ref,moved,transform,ref.size(),cv::INTER_LINEAR,cv::BORDER_REPLICATE);
    const auto badPose=inspector.inspect(moved,p);require(badPose.reason=="shift_exceeded"&&badPose.native.photometric["status"]=="positioning_failed","bad positioning is not photometrically hidden");
    std::string err;
    {
        cd::App app(dir/"frames",dir/"config"/"test.json",dir/"logs");require(app.setReferenceFromImage(0,ref,err),err);
        require(app.setCamera(0,{{"photometric_enabled",true},{"photometric_max_change",18},{"photometric_radius",72},{"sensitivity",.9},{"reject_threshold",10},{"min_blob_area",3}},err),err);
        auto before=app.state()["cameras_info"][0];require(!app.setCamera(0,{{"photometric_radius",10},{"photometric_max_change",30}},err),"invalid settings rejected");
        require(app.state()["cameras_info"][0]==before,"validation atomic");err.clear();
        auto result=app.inspectUpload(0,normal,"shadow",false,err);require(!result["reject"].get<bool>()&&result["photometric"]["enabled"].get<bool>(),"API snapshot and verdict");
        require(app.setCamera(0,{{"feature_learning_enabled",true}},err),err);result=app.inspectUpload(0,normal,"combined",false,err);
        require(!result["reject"].get<bool>()&&result["learning_engine"]=="mobilenetv2-local-v1","compatible with feature mode");
    }
    {
        cd::App app(dir/"frames",dir/"config"/"test.json",dir/"logs");const auto state=app.state()["cameras_info"];
        require(state[0]["photometric_enabled"].get<bool>()&&state[0]["photometric_max_change"]==18&&state[0]["photometric_radius"]==72,"settings survive restart");
        require(!state[1]["photometric_enabled"].get<bool>(),"camera isolation");
    }
    const auto resolved=fs::weakly_canonical(dir);require(resolved.parent_path()==fs::weakly_canonical(fs::temp_directory_path())&&resolved.filename().string().rfind("photometric-test-",0)==0,"safe cleanup");fs::remove_all(resolved);
    std::cout<<"Photometric shadow/defect/cap/mask/scale/pose/persistence checks passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<" data="<<dir.string()<<"\n";return 1;}
}
