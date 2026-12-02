#include "feature_learning.h"
#include <opencv2/dnn.hpp>
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <set>

#ifndef CD_MODEL_PATH
#define CD_MODEL_PATH "models/mobilenetv2-12.onnx"
#endif

namespace cd {
namespace {
using Clock = std::chrono::steady_clock;
double elapsed(Clock::time_point start) { return std::chrono::duration<double,std::milli>(Clock::now()-start).count(); }
constexpr int tileSize=64, context=16, cropSize=96, inputSize=64, cells=8, channels=56;
constexpr size_t maxTilesInBank=256, maxExamples=4;
struct Patch { cv::Mat descriptors, detail; std::string id; };

cv::Mat detailImage(const cv::Mat& bgr) {
    cv::Mat gray, f, smooth;
    cv::cvtColor(bgr,gray,cv::COLOR_BGR2GRAY);gray.convertTo(f,CV_32F);
    cv::GaussianBlur(f,smooth,{},2.0);
    return f-smooth;
}

// One cached CPU network per camera; OpenCV Net is not safe for concurrent setInput.
class Extractor {
public:
    Patch extract(const cv::Mat& bgr,cv::Point core) {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto path=featureModelPath();
        if(net_.empty() || path!=path_) {
            net_=cv::dnn::readNetFromONNX(path);
            net_.setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);
            net_.setPreferableTarget(cv::dnn::DNN_TARGET_CPU);
            // Pinned ONNX Model Zoo graph: residual stage outputs, strides 4 and 8.
            names_.clear();
            for(const auto& suffix : {"Add_15","Conv_20"}) {
                std::string found;
                for(const auto& name:net_.getLayerNames())
                    if(name==suffix || name==std::string("onnx_node!")+suffix) found=name;
                if(found.empty()) throw std::runtime_error("Unsupported MobileNetV2 graph: missing "+std::string(suffix));
                names_.push_back(found);
            }
            path_=path;
        }
        cv::Mat rgb,f;
        cv::cvtColor(bgr,rgb,cv::COLOR_BGR2RGB);rgb.convertTo(f,CV_32FC3,1./255.);
        // Compare local print/texture, rather than memorising one smooth illumination contour.
        // The independent native-resolution detail guard below still sees the original pixels.
        cv::Mat illumination;
        cv::GaussianBlur(f,illumination,{},6.0);
        f=f-illumination+cv::Scalar(.5,.5,.5);
        cv::subtract(f,cv::Scalar(.485,.456,.406),f);
        cv::divide(f,cv::Scalar(.229,.224,.225),f);
        net_.setInput(cv::dnn::blobFromImage(f,1.,{inputSize,inputSize}));
        std::vector<cv::Mat> maps;net_.forward(maps,names_);
        if(maps.size()!=2 || maps[0].dims!=4 || maps[0].size[1]!=24 || maps[0].size[2]!=16 ||
           maps[1].dims!=4 || maps[1].size[1]!=32 || maps[1].size[2]!=8)
            throw std::runtime_error("Unexpected MobileNetV2 feature shape");
        Patch result;result.descriptors=cv::Mat(cells*cells,channels,CV_32F);
        for(int y=0;y<cells;++y)for(int x=0;x<cells;++x) {
            float* dst=result.descriptors.ptr<float>(y*cells+x);int channel=0;
            for(int layer=0;layer<2;++layer) {
                const int width=maps[layer].size[3],count=maps[layer].size[1];
                const double px=(core.x+x*8+4.)*width/cropSize-.5;
                const double py=(core.y+y*8+4.)*width/cropSize-.5;
                const int ix=std::clamp(int(std::floor(px)),0,width-2),iy=std::clamp(int(std::floor(py)),0,width-2);
                const float fx=float(std::clamp(px-ix,0.,1.)),fy=float(std::clamp(py-iy,0.,1.));
                double norm=0;const int base=channel;
                for(int c=0;c<count;++c) {
                    const float* src=maps[layer].ptr<float>(0,c);
                    const float v=(1-fy)*((1-fx)*src[iy*width+ix]+fx*src[iy*width+ix+1])+
                        fy*((1-fx)*src[(iy+1)*width+ix]+fx*src[(iy+1)*width+ix+1]);
                    dst[channel++]=v;norm+=v*v;
                }
                const float factor=float(1./std::sqrt(std::max(1e-12,norm)*2));
                for(int c=base;c<channel;++c)dst[c]*=factor;
            }
            double norm=0;for(int c=0;c<channels;++c)norm+=dst[c]*dst[c];
            if(norm>1e-12){const float factor=float(1./std::sqrt(norm));for(int c=0;c<channels;++c)dst[c]*=factor;}
        }
        result.detail=detailImage(bgr)({core.x,core.y,tileSize,tileSize}).clone();
        return result;
    }
private:
    std::mutex mutex_;cv::dnn::Net net_;std::string path_;std::vector<std::string> names_;
};
cv::Rect patchRect(int x,int y,cv::Size frame) {
    const int left=std::max(0,std::min(x-context,frame.width-cropSize))/8*8;
    const int top=std::max(0,std::min(y-context,frame.height-cropSize))/8*8;
    return {left,top,cropSize,cropSize};
}
}

