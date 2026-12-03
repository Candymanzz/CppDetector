#include "geometric_store.h"
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <fstream>
#include <sstream>

namespace cd {
namespace {
std::string key(const std::string& text) {
    uint64_t value=1469598103934665603ull;for(unsigned char c:text){value^=c;value*=1099511628211ull;}
    std::ostringstream result;result<<std::hex<<value;return result.str();
}
void writeMask(const std::filesystem::path& path,const cv::Mat& mask) {
    if(std::filesystem::exists(path)) {
        const auto existing=cv::imread(path.string(),cv::IMREAD_GRAYSCALE);
        if(existing.size()!=mask.size()||cv::norm(existing,mask,cv::NORM_INF)!=0)throw std::runtime_error("Existing geometric mask does not match source identity");
        return;
    }
    const auto temp=path.string()+".tmp.png";
    if(!cv::imwrite(temp,mask))throw std::runtime_error("Cannot write geometric support mask");
    std::filesystem::rename(temp,path);
}
}
GeometricStore::GeometricStore(std::filesystem::path directory):directory_(std::move(directory)),store_(directory_,1){}
void GeometricStore::setReference(const std::string& product,const cv::Mat& image){std::lock_guard<std::mutex> lock(mutex_);store_.setReference(product,image);}
std::filesystem::path GeometricStore::maskPath(const nlohmann::json& item,const char* suffix) const {
    return directory_/"learned-regions"/("geometry-"+key(item.at("product_type").get<std::string>()+":"+item.at("source_inspection_id").get<std::string>())+suffix+".png");
}
nlohmann::json GeometricStore::add(const std::string& product,const cv::Mat& image,const cv::Mat& valid,const cv::Mat& scope,const std::string& source) {
    std::lock_guard<std::mutex> lock(mutex_);
    if(image.empty()||image.type()!=CV_8UC3||valid.type()!=CV_8U||scope.type()!=CV_8U||valid.size()!=image.size()||scope.size()!=image.size()||!cv::countNonZero(scope))
        throw std::invalid_argument("Invalid geometric normal sample");
    const auto ref=store_.reference(product);if(!ref)throw std::runtime_error("No geometric reference");
    int count=0;bool retry=false;const auto fingerprint=ref->fingerprint();
    for(const auto& item:store_.learnedCases(product))if(item.at("reference_fingerprint")==fingerprint){
        ++count;if(item.at("source_inspection_id")==source)retry=true;
    }
    if(count>=32&&!retry)throw std::runtime_error("Geometric normal sample limit (32) reached; remove an unused sample first");
    nlohmann::json identity={{"product_type",product},{"source_inspection_id",source}};
    writeMask(maskPath(identity,"-valid"),valid);writeMask(maskPath(identity,"-scope"),scope);
    auto item=store_.addLearnedRegion(product,image.clone(),{0,0,image.cols,image.rows},image.size(),source);
    const auto box=cv::boundingRect(scope);item["scope_bbox"]={{"x",box.x},{"y",box.y},{"width",box.width},{"height",box.height}};
    item["coordinate_space_name"]="primary-reference";return item;
}
nlohmann::json GeometricStore::cases(const std::string& product) {
    std::lock_guard<std::mutex> lock(mutex_);auto items=store_.learnedCases(product);const auto ref=store_.reference(product);const auto fingerprint=ref?ref->fingerprint():std::string{};
    for(auto& item:items){
        const auto valid=cv::imread(maskPath(item,"-valid").string(),cv::IMREAD_GRAYSCALE),scope=cv::imread(maskPath(item,"-scope").string(),cv::IMREAD_GRAYSCALE);
        item["active"]=ref&&item.at("reference_fingerprint")==fingerprint&&valid.size()==ref->size()&&scope.size()==ref->size()&&!scope.empty()&&!store_.learnedImage(item.at("id")).empty();
        item["coordinate_space_name"]="primary-reference";
        const auto box=scope.empty()?cv::Rect{}:cv::boundingRect(scope);item["scope_bbox"]={{"x",box.x},{"y",box.y},{"width",box.width},{"height",box.height}};
    }return items;
}
std::vector<GeometricCase> GeometricStore::active(const std::string& product) {
    std::lock_guard<std::mutex> lock(mutex_);std::vector<GeometricCase> result;const auto ref=store_.reference(product);if(!ref)return result;
    const auto fingerprint=ref->fingerprint();
    for(const auto& item:store_.learnedCases(product))if(item.at("reference_fingerprint")==fingerprint){
        auto valid=cv::imread(maskPath(item,"-valid").string(),cv::IMREAD_GRAYSCALE),scope=cv::imread(maskPath(item,"-scope").string(),cv::IMREAD_GRAYSCALE);
        auto image=store_.learnedImage(item.at("id"));
        if(valid.size()==ref->size()&&scope.size()==ref->size()&&image.size()==ref->size()&&!scope.empty())result.push_back({item.at("id"),image,valid,scope});
    }return result;
}
bool GeometricStore::remove(const std::string& product,const std::string& id) {
    std::lock_guard<std::mutex> lock(mutex_);
    for(const auto& item:store_.learnedCases(product))if(item.at("id")==id){
        if(!store_.deleteLearned(id))return false;
        std::error_code error;std::filesystem::remove(maskPath(item,"-valid"),error);std::filesystem::remove(maskPath(item,"-scope"),error);return true;
    }return false;
}
cv::Mat GeometricStore::image(const std::string& product,const std::string& id) {
    std::lock_guard<std::mutex> lock(mutex_);
    for(const auto& item:store_.learnedCases(product))if(item.at("id")==id){
        auto image=store_.learnedImage(id);const auto scope=cv::imread(maskPath(item,"-scope").string(),cv::IMREAD_GRAYSCALE);
        if(!image.empty()&&scope.size()==image.size()){const auto box=cv::boundingRect(scope);if(!box.empty())return image(box).clone();}
    }return {};
}
}
