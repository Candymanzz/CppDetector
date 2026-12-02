#pragma once
#include <opencv2/core.hpp>
#include <nlohmann/json.hpp>

namespace cd {
struct PhotometricOptions {
    bool enabled=false;
    double maxChange=20; // maximum extra correction in gray levels, per source pixel
    double radius=64; // spatial scale in original-frame pixels
};

// Operates after registration/global normalisation, before native pixel comparison.
// Transactional: original matrices are never modified, including on failure.
nlohmann::json correctLocalLighting(const cv::Mat& reference,const cv::Mat& current,
    const cv::Mat& mask,double workScale,const PhotometricOptions& options,cv::Mat& corrected);
}