std::string featureModelPath() {
    if(const char* overridePath=std::getenv("CPPDETECTOR_FEATURE_MODEL")) return overridePath;
    return CD_MODEL_PATH;
}

cv::Rect featureLearningBounds(cv::Rect box,cv::Size frame) {
    cv::Rect result;
    if(frame.width<cropSize||frame.height<cropSize)return result;
    for(int y=0;y+tileSize<=frame.height;y+=tileSize)for(int x=0;x+tileSize<=frame.width;x+=tileSize)
        if(!(cv::Rect(x,y,tileSize,tileSize)&box).empty()) {
            const auto patch=patchRect(x,y,frame);result=result.empty()?patch:result|patch;
        }
    return result;
}

struct FeatureLearning::Impl {
    std::mutex mutex;
    Extractor extractor;
    std::vector<cas::LearnedRegion> cases;
    std::map<std::pair<int,int>,std::vector<Patch>> bank;
    bool prepared=false;
    std::string error;
};
FeatureLearning::FeatureLearning():impl_(std::make_unique<Impl>()){}
FeatureLearning::~FeatureLearning()=default;
void FeatureLearning::setCases(std::vector<cas::LearnedRegion> cases) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if(cases.size()==impl_->cases.size() && std::equal(cases.begin(),cases.end(),impl_->cases.begin(),[](const auto& a,const auto& b){return a.id==b.id&&a.bbox==b.bbox;}))return;
    impl_->cases=std::move(cases);impl_->bank.clear();impl_->prepared=false;
}

nlohmann::json FeatureLearning::prepare(cv::Size frame) {
    const auto started=Clock::now();std::lock_guard<std::mutex> lock(impl_->mutex);
    try {
        if(!impl_->prepared) {
            decltype(impl_->bank) bank;
            for(auto it=impl_->cases.rbegin();it!=impl_->cases.rend();++it) {
                const auto& item=*it;
                if(item.bgr.empty()||item.bgr.size()!=item.bbox.size())continue;
                for(int y=0;y+tileSize<=frame.height;y+=tileSize)for(int x=0;x+tileSize<=frame.width;x+=tileSize) {
                    const auto box=patchRect(x,y,frame);if((box&item.bbox)!=box)continue;
                    const auto key=std::make_pair(x,y);auto found=bank.find(key);
                    if(found==bank.end() && bank.size()>=maxTilesInBank)continue;
                    auto& samples=bank[key];if(samples.size()>=maxExamples)continue;
                    auto patch=impl_->extractor.extract(item.bgr(box-item.bbox.tl()),cv::Point(x,y)-box.tl());patch.id=item.id;
                    samples.push_back(std::move(patch));
                }
            }
            impl_->bank=std::move(bank);impl_->prepared=true;impl_->error.clear();
        }
    }catch(const std::exception& e){impl_->error=e.what();}
    return {{"ready",impl_->prepared},{"error",impl_->error},{"bank_tiles",impl_->bank.size()},{"prepare_ms",elapsed(started)}};
}

