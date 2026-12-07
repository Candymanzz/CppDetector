#pragma once
#include "../production/core/inspector.h"
#include "seam.h"
#include "learning_matcher.h"
#include "adaptive_roi.h"
#include "seam_reference.h"
#include "feature_learning.h"
#include "photometric.h"
#include "geometric_learning.h"
#include "comparison.h"
#include <memory>
#include <string>
#include <vector>

namespace cd {
inline constexpr const char* kInspectionEngine = "cpp-detector-eefefce4";
inline constexpr const char* kEngineSourceCommit = "eefefce455ea93a2184c8d4e9178a0f1eb45847a";

// The local UI uses percentages for threshold/score. Everything else is native production units.
struct InspectParams : cas::Settings {
    double rejectThreshold = 60.0; // native threshold * 100
    double downscale = 1.0;        // native inspect_scale
    LearningOptions learning;
    FeatureLearningOptions featureLearning;
    bool geometricLearningEnabled=false;
    ComparisonOptions comparison;
    PhotometricOptions photometric;
    bool labelTrackingEnabled = true; // keeps the confirmed outline when temporarily disabled
    std::vector<cv::Point> labelOutline; // confirmed label boundary in reference pixels

    AdaptiveRoiOptions adaptiveRoi;
    std::vector<std::vector<cv::Point>> exclusions; // camera/reference pixel coordinates

    cas::Settings nativeSettingsWithExclusions(cv::Size size) const {
        auto s=nativeSettings();s.exclusions.clear();
        for(const auto& polygon:exclusions) {
            cas::NormPolygon points;
            for(const auto& q:polygon)points.emplace_back(q.x/double(std::max(1,size.width-1)),q.y/double(std::max(1,size.height-1)));
            s.exclusions.push_back(std::move(points));
        }
        return s;
    }
    cas::Settings nativeSettings() const {
        cas::Settings s = *this;
        s.threshold = rejectThreshold / 100.0;
        s.inspectScale = downscale;
        s.learningRobustEnabled = learning.robust;
        s.learningShadowEnabled = learning.shadows;
        s.learningSearchRadius = learning.searchRadius;
        return s;
    }
    void applyNativeSettings(const cas::Settings& s) {
        static_cast<cas::Settings&>(*this) = s;
        rejectThreshold = s.threshold * 100.0;
        downscale = s.inspectScale;
        learning = {s.learningRobustEnabled, s.learningShadowEnabled, s.learningSearchRadius};
    }
};

struct InspectResult {
    double score = 0.0;             // native anomaly_score * 100, NOT anomalous area percent
    bool reject = false;
    std::string reason;
    cv::Point2d shift, shiftLimit;   // original-frame px
    cv::Size envelopeKernel{1, 1};
    std::vector<cv::Rect> zones;    // original-frame coordinates
    cv::Mat heatmap;                // native buildHeatmap energy (0..255), <= 512 px wide
    int diffThreshold = 0;
    double ms = 0.0, heatmapMs = 0.0;
    nlohmann::json learningDiagnostics = nlohmann::json::array();
    double learningMs = 0;
    cas::InspectOutcome native;     // unchanged native calculations, also used by parity tests
    cas::Settings settings;
    std::vector<std::vector<cv::Point>> exclusions;
    SeamResult seam;               // native two-endpoint seam result adapted only for the local UI
    bool controlComplete = true;
    AdaptiveRoiResult adaptive;
    cv::Mat geometricAcceptanceMask;
};

class Inspector {
public:
    void setReference(const cv::Mat& bgr, const std::vector<cv::Point>& roi, const InspectParams& p);
    void configureSeamReference(const SeamParams& params);
    bool confirmSeamReference(SeamParams& params,std::string& error);
    nlohmann::json seamReferenceInfo() const;
    InspectResult inspect(const cv::Mat& bgr, const InspectParams& p, const SeamParams* seam = nullptr) const;
    void setLearned(std::vector<cas::LearnedRegion> regions) { if (reference_) reference_->setLearned(std::move(regions)); }
    nlohmann::json setFeatureLearned(std::vector<cas::LearnedRegion> regions) {
        featureLearning_->setCases(std::move(regions));
        return featureEnabled_ && hasReference() ? featureLearning_->prepare(reference_->size()) : nlohmann::json::object();
    }
    nlohmann::json setGeometricLearned(const std::vector<GeometricCase>& cases) {
        return reference_?geometricLearning_->prepare(*reference_,cases,referenceParams_.nativeSettingsWithExclusions(reference_->size()),referenceParams_.photometric):nlohmann::json::object();
    }
    bool hasReference() const { return reference_ && !reference_->bgr().empty(); }
private:
    std::shared_ptr<cas::Reference> reference_;
    cv::Mat referenceChroma_;
    ChromaEnvelope referenceChromaEnvelope_;
    cv::Rect referenceChromaRegion_;
    std::shared_ptr<const SeamReference> seamReference_;
    std::string seamReferenceReason_;
    std::shared_ptr<const AdaptiveRoiReference> adaptiveReference_;
    std::shared_ptr<FeatureLearning> featureLearning_ = std::make_shared<FeatureLearning>();
    bool featureEnabled_ = false;
    InspectParams referenceParams_;
    std::shared_ptr<GeometricLearning> geometricLearning_=std::make_shared<GeometricLearning>();
};
}
