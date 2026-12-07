#include "tuning.h"
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <set>
#include <stdexcept>

namespace cd {
using json=nlohmann::json;
namespace {
bool regionFound(const TuningObservation& row) {
    return !row.regionPixels.empty()&&std::all_of(row.regionPixels.begin(),row.regionPixels.end(),[](int count){return count>=3;});
}
bool better(const TuningAssessment& a,const TuningAssessment& b,double previous) {
    if(a.errors()!=b.errors())return a.errors()<b.errors();
    if(a.missed!=b.missed)return a.missed<b.missed;
    if(a.feasible!=b.feasible)return a.feasible;
    if(std::abs(a.margin-b.margin)>.000001)return a.margin>b.margin;
    return std::abs(a.threshold-previous)<std::abs(b.threshold-previous);
}
json rectangles(const std::vector<cv::Rect>& boxes) {
    auto result=json::array();for(const auto& b:boxes)result.push_back({b.x,b.y,b.width,b.height});return result;
}
}
json tuningParameters(const InspectParams& p) {
    return {{"sensitivity",p.sensitivity},{"shift_tolerance_x",p.shiftToleranceX},{"shift_tolerance_y",p.shiftToleranceY},
        {"comparison_color_enabled",p.comparison.color},{"comparison_color_threshold",p.comparison.colorThreshold},{"min_blob_area",p.minBlobArea},{"reject_threshold",p.rejectThreshold}};
}
json TuningAssessment::json() const {
    return {{"threshold",threshold},{"false_rejects",falseRejects},{"missed_defects",missed},{"incomplete",incomplete},
        {"errors",errors()},{"mean_ms",meanMs},{"max_ms",maxMs},{"margin",margin},{"feasible",feasible},{"rows",rows}};
}
TuningAssessment assessTuning(const std::vector<TuningObservation>& observations,double threshold,double maxMeanMs) {
    TuningAssessment result;result.threshold=threshold;result.margin=100;
    for(const auto& row:observations) {
        const bool reject=row.fixedReject||row.score>=threshold;
        const bool found=regionFound(row);
        std::string problem;
        if(!row.complete){++result.incomplete;problem="Контроль не выполнен: "+row.reason;}
        else if(row.label=="good"&&reject){++result.falseRejects;problem="Годный кадр отклонён";}
        else if(row.label=="bad"&&(!reject||!found)){++result.missed;problem=!found?"Дефект не обнаружен в указанной зоне":"Дефект ниже порога брака";}
        result.meanMs+=row.ms;result.maxMs=std::max(result.maxMs,row.ms);
        result.margin=std::min(result.margin,row.label=="good"?threshold-row.score:row.score-threshold);
        result.rows.push_back({{"frame",row.frame},{"label",row.label},{"score",row.score},{"ms",row.ms},
            {"verdict",row.complete?(reject?"REJECT":"OK"):"NOT_INSPECTED"},{"control_complete",row.complete},
            {"reason",row.reason},{"problem",problem},{"regions_found",found},{"region_pixels",row.regionPixels},
            {"zones",rectangles(row.zones)},{"image_fingerprint",row.fingerprint}});
    }
    if(!observations.empty())result.meanMs/=observations.size();
    result.feasible=!observations.empty()&&result.errors()==0&&result.meanMs<=maxMeanMs;
    return result;
}
TuningAssessment chooseTuningThreshold(const std::vector<TuningObservation>& observations,double previous,double maxMeanMs) {
    auto best=assessTuning(observations,previous,maxMeanMs);
    std::set<double> thresholds{previous};std::vector<double> scores{0,100};
    for(int threshold=1;threshold<=100;++threshold)thresholds.insert(threshold);
    for(const auto& row:observations)if(std::isfinite(row.score))scores.push_back(std::clamp(row.score,0.,100.));
    std::sort(scores.begin(),scores.end());
    for(size_t i=1;i<scores.size();++i)if(scores[i]>scores[i-1])thresholds.insert((scores[i]+scores[i-1])/2);
    for(double threshold:thresholds) {
        auto candidate=assessTuning(observations,threshold,maxMeanMs);
        if(better(candidate,best,previous))best=std::move(candidate);
    }
    return best;
}
std::vector<TuningObservation> evaluateTuning(const TuningSnapshot& snapshot,const InspectParams& params,
    const std::atomic<bool>& cancel,const std::function<void(int,int)>& progress) {
    Inspector inspector;inspector.setReference(snapshot.reference,snapshot.roi,params);inspector.configureSeamReference(snapshot.seam);
    inspector.setLearned(snapshot.learned);
    if(params.geometricLearningEnabled) {
        const auto prepared=inspector.setGeometricLearned(snapshot.geometric);
        if(!prepared.value("ready",false))throw std::runtime_error("Не удалось подготовить геометрические образцы нормы");
    }
    if(params.featureLearning.enabled)inspector.setFeatureLearned(snapshot.features);
    std::vector<TuningObservation> rows;
    for(const auto& frame:snapshot.frames) {
        if(cancel.load())return {};
        const auto r=inspector.inspect(frame.image,params,&snapshot.seam);
        TuningObservation row;row.frame=frame.name;row.label=frame.label;row.fingerprint=frame.fingerprint;
        row.score=r.score;row.ms=r.ms;row.complete=r.controlComplete;row.reason=r.reason;row.zones=r.zones;
        row.fixedReject=(r.reject&&r.reason!="score_over_threshold")||r.seam.reject||r.native.pose.value("reject",false);
        if(frame.label=="bad") {
            cv::Mat detected=cas::fullMask(r.native);
            if(!detected.empty()) {
                if(detected.size()!=frame.image.size())cv::resize(detected,detected,frame.image.size(),0,0,cv::INTER_NEAREST);
                if(r.adaptive.valid)detected=r.adaptive.toCurrentImage(detected,cv::INTER_NEAREST);
                else if(r.shift!=cv::Point2d{})cv::warpAffine(detected,detected,cv::Matx23d(1,0,r.shift.x,0,1,r.shift.y),frame.image.size(),cv::INTER_NEAREST,cv::BORDER_CONSTANT,0);
            }
            for(const auto& box:frame.regions)row.regionPixels.push_back(detected.empty()?0:cv::countNonZero(detected(box)));
        }
        rows.push_back(std::move(row));if(progress)progress(int(rows.size()),int(snapshot.frames.size()));
    }
    return rows;
}
json TuningJob::json() const {
    std::lock_guard<std::mutex> lock(mutex);
    return {{"id",id},{"camera",snapshot.camera},{"state",state},{"phase",phase},{"error",error},{"tested",tested},
        {"max_trials",maxTrials},{"frame_done",frameDone},{"frame_total",frameTotal},{"max_mean_ms",maxMeanMs},
        {"reference_fingerprint",snapshot.referenceFingerprint},{"baseline_params",tuningParameters(snapshot.params)},
        {"proposed_params",tuningParameters(proposal)},{"baseline",baseline},{"result",result}};
}
TuningController::~TuningController(){if(job_)job_->cancel=true;if(worker_.joinable())worker_.join();}
std::shared_ptr<TuningJob> TuningController::current() const {std::lock_guard<std::mutex> lock(mutex_);return job_;}
std::shared_ptr<TuningJob> TuningController::start(TuningSnapshot snapshot,int trials,double maxMeanMs) {
    std::lock_guard<std::mutex> lock(mutex_);
    if(job_){std::lock_guard<std::mutex> jlock(job_->mutex);if(job_->state=="running")throw std::runtime_error("Подбор уже выполняется. Дождитесь окончания или отмените его.");}
    if(worker_.joinable())worker_.join();
    auto job=std::make_shared<TuningJob>();job->snapshot=std::move(snapshot);job->proposal=job->snapshot.params;
    job->id=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());job->maxTrials=trials;job->maxMeanMs=maxMeanMs;
    job_=job;worker_=std::thread([job]{run(job);});return job;
}
void TuningController::run(const std::shared_ptr<TuningJob>& job) {
    try {
        const auto& base=job->snapshot.params;
        std::deque<InspectParams> queue;std::set<std::string> seen;
        auto add=[&](InspectParams p){p.rejectThreshold=base.rejectThreshold;if(seen.insert(tuningParameters(p).dump()).second)queue.push_back(std::move(p));};
        auto neighbors=[&](const InspectParams& p) {
            for(int value:{0,1,2,3,5,7,10,15}){auto q=p;q.shiftToleranceX=q.shiftToleranceY=value;add(q);}
            if(p.comparison.color||!p.featureLearning.enabled)for(double value:{4.,6.,8.,9.,10.,12.,16.,20.}){auto q=p;q.comparison.color=true;q.comparison.colorThreshold=value;add(q);}
            for(double value:{.35,.5,.65,.75,.85,.9,.95,.98}){auto q=p;q.sensitivity=value;add(q);}
            for(int value:{1,3,5,10,20,40,80}){auto q=p;q.minBlobArea=value;add(q);}
        };
        add(base);neighbors(base);
        // A faint small defect may need several changes at once. Seed combined
        // candidates even when every one-parameter move stays on the same plateau.
        for(double sensitivity:{.65,.8,.9,.95})for(int tolerance:{0,1,2,3}) {
            auto q=base;q.sensitivity=sensitivity;q.shiftToleranceX=q.shiftToleranceY=tolerance;q.minBlobArea=3;add(q);
            if(!base.comparison.color&&!base.featureLearning.enabled){q.comparison.color=true;add(q);}
        }
        TuningAssessment best;bool hasBest=false;
        const auto progress=[&](int done,int total){std::lock_guard<std::mutex> lock(job->mutex);job->frameDone=done;job->frameTotal=total;};
        for(int trial=0;trial<job->maxTrials&&!queue.empty()&&!job->cancel.load();++trial) {
            auto candidate=queue.front();queue.pop_front();
            {std::lock_guard<std::mutex> lock(job->mutex);job->phase="Проверка вариантов";job->frameDone=0;job->tested=trial+1;}
            auto observations=evaluateTuning(job->snapshot,candidate,job->cancel,progress);if(job->cancel.load())break;
            if(trial==0){auto baseline=assessTuning(observations,base.rejectThreshold,job->maxMeanMs);std::lock_guard<std::mutex> lock(job->mutex);job->baseline=baseline.json();}
            auto assessment=chooseTuningThreshold(observations,base.rejectThreshold,job->maxMeanMs);
            if(!hasBest||better(assessment,best,base.rejectThreshold)) {
                best=assessment;candidate.rejectThreshold=best.threshold;
                {std::lock_guard<std::mutex> lock(job->mutex);job->proposal=candidate;job->result=best.json();}
                hasBest=true;neighbors(candidate);
            }
            if(best.feasible)break;
        }
        if(job->cancel.load()){std::lock_guard<std::mutex> lock(job->mutex);job->state="cancelled";job->phase="Подбор отменён";return;}
        InspectParams proposal;
        {std::lock_guard<std::mutex> lock(job->mutex);proposal=job->proposal;job->phase="Итоговая проверка";job->frameDone=0;}
        auto checked=evaluateTuning(job->snapshot,proposal,job->cancel,progress);
        if(job->cancel.load()){std::lock_guard<std::mutex> lock(job->mutex);job->state="cancelled";job->phase="Подбор отменён";return;}
        auto verified=assessTuning(checked,proposal.rejectThreshold,job->maxMeanMs);
        std::lock_guard<std::mutex> lock(job->mutex);job->result=verified.json();job->state=verified.feasible?"ready":"conflict";
        job->phase=verified.feasible?"Настройки найдены":"Подходящих настроек среди проверенных вариантов нет";
    }catch(const std::exception& e){std::lock_guard<std::mutex> lock(job->mutex);job->state="error";job->error=e.what();job->phase="Ошибка подбора";}
}
}