void FeatureLearning::compare(const cv::Mat& bgr,const cas::Prepared& prepared,cv::Mat& diff,
    cv::Rect region,double scale,const FeatureLearningOptions& options,const cas::Settings& settings,cas::InspectOutcome& out) const {
    const auto started=Clock::now();std::lock_guard<std::mutex> lock(impl_->mutex);
    nlohmann::json d={{"engine","mobilenetv2-local-v1"},{"status","no_samples"},{"removed_pixels",0},
        {"tiles_checked",0},{"tiles_deferred",0},{"accepted_cells",0},{"detail_blocked_cells",0},
        {"distance_limit",options.distance},{"detail_limit",options.detailLimit},{"cache_build_ms",0},
        {"inference_ms",0},{"bank_tiles",impl_->bank.size()},{"matches",nlohmann::json::array()}};
    try {
        if(impl_->cases.empty()) {out.learningDiagnostics.push_back(d);return;}
        if(!impl_->prepared) {
            d["status"]="feature_error";d["error"]=impl_->error.empty()?"Feature bank has not been prepared":impl_->error;
            out.learningDiagnostics.push_back(d);return;
        }
        d["bank_tiles"]=impl_->bank.size();
        if(impl_->bank.empty()){d["status"]="no_complete_tiles";out.learningDiagnostics.push_back(d);return;}
        const double sensitivity=std::clamp(settings.sensitivity,0.,1.);
        const int threshold=cvRound(80.-75.*(prepared.upperCornerArea>0?std::min(1.,sensitivity*cas::kUpperCornerSensitivityMultiplier):sensitivity));
        cv::Mat checked=prepared.roiMask(region),energy,candidate;
        diff.convertTo(energy,CV_8U,128./std::max(1,threshold));candidate=energy>63;
        cv::bitwise_and(candidate,checked,candidate);
        struct Candidate {std::pair<int,int> key;cv::Rect work;int pixels;};
        std::vector<Candidate> pending;
        const double sx=double(prepared.workSize.width)/bgr.cols,sy=double(prepared.workSize.height)/bgr.rows;
        for(const auto& [key,samples]:impl_->bank) {
            const int x=cvRound(key.first*sx)-region.x,y=cvRound(key.second*sy)-region.y;
            cv::Rect work(x,y,cvRound((key.first+tileSize)*sx)-region.x-x,cvRound((key.second+tileSize)*sy)-region.y-y);
            work &= cv::Rect({},diff.size());if(work.empty())continue;
            const int count=cv::countNonZero(candidate(work));if(count)pending.push_back({key,work,count});
        }
        std::sort(pending.begin(),pending.end(),[](const auto& a,const auto& b){return a.pixels>b.pixels;});
        d["tiles_deferred"]=std::max(0,int(pending.size())-options.maxTiles);
        if(pending.empty()){d["status"]="no_anomaly";out.learningDiagnostics.push_back(d);return;}
        cv::Mat aligned;const cv::Mat transform=(cv::Mat_<double>(2,3)<<1,0,-out.shift.x,0,1,-out.shift.y);
        cv::warpAffine(bgr,aligned,transform,bgr.size(),cv::INTER_LINEAR,cv::BORDER_CONSTANT);
        cv::Mat updated=diff.clone();
        std::set<std::string> matched;int removed=0,accepted=0,blocked=0,processed=0;
        const auto inferenceStart=Clock::now();
        for(const auto& task:pending) {
            if(processed>=options.maxTiles)break;
            const auto patch=patchRect(task.key.first,task.key.second,bgr.size());
            // All context must originate in the real current frame, not warp border padding.
            if(patch.x+out.shift.x<0||patch.y+out.shift.y<0||patch.br().x+out.shift.x>bgr.cols||patch.br().y+out.shift.y>bgr.rows)continue;
            ++processed;auto current=impl_->extractor.extract(aligned(patch),cv::Point(task.key.first,task.key.second)-patch.tl());
            cv::Mat allow=cv::Mat::zeros(tileSize,tileSize,CV_8U);
            for(int y=0;y<cells;++y)for(int x=0;x<cells;++x) {
                const int row=y*cells+x;const cv::Rect cell(x*8,y*8,8,8);
                bool similar=false,passed=false;std::string id;
                for(const auto& sample:impl_->bank.at(task.key)) {
                    const double distance=std::max(0.,1.-current.descriptors.row(row).dot(sample.descriptors.row(row)));
                    if(distance>options.distance)continue;
                    similar=true;cv::Mat error;cv::absdiff(current.detail(cell),sample.detail(cell),error);
                    double peak=0;cv::minMaxLoc(error,nullptr,&peak);
                    if(peak<=options.detailLimit){passed=true;id=sample.id;break;}
                }
                if(passed){allow(cell).setTo(255);++accepted;matched.insert(id);}
                else if(similar)++blocked;
            }
            cv::Mat workAllow;
            const int x=cvRound(task.key.first*sx)-region.x,y=cvRound(task.key.second*sy)-region.y;
            const cv::Rect fullWork(x,y,cvRound((task.key.first+tileSize)*sx)-region.x-x,cvRound((task.key.second+tileSize)*sy)-region.y-y);
            cv::resize(allow,workAllow,fullWork.size(),0,0,cv::INTER_NEAREST);
            const auto selection=workAllow(task.work-fullWork.tl());
            cv::Mat actual;cv::bitwise_and(selection,candidate(task.work),actual);
            removed+=cv::countNonZero(actual);updated(task.work).setTo(0,actual);
        }
        updated.copyTo(diff);
        d["inference_ms"]=elapsed(inferenceStart);d["tiles_checked"]=processed;
        d["accepted_cells"]=accepted;d["detail_blocked_cells"]=blocked;d["removed_pixels"]=removed;
        d["status"]=removed?"matched":"no_effect";
        if(removed)for(const auto& id:matched){out.matchedCaseIds.push_back(id);d["matches"].push_back(id);}
    } catch(const std::exception& e) {
        // No classical learned matcher fallback: the original reference diff remains authoritative.
        d["status"]="feature_error";d["error"]=e.what();
    }
    d["total_ms"]=elapsed(started);out.learningDiagnostics.push_back(std::move(d));
}
}
