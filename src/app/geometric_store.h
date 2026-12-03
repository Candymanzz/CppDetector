#pragma once
#include "../production/service/service.h"
#include "../inspect/geometric_learning.h"
#include <filesystem>
#include <mutex>

namespace cd {
// Separate canonical-image/mask store. Metadata is published only after both masks exist.
class GeometricStore {
public:
    explicit GeometricStore(std::filesystem::path directory);
    void setReference(const std::string& product,const cv::Mat& image);
    nlohmann::json add(const std::string& product,const cv::Mat& image,const cv::Mat& valid,const cv::Mat& scope,const std::string& source);
    nlohmann::json cases(const std::string& product);
    std::vector<GeometricCase> active(const std::string& product);
    bool remove(const std::string& product,const std::string& id);
    cv::Mat image(const std::string& product,const std::string& id);
private:
    std::filesystem::path maskPath(const nlohmann::json& item,const char* suffix) const;
    std::filesystem::path directory_;
    cas::Service store_;
    std::mutex mutex_;
};
}
