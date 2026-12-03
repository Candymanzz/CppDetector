#pragma once
#include "../production/core/inspector.h"
#include "photometric.h"
#include <mutex>

namespace cd {
struct GeometricCase {
    std::string id;
    cv::Mat image; // full raw image already registered in primary-reference coordinates
    cv::Mat valid; // source footprint before native inspection-mask erosion
    cv::Mat scope; // explicitly accepted pixels, also in primary-reference coordinates
};

class GeometricLearning {
public:
    nlohmann::json prepare(const cas::Reference& reference,const std::vector<GeometricCase>& cases,
                          const cas::Settings& settings,const PhotometricOptions& photometric);
    void compare(const cas::Prepared& prepared,const cv::Mat& current,cv::Mat& diff,
                 cv::Rect region,double scale,const cas::Settings& settings,cas::InspectOutcome& out) const;
private:
    struct PreparedCase {std::string id;cv::Rect region;cv::Mat lower,upper,mask;};
    mutable std::mutex mutex_;
    std::vector<PreparedCase> cases_;
    nlohmann::json preparation_=nlohmann::json::array();
    cv::Size workSize_,kernel_;
    cv::Rect region_;
};
}
