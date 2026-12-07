#pragma once
#include "inspector.h"
#include <atomic>
#include <functional>
#include <mutex>
#include <thread>

namespace cd {
struct TuningFrame {
    std::string name, fingerprint, label;
    cv::Mat image;
    std::vector<cv::Rect> regions;
};
struct TuningSnapshot {
    int camera=0;
    uint64_t revision=0;
    std::string referenceFingerprint, annotationSignature;
    cv::Mat reference;
    std::vector<cv::Point> roi;
    InspectParams params;
    SeamParams seam;
    std::vector<cas::LearnedRegion> learned, features;
    std::vector<GeometricCase> geometric;
    std::vector<TuningFrame> frames;
};
struct TuningObservation {
    std::string frame, label, fingerprint, reason;
    double score=0, ms=0;
    bool complete=true, fixedReject=false;
    std::vector<int> regionPixels;
    std::vector<cv::Rect> zones;
};
struct TuningAssessment {
    double threshold=0, meanMs=0, maxMs=0, margin=0;
    int falseRejects=0, missed=0, incomplete=0;
    bool feasible=false;
    nlohmann::json rows=nlohmann::json::array();
    int errors() const {return falseRejects+missed+incomplete;}
    nlohmann::json json() const;
};
nlohmann::json tuningParameters(const InspectParams& params);
TuningAssessment assessTuning(const std::vector<TuningObservation>& rows,double threshold,double maxMeanMs);
TuningAssessment chooseTuningThreshold(const std::vector<TuningObservation>& rows,double previous,double maxMeanMs);
std::vector<TuningObservation> evaluateTuning(const TuningSnapshot& snapshot,const InspectParams& params,
    const std::atomic<bool>& cancel,const std::function<void(int,int)>& progress={});

struct TuningJob {
    mutable std::mutex mutex;
    std::atomic<bool> cancel{false};
    std::string id, state="running", phase="Подготовка", error;
    TuningSnapshot snapshot;
    int tested=0, maxTrials=64, frameDone=0, frameTotal=0;
    double maxMeanMs=100;
    InspectParams proposal;
    nlohmann::json baseline, result;
    nlohmann::json json() const;
};

// One background search per App. It never uses the live camera Inspector.
class TuningController {
public:
    ~TuningController();
    std::shared_ptr<TuningJob> current() const;
    std::shared_ptr<TuningJob> start(TuningSnapshot snapshot,int trials,double maxMeanMs);
private:
    static void run(const std::shared_ptr<TuningJob>& job);
    mutable std::mutex mutex_;
    std::shared_ptr<TuningJob> job_;
    std::thread worker_;
};
}
