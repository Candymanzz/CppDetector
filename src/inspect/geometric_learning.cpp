#include "geometric_learning.h"
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <chrono>

namespace cd {
nlohmann::json GeometricLearning::prepare(const cas::Reference& reference,const std::vector<GeometricCase>& cases,
    const cas::Settings& settings,const PhotometricOptions& photo) {
    std::lock_guard<std::mutex> lock(mutex_);const auto started=std::chrono::steady_clock::now();
    std::vector<PreparedCase> prepared;preparation_=nlohmann::json::array();workSize_={};region_={};kernel_={};
    for(const auto& item:cases) {
        try {
            if(item.image.size()!=reference.size()||item.valid.size()!=reference.size()||item.scope.size()!=reference.size()||
               item.image.type()!=CV_8UC3||item.valid.type()!=CV_8U||item.scope.type()!=CV_8U)
                throw std::runtime_error("Invalid geometric sample pixels or masks");
            cas::InspectionGeometry geometry;geometry.prealigned=true;geometry.allowLearned=false;geometry.validReference=item.valid;
            cas::PhotometricCorrection correction;
            if(photo.enabled)correction=[&](const cv::Mat& ref,const cv::Mat& current,const cv::Mat& mask,double scale,cv::Mat& corrected,cas::InspectOutcome& out){out.photometric=correctLocalLighting(ref,current,mask,scale,photo,corrected);};
            const auto outcome=cas::inspectFrame(reference,item.image,settings,true,&geometry,{},correction);
            if(outcome.aligned.empty()||outcome.comparisonMask.empty()||outcome.surfaceSkipped)
                throw std::runtime_error("Sample cannot be prepared in the current inspection geometry");
            workSize_=outcome.workSize;region_=outcome.region;kernel_=outcome.envelopeKernel;
            cv::Mat scope;cv::resize(item.scope,scope,outcome.workSize,0,0,cv::INTER_AREA);cv::compare(scope,254,scope,cv::CMP_GT);
            cv::bitwise_and(scope,outcome.comparisonMask,scope);
            const auto bounds=cv::boundingRect(scope);
            const auto region=bounds&outcome.region;
            if(region.empty()) {preparation_.push_back({{"id",item.id},{"status","outside_region"}});continue;}
            PreparedCase p;p.id=item.id;p.region=region;p.mask=scope(region).clone();
            // Filter before cropping so tolerance at a local scope edge still has real context.
            const auto kernel=cv::getStructuringElement(cv::MORPH_RECT,outcome.envelopeKernel);
            cv::Mat lower,upper;cv::erode(outcome.aligned,lower,kernel);cv::dilate(outcome.aligned,upper,kernel);
            p.lower=lower(region-outcome.region.tl()).clone();p.upper=upper(region-outcome.region.tl()).clone();
            prepared.push_back(std::move(p));
        }catch(const std::exception& e){preparation_.push_back({{"id",item.id},{"status","sample_error"},{"error",e.what()}});}
    }
    cases_=std::move(prepared);
    const bool ready=std::none_of(preparation_.begin(),preparation_.end(),[](const auto& d){return d.at("status")=="sample_error";});
    return {{"ready",ready},{"prepared_cases",cases_.size()},{"diagnostics",preparation_},
        {"prepare_ms",std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count()}};
}

void GeometricLearning::compare(const cas::Prepared& prepared,const cv::Mat& current,cv::Mat& diff,
    cv::Rect region,double scale,const cas::Settings& settings,cas::InspectOutcome& out) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const double sensitivity=std::clamp(settings.sensitivity,0.,1.);
    const int threshold=cvRound(80-75*(prepared.upperCornerArea?std::min(1.,sensitivity*cas::kUpperCornerSensitivityMultiplier):sensitivity));
    auto flagged=[&](const cv::Mat& image,const cv::Mat& mask){cv::Mat energy;image.convertTo(energy,CV_8U,128./std::max(1,threshold));return cv::countNonZero((energy>63)&mask);};
    for(const auto& item:preparation_)out.learningDiagnostics.push_back(item);
    if(cases_.empty()&&preparation_.empty()){out.learningDiagnostics.push_back({{"status","no_samples"},{"method","geometric"},{"removed_pixels",0}});return;}
    if(!cases_.empty()&&(workSize_!=prepared.workSize||region_!=region||kernel_!=out.envelopeKernel)){
        out.learningDiagnostics.push_back({{"status","sample_error"},{"method","geometric"},{"removed_pixels",0},{"error","Sample preparation changed; rebuild the geometric cache"}});return;
    }
    for(const auto& item:cases_) {
        const auto overlap=item.region&region;if(overlap.empty())continue;
        const auto local=overlap-region.tl(),sample=overlap-item.region.tl();
        cv::Mat mask;cv::bitwise_and(item.mask(sample),prepared.roiMask(overlap),mask);
        const int before=flagged(diff(local),mask);
        nlohmann::json d={{"id",item.id},{"method","geometric"},{"status","no_anomaly"},{"candidate_pixels",before},
            {"removed_pixels",0},{"work_scale",scale},{"checked_pixels",cv::countNonZero(mask)}};
        if(before) {
            cv::Mat lo,hi,alternate,updated;
            cv::subtract(item.lower(sample),current(local),lo);cv::subtract(current(local),item.upper(sample),hi);cv::max(lo,hi,alternate);
            cv::min(diff(local),alternate,updated);updated.copyTo(diff(local),mask);
            const int removed=before-flagged(diff(local),mask);
            d["removed_pixels"]=removed;d["remaining_pixels"]=before-removed;d["status"]=removed?"matched":"no_effect";
            if(removed)out.matchedCaseIds.push_back(item.id);
        }
        out.learningDiagnostics.push_back(std::move(d));
    }
}
}
