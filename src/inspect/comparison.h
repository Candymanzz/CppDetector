#pragma once
#include "../production/core/inspector.h"

namespace cd {
struct ComparisonOptions {
    bool roiGuard=false, paired=false, budget=false, diagnostics=false, separatePose=false, color=false;
    double maxSuppressedFraction=.10, searchRadius=96, colorThreshold=8;
    nlohmann::json toJson() const;
    std::string apply(const nlohmann::json& j);
    bool isolated() const {return paired||color;}
    bool bypassesLearning(bool geometric) const {return paired||(color&&!geometric);}
    bool active() const {return roiGuard||paired||budget||diagnostics||color;}
};

cv::Mat prepareComparisonChroma(const cv::Mat& bgr,cv::Size size);
struct ChromaTiming {double envelopeMs=0, distanceMs=0;};
struct ChromaEnvelope {cv::Mat lower,upper,mask;cv::Size kernel;};
ChromaEnvelope prepareChromaEnvelope(const cv::Mat& reference,cv::Size kernel,const cv::Mat& mask={});
cv::Mat compareChroma(const cv::Mat& reference,const cv::Mat& current,const cv::Mat& mask,
    cv::Size kernel,double colorThreshold,double sensitivity,ChromaTiming* timing=nullptr,const ChromaEnvelope* cached=nullptr);

// Current/reference are the same post-registration, post-photometry gray images
// used by the native comparison. All output masks stay inside the checked ROI.
void compareSurface(const cv::Mat& reference,const cv::Mat& current,const cv::Mat& mask,
    double scale,const cas::Settings& settings,const ComparisonOptions& options,
    cv::Mat& diff,cas::InspectOutcome& out,const cv::Mat& colorEvidence={},cv::Mat* luminanceOutput=nullptr);
}
