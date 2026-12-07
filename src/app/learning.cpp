#include "app.h"
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <cmath>
#include <algorithm>

namespace cd {
json App::learnRegion(int cam, const json& body, std::string& err) {
    if (!validCam(cam)) { err = "bad camera"; return {}; }
    Cam& c = *cams_[cam];
    std::lock_guard<std::mutex> lock(c.m);
    try {
        if(c.p.comparison.bypassesLearning(c.p.geometricLearningEnabled&&c.p.adaptiveRoi.enabled))throw std::invalid_argument("Normal learning is bypassed in isolated comparison mode");
        if(c.p.adaptiveRoi.enabled&&!c.p.geometricLearningEnabled)throw std::invalid_argument("Disable adaptive ROI before learning normal regions");
        if (!body.is_object() || !body.contains("version") || !body["version"].is_number_unsigned() ||
            body.at("version").get<uint64_t>() != c.ver || c.inspected.empty() || c.last.value("ver", uint64_t(0)) != c.ver)
            throw std::invalid_argument("Inspection changed; inspect the frame again");
        if (c.last.value("defect_injected", false)) throw std::invalid_argument("Cannot learn an injected defect");
        if(c.p.featureLearning.enabled && (!c.last.value("control_complete",true)||c.last.value("reason","")=="shift_exceeded"))
            throw std::invalid_argument("Cannot learn an unregistered or incomplete inspection");
        if (c.last.value("verdict", "") == "NO_REFERENCE") throw std::invalid_argument("No matching reference");
        const auto b = body.contains("bbox") ? body.at("bbox") : c.last.value("learning_bbox", json(nullptr));
        if (b.is_null()) throw std::invalid_argument("No anomalies on the heatmap to learn");
        for (auto k : {"x", "y", "width", "height"})
            if (!b.at(k).is_number_integer()) throw std::invalid_argument("Region coordinates must be integers");
        const int x=b.at("x"), y=b.at("y"), w=b.at("width"), h=b.at("height");
        if (x<0 || y<0 || w<=0 || h<=0 || x>=c.inspected.cols || y>=c.inspected.rows ||
            w>c.inspected.cols-x || h>c.inspected.rows-y) throw std::invalid_argument("Region outside frame");
        cv::Rect box(x,y,w,h);
        if(c.p.geometricLearningEnabled) {
            if(!c.last.value("control_complete",false)||!c.last.value("geometric_learning_available",false)||c.geometricImage.empty()||c.geometricValid.empty()||c.geometricMask.empty())
                throw std::invalid_argument("No complete pinned geometric inspection; inspect again");
            cv::Mat scope=cv::Mat::zeros(c.inspected.size(),CV_8U);
            if(body.contains("bbox")) {
                cv::Mat selected=cv::Mat::zeros(c.inspected.size(),CV_8U);selected(box).setTo(255);
                cv::remap(selected,scope,c.geometricMapX,c.geometricMapY,cv::INTER_NEAREST,cv::BORDER_CONSTANT);
            } else if(!c.geometricAutoBox.empty())scope(c.geometricAutoBox).setTo(255);
            scope &= c.geometricMask;scope &= c.geometricValid;
            if(!cv::countNonZero(scope))throw std::invalid_argument("No checked canonical area to accept");
            const auto source=cas::Reference(c.ref).fingerprint()+":"+cas::Reference(c.geometricImage).fingerprint()+":"+cas::Reference(c.geometricValid).fingerprint()+":"+cas::Reference(scope).fingerprint();
            auto& store=geometricStore();store.setReference(c.product,c.ref);
            auto item=store.add(c.product,c.geometricImage,c.geometricValid,scope,source);
            item["display_bbox"]=b;
            auto prepared=c.insp.setGeometricLearned(store.active(c.product));
            ++c.tuningRevision;
            return {{"saved",true},{"accepted_cases",json::array({item})},{"geometric",prepared}};
        }
        cv::Mat pixels=c.inspected;
        auto& store=c.p.featureLearning.enabled?featureStore():learning_;
        if(c.p.featureLearning.enabled) {
            box=featureLearningBounds(box,c.inspected.size());
            const auto shift=c.last.at("applied_shift");const double dx=shift.at(0),dy=shift.at(1);
            const int left=std::max(0,int(std::ceil(-dx))),top=std::max(0,int(std::ceil(-dy)));
            const int right=std::min(pixels.cols,int(std::floor(pixels.cols-dx))),bottom=std::min(pixels.rows,int(std::floor(pixels.rows-dy)));
            box &= cv::Rect(left,top,std::max(0,right-left),std::max(0,bottom-top));
            if(box.empty())throw std::invalid_argument("No valid aligned learning area");
            const cv::Mat transform=(cv::Mat_<double>(2,3)<<1,0,-dx,0,1,-dy);
            cv::Mat aligned;
            cv::warpAffine(c.inspected,aligned,transform,c.inspected.size(),cv::INTER_LINEAR,cv::BORDER_CONSTANT);
            pixels=std::move(aligned);
        }
        // Durable source identity: retry of the same frame/rectangle is idempotent, including after restart.
        const auto source = cas::Reference(c.inspected).fingerprint() + ":" + b.dump();
        auto item = store.addLearnedRegion(c.product, pixels(box).clone(), box, c.inspected.size(), source);
        json features;
        if(c.p.featureLearning.enabled)features=c.insp.setFeatureLearned(store.reference(c.product)->learned());
        else c.insp.setLearned(store.reference(c.product)->learned());
        ++c.tuningRevision;
        return {{"saved",true},{"accepted_cases",json::array({item})},{"features",features}};
    } catch (const std::exception& e) { err=e.what(); return {}; }
}
json App::learnedCases(int cam) {
    if (!validCam(cam)) return json::array();
    Cam& c=*cams_[cam]; std::lock_guard<std::mutex> lock(c.m);
    if(c.p.geometricLearningEnabled) {auto& store=geometricStore();if(!c.ref.empty())store.setReference(c.product,c.ref);return store.cases(c.product);}
    auto& store=c.p.featureLearning.enabled?featureStore():learning_;
    auto cases=store.learnedCases(c.product);
    const auto fingerprint=c.ref.empty()?std::string{}:cas::Reference(c.ref).fingerprint();
    for(auto& item:cases) item["active"]=item.at("reference_fingerprint")==fingerprint;
    return cases;
}
bool App::deleteLearned(int cam,const std::string& id,std::string& err) {
    if (!validCam(cam) || id.empty()) { err="bad camera or case id"; return false; }
    Cam& c=*cams_[cam]; std::lock_guard<std::mutex> lock(c.m);
    try {
        if(c.p.geometricLearningEnabled) {
            auto& store=geometricStore();
            if(!store.remove(c.product,id)){err="case not found";return false;}
            c.insp.setGeometricLearned(store.active(c.product));++c.tuningRevision;return true;
        }
        auto& store=c.p.featureLearning.enabled?featureStore():learning_;
        bool found=false;
        for(const auto& item:store.learnedCases(c.product)) if(item.at("id")==id) found=true;
        if(!found) {err="case not found";return false;}
        store.deleteLearned(id);
        ++c.tuningRevision;
        if(c.p.featureLearning.enabled)c.insp.setFeatureLearned(store.reference(c.product)->learned());
        else c.insp.setLearned(store.reference(c.product)->learned());
        return true;
    } catch(const std::exception& e) {err=e.what();return false;}
}
bool App::learnedImage(int cam,const std::string& id,std::vector<uchar>& out) {
    if(!validCam(cam)) return false;
    Cam& c=*cams_[cam]; std::lock_guard<std::mutex> lock(c.m);
    if(c.p.geometricLearningEnabled){const auto img=geometricStore().image(c.product,id);return !img.empty()&&cv::imencode(".jpg",img,out);}
    auto& store=c.p.featureLearning.enabled?featureStore():learning_;
    for(const auto& item:store.learnedCases(c.product)) if(item.at("id")==id) {
        auto img=store.learnedImage(id); return !img.empty() && cv::imencode(".jpg",img,out);
    }
    return false;
}
bool App::inspectedJpeg(int cam,uint64_t version,std::vector<uchar>& out) {
    if(!validCam(cam)) return false;
    Cam& c=*cams_[cam];std::lock_guard<std::mutex> lock(c.m);
    return version==c.ver && !c.inspected.empty() && cv::imencode(".jpg",c.inspected,out);
}
bool App::comparisonMapPng(int cam,uint64_t version,int kind,std::vector<uchar>& out) {
    if(!validCam(cam)||kind<0||kind>=3)return false;
    auto& c=*cams_[cam];std::lock_guard<std::mutex> lock(c.m);
    if(version!=c.ver||c.last.value("ver",uint64_t(0))!=c.ver||c.comparisonMaps[kind].empty())return false;
    out=c.comparisonMaps[kind];return true;
}

}
