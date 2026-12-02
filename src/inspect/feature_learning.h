#pragma once
#include "../production/core/inspector.h"
#include <memory>
#include <mutex>

namespace cd {
struct FeatureLearningOptions {
    bool enabled = false;
    double distance = .12; // cosine distance, not a probability
    double detailLimit = 24; // high-frequency residual in gray levels
    int maxTiles = 8; // excess candidates remain subject to the original comparison
};

// Fixed reference-coordinate grid: 64px tiles with 16px of context on each side.
cv::Rect featureLearningBounds(cv::Rect requested, cv::Size frame);
std::string featureModelPath();

class FeatureLearning {
public:
    FeatureLearning();
    ~FeatureLearning();
    void setCases(std::vector<cas::LearnedRegion> cases);
    nlohmann::json prepare(cv::Size frame); // called on save/load/settings, outside frame inspection
    void compare(const cv::Mat& bgr, const cas::Prepared& prepared, cv::Mat& diff,
                 cv::Rect region, double scale, const FeatureLearningOptions& options,
                 const cas::Settings& settings, cas::InspectOutcome& out) const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
