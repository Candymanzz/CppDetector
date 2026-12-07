#pragma once
#include "decision_log.h"
#include "geometric_store.h"
#include "../production/service/service.h"
#include "../inspect/inspector.h"
#include "../inspect/seam.h"
#include "../inspect/tuning.h"
#include <atomic>
#include <array>
#include <filesystem>
#include <memory>
#include <mutex>
#include <nlohmann/json.hpp>
#include <thread>

namespace cd {

using json = nlohmann::json;
namespace fs = std::filesystem;

constexpr int kCameras = 10;

// Owns cameras (reference, ROI, params), the emulated frame stream and the decision log.
class App {
public:
    App(fs::path sourceDir, fs::path configPath, fs::path logDir, fs::path legacyConfigPath = {});
    ~App();

    json state();    // full snapshot for the UI
    json status();   // light snapshot (polled)

    bool setCamera(int cam, const json& body, std::string& err);
    bool setGlobal(const json& body, std::string& err);
    bool setReferenceFromFrame(int cam, const std::string& frame, std::string& err);
    bool setReferenceFromImage(int cam, const cv::Mat& img, std::string& err);
    json inspectFrame(int cam, const std::string& frame, bool defect, std::string& err, bool keepOverlay = true);
    json inspectUpload(int cam, const cv::Mat& img, const std::string& name, bool defect, std::string& err);
    json learnRegion(int cam, const json& body, std::string& err);
    json learnedCases(int cam);
    bool deleteLearned(int cam, const std::string& id, std::string& err);
    bool learnedImage(int cam, const std::string& id, std::vector<uchar>& out);
    bool inspectedJpeg(int cam, uint64_t version, std::vector<uchar>& out);
    bool comparisonMapPng(int cam,uint64_t version,int kind,std::vector<uchar>& out);
    bool seamMaskPng(int cam, uint64_t version, std::vector<uchar>& out);
    bool confirmSeamReference(int cam,json& result,std::string& error);
    json inspectAll(int cam, bool defect, std::string& err);
    bool autoRoi(int cam, const std::string& frame, std::vector<cv::Point>& out, std::string& err);
    json tuningState(int cam,std::string& error);
    json tuningLabels(int cam,const json& body,std::string& error);
    json tuningPreview(int cam,const json& body,std::string& error);
    json tuningStart(int cam,const json& body,std::string& error);
    json tuningStatus(int cam,std::string& error);
    json tuningCancel(int cam,const std::string& id,std::string& error);
    json tuningApply(int cam,const std::string& id,std::string& error);
    std::vector<std::string> testFiles() const;                  // images in <frames>/../test-pr-ph
    bool readTestFile(const std::string& name, cv::Mat& out) const;
    void setRunning(bool on) { running_ = on; }

    bool frameJpeg(int cam, const std::string& frame, std::vector<uchar>& out);   // frame="" -> reference
    bool overlayJpeg(int cam, std::vector<uchar>& out);
    DecisionLog& log() { return log_; }

private:
    struct Cam {
        std::mutex m;
        fs::path dir;
        std::vector<std::string> frames;
        std::string refName;          // frame folder name or "upload"
        cv::Mat ref, inspected;
        cv::Mat geometricImage,geometricValid,geometricMask,geometricMapX,geometricMapY;
        cv::Rect geometricAutoBox;
        std::string product;
        std::vector<cv::Point> roi;
        InspectParams p;
        SeamParams seam;              // zone 1: label seam, a thin bright line (KB D18)
        SeamParams edge = [] {        // zone 2: label edge, a light/dark boundary (KB D19)
            SeamParams s;
            s.mode = SeamParams::Step;
            s.polarity = -1;
            s.bandHalf = 10;
            s.tolMid = s.tolEdge = 1.5;
            s.edgeFrac = 0;
            s.minContrast = 10;
            s.maxGap = 0.25;
            return s;
        }();
        Inspector insp;
        json last;
        std::vector<uchar> overlay;
        std::vector<uchar> seamMask;
        std::array<std::vector<uchar>,3> comparisonMaps;
        uint64_t ver = 0;
        uint64_t tuningRevision = 0;
        size_t cursor = 0;
        int64_t lastRejectSaveMs = 0;
    };

    fs::path refImagePath(int cam) const { return cfgPath_.parent_path() / ("ref_" + cfgPath_.stem().string() + "_cam" + std::to_string(cam) + ".png"); }
    bool validCam(int cam) const { return cam >= 0 && cam < kCameras; }
    bool readFrame(Cam& c, const std::string& frame, cv::Mat& out);
    TuningSnapshot tuningSnapshot(int cam);
    fs::path tuningLabelPath(int cam,const std::string& reference) const;
    json readTuningLabels(int cam,const std::string& reference) const;
    json inspectLocked(Cam& c, int id, const cv::Mat& img, const std::string& name,
                       const std::string& source, bool defect, bool keepOverlay = true);
    void rebuild(Cam& c);
    cas::Service& featureStore();
    GeometricStore& geometricStore();
    void save();
    void load();
    void tick();
    void loop();

    fs::path source_, cfgPath_, legacyCfgPath_;
    bool importedLegacy_ = false;
    cas::Service learning_;
    std::mutex featureStoreMutex_;
    std::unique_ptr<cas::Service> featureLearning_;
    std::mutex geometricStoreMutex_;
    std::unique_ptr<GeometricStore> geometricLearning_;
    DecisionLog log_;
    std::unique_ptr<Cam> cams_[kCameras];
    std::mutex saveM_;

    std::atomic<bool> running_{false}, quit_{false};
    std::atomic<int> periodMs_{1000};
    std::atomic<bool> defect_{false};
    std::atomic<uint64_t> batch_{0};
    std::atomic<double> batchMs_{0}, batchMaxFrameMs_{0};
    std::thread worker_;
    std::mutex tuningLabelsMutex_;
    TuningController tuner_;
};

}
