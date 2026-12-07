#include "app.h"
#include "../inspect/metrics.h"
#include "../inspect/auto_roi.h"
#include "../inspect/learning_region.h"
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <cstdio>
#include <future>
#include <iomanip>
#include <sstream>

namespace cd {

using Clock = std::chrono::steady_clock;

static int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch()).count();
}

static json paramsToJson(const InspectParams& p) {
    auto j = p.nativeSettings().toJson();
    j.erase("seam");
    j.erase("threshold");
    j.erase("inspect_scale");
    j["reject_threshold"] = p.rejectThreshold;
    j["downscale"] = p.downscale;
    j["photometric_enabled"] = p.photometric.enabled;
    j["photometric_max_change"] = p.photometric.maxChange;
    j["photometric_radius"] = p.photometric.radius;
    j.update(p.comparison.toJson());
    j["geometric_learning_enabled"]=p.geometricLearningEnabled;
    j["feature_learning_enabled"] = p.featureLearning.enabled;
    j["feature_learning_distance"] = p.featureLearning.distance;
    j["feature_learning_detail_limit"] = p.featureLearning.detailLimit;
    j["feature_learning_max_tiles"] = p.featureLearning.maxTiles;
    j["label_tracking_enabled"] = p.labelTrackingEnabled;
    j["label_outline"] = json::array();
    for (const auto& q : p.labelOutline) j["label_outline"].push_back({q.x,q.y});
    j["adaptive_roi_enabled"] = p.adaptiveRoi.enabled;
    j["adaptive_roi_max_motion"] = p.adaptiveRoi.maxMotion;
    j["adaptive_roi_min_coverage"] = p.adaptiveRoi.minCoverage;
    j["exclusions"] = json::array();
    for (const auto& polygon : p.exclusions) {
        json points = json::array();
        for (const auto& q : polygon) points.push_back({q.x, q.y});
        j["exclusions"].push_back(points);
    }
    return j;
}

static json roiToJson(const std::vector<cv::Point>& roi) {
    json a = json::array();
    for (auto& p : roi) a.push_back({p.x, p.y});
    return a;
}

// Validates and applies the fields present in `b`.
static bool applyParams(const json& b, InspectParams& p, std::string& err, int cameraId) {
    if (!b.is_object()) { err = "settings must be a JSON object"; return false; }
    auto patch = b;
    for(const auto* key:{"photometric_enabled","photometric_max_change","photometric_radius"})patch.erase(key);
    if(b.contains("photometric_enabled")) {
        if(!b["photometric_enabled"].is_boolean()){err="photometric_enabled must be boolean";return false;}
        p.photometric.enabled=b["photometric_enabled"].get<bool>();
    }
    for(const auto* key:{"photometric_max_change","photometric_radius"})if(b.contains(key)) {
        const bool radius=std::string(key)=="photometric_radius";
        if(!b[key].is_number()){err=std::string("bad value for ")+key;return false;}
        const double value=b[key].get<double>();
        if(!std::isfinite(value)||value<(radius?32.:1.)||value>(radius?192.:40.)){err=std::string("bad value for ")+key;return false;}
        (radius?p.photometric.radius:p.photometric.maxChange)=value;
    }
    for(const auto* key:{"feature_learning_enabled","feature_learning_distance","feature_learning_detail_limit","feature_learning_max_tiles"})patch.erase(key);
    if(b.contains("feature_learning_enabled")) {
        if(!b["feature_learning_enabled"].is_boolean()){err="feature_learning_enabled must be boolean";return false;}
        p.featureLearning.enabled=b["feature_learning_enabled"].get<bool>();
    }
    for(const auto* key:{"feature_learning_distance","feature_learning_detail_limit","feature_learning_max_tiles"})if(b.contains(key)) {
        const std::string name=key;
        if(!b[key].is_number() || (name=="feature_learning_max_tiles"&&!b[key].is_number_integer())) {err="bad value for "+name;return false;}
        const double value=b[key].get<double>();
        const double minimum=name=="feature_learning_distance"?.001:1.;
        const double maximum=name=="feature_learning_distance"?.5:(name=="feature_learning_max_tiles"?32.:64.);
        if(!std::isfinite(value)||value<minimum||value>maximum){err="bad value for "+name;return false;}
        if(name=="feature_learning_distance")p.featureLearning.distance=value;
        else if(name=="feature_learning_detail_limit")p.featureLearning.detailLimit=value;
        else p.featureLearning.maxTiles=int(value);
    }
    patch.erase("exclusions");
    patch.erase("label_outline");
    patch.erase("label_tracking_enabled");
    if (b.contains("label_tracking_enabled")) {
        if (!b["label_tracking_enabled"].is_boolean()) { err = "label_tracking_enabled must be boolean"; return false; }
        p.labelTrackingEnabled = b["label_tracking_enabled"].get<bool>();
    }
    for(const auto* key : {"adaptive_roi_enabled","adaptive_roi_max_motion","adaptive_roi_min_coverage"})patch.erase(key);
    if(b.contains("adaptive_roi_enabled")) {
        if(!b["adaptive_roi_enabled"].is_boolean()){err="adaptive_roi_enabled must be boolean";return false;}
        p.adaptiveRoi.enabled=b["adaptive_roi_enabled"].get<bool>();
    }
    for(const auto* key : {"adaptive_roi_max_motion","adaptive_roi_min_coverage"})if(b.contains(key)) {
        const bool motion=std::string(key)=="adaptive_roi_max_motion";
        if(!b[key].is_number()){err=std::string("bad value for ")+key;return false;}
        const double value=b[key].get<double>();
        if(!std::isfinite(value)||value<(motion?8.:.5)||value>(motion?240.:1.)){err=std::string("bad value for ")+key;return false;}
        (motion?p.adaptiveRoi.maxMotion:p.adaptiveRoi.minCoverage)=value;
    }
    patch.erase("geometric_learning_enabled");
    if(b.contains("geometric_learning_enabled")) {
        if(!b["geometric_learning_enabled"].is_boolean()){err="geometric_learning_enabled must be boolean";return false;}
        p.geometricLearningEnabled=b["geometric_learning_enabled"].get<bool>();
        if(p.geometricLearningEnabled && b.value("feature_learning_enabled",false)){err="Geometric and neural learning are mutually exclusive";return false;}
        if(p.geometricLearningEnabled){if(!p.adaptiveRoi.enabled){err="Enable adaptive ROI for geometric learning";return false;}p.featureLearning.enabled=false;}
    } else if(b.value("feature_learning_enabled",false))p.geometricLearningEnabled=false;
    if(b.contains("adaptive_roi_enabled")&&!p.adaptiveRoi.enabled)p.geometricLearningEnabled=false;
    const auto comparisonFields=p.comparison.toJson();
    for(auto it=comparisonFields.begin();it!=comparisonFields.end();++it)patch.erase(it.key());
    err=p.comparison.apply(b);if(!err.empty())return false;
    if(b.value("comparison_paired_enabled",false)) {
        if(b.value("geometric_learning_enabled",false)||b.value("feature_learning_enabled",false)){err="Choose isolated comparison or additional normal samples";return false;}
        p.geometricLearningEnabled=false;p.featureLearning.enabled=false;
    } else if(b.value("feature_learning_enabled",false)){p.comparison.paired=false;p.comparison.color=false;}
    else if(b.value("geometric_learning_enabled",false))p.comparison.paired=false;
    if(b.value("comparison_color_enabled",false)) {
        if(b.value("feature_learning_enabled",false)){err="Choose color comparison or neural normal samples";return false;}
        p.featureLearning.enabled=false;
    }
    patch.erase("seam"); // Local seam coordinates are original pixels, parsed separately below.
    if (b.contains("reject_threshold")) {
        if (!b["reject_threshold"].is_number()) { err = "bad value for reject_threshold"; return false; }
        patch["threshold"] = b["reject_threshold"].get<double>() / 100.0;
    }
    if (b.contains("downscale")) patch["inspect_scale"] = b["downscale"];
    auto settings = p.nativeSettings();
    err = settings.applyJson(patch);
    if (!err.empty()) return false;
    p.applyNativeSettings(settings.withMetricDefaults(cameraId));
    return true;
}

static bool parseRoi(const json& a, std::vector<cv::Point>& out, std::string& err) {
    out.clear();
    if (!a.is_array()) { err = "roi must be an array"; return false; }
    for (auto& pt : a) {
        if (!pt.is_array() || pt.size() != 2 || !pt[0].is_number() || !pt[1].is_number()) { err = "bad roi point"; return false; }
        out.emplace_back(cvRound(pt[0].get<double>()), cvRound(pt[1].get<double>()));
    }
    if (!out.empty() && out.size() < 3) { err = "roi needs at least 3 points"; out.clear(); return false; }
    return true;
}

static bool parseExclusions(const json& a, const cv::Size& size, std::vector<std::vector<cv::Point>>& out, std::string& err) {
    if (!a.is_array() || a.size() > 32) { err = "exclusions must be an array of up to 32 polygons"; return false; }
    std::vector<std::vector<cv::Point>> parsed;
    for (const auto& polygon : a) {
        if (!polygon.is_array() || polygon.size() < 3 || polygon.size() > 128) { err = "exclusion needs 3..128 points"; return false; }
        std::vector<cv::Point> points;
        for (const auto& q : polygon) {
            if (!q.is_array() || q.size() != 2 || !q[0].is_number() || !q[1].is_number()) { err = "bad exclusion point"; return false; }
            const double x = q[0].get<double>(), y = q[1].get<double>();
            if (!std::isfinite(x) || !std::isfinite(y) || x < 0 || y < 0 || x >= size.width || y >= size.height) { err = "exclusion point outside image"; return false; }
            points.emplace_back(cvRound(x), cvRound(y));
            if (points.back().x >= size.width || points.back().y >= size.height) { err = "exclusion point outside image"; return false; }
        }
        if (std::abs(cv::contourArea(points)) < 1) { err = "exclusion polygon has no area"; return false; }
        parsed.push_back(std::move(points));
    }
    out = std::move(parsed); return true;
}

static bool parseLabel(const json& value, cv::Size size, std::vector<cv::Point>& out, std::string& err) {
    if (!value.is_array()) { err="label_outline must be an array"; return false; }
    if (value.empty()) { out.clear(); return true; }
    std::vector<std::vector<cv::Point>> polygons;
    if (!parseExclusions(json::array({value}),size,polygons,err)) return false;
    out=std::move(polygons.front()); return true;
}

static json seamToJson(const SeamParams& s) {
    json pts = json::array();
    for (auto& q : s.pts) pts.push_back({cvRound(q.x), cvRound(q.y)});
    return {{"enabled", s.enabled}, {"search_method", s.referenceSearch ? "reference" : s.maskSearch ? "mask" : "native"},
            {"reference_tolerance",s.referenceTolerance},{"reference_signature",s.referenceSignature},
            {"mask_low",s.maskLow},{"mask_high",s.maskHigh},{"mask_coverage",s.maskCoverage},{"mask_max_gap",s.maskMaxGap},
            {"mask_defect_run",s.maskDefectRun},{"mask_width_tolerance",s.maskWidthTolerance},
            {"mode", s.mode == SeamParams::Step ? "step" : "ridge"}, {"pts", pts}, {"skip", s.skip},
            {"polarity", s.polarity}, {"fit_deg", s.fitDeg}, {"smooth_win", s.smoothWin}, {"band", s.bandHalf}, {"tol_mid", s.tolMid},
            {"tol_edge", s.tolEdge}, {"edge_frac", s.edgeFrac}, {"min_contrast", s.minContrast}, {"max_gap", s.maxGap}};
}

// Validates and applies the fields present in `b` (partial update). Points are in original image px.
// Legacy configs carry the two line ends as "p0"/"p1"; they are read as a two-point "pts".
static bool applySeam(const json& b, const cv::Size& imgSize, SeamParams& s, std::string& err, bool loading = false) {
    if (!b.is_object()) { err = "seam must be an object"; return false; }
    auto num = [&](const char* k, double lo, double hi, double& dst) {
        if (!b.contains(k)) return true;
        if (!b[k].is_number() || b[k] < lo || b[k] > hi) { err = std::string("bad seam value for ") + k; return false; }
        dst = b[k].get<double>();
        return true;
    };
    auto parsePt = [&](const json& a, cv::Point2d& dst) {
        if (!a.is_array() || a.size() != 2 || !a[0].is_number() || !a[1].is_number()) { err = "bad seam point"; return false; }
        double x = a[0].get<double>(), y = a[1].get<double>();
        if (imgSize.width > 0 && (x < 0 || y < 0 || x >= imgSize.width || y >= imgSize.height)) { err = "seam point outside image"; return false; }
        dst = {x, y};
        return true;
    };
    if (b.contains("enabled")) {
        if (!b["enabled"].is_boolean()) { err = "bad seam value for enabled"; return false; }
        s.enabled = b["enabled"].get<bool>();
    }
    if(b.contains("search_method")) {
        if(!b["search_method"].is_string() || (b["search_method"]!="native"&&b["search_method"]!="mask"&&b["search_method"]!="reference")){err="bad seam search_method";return false;}
        s.maskSearch=b["search_method"]=="mask";
        s.referenceSearch=b["search_method"]=="reference";
    }
    if(!num("reference_tolerance",.1,50,s.referenceTolerance))return false;
    if(b.contains("reference_signature")){
        if(!b["reference_signature"].is_string()||b["reference_signature"].get_ref<const std::string&>().size()>512){err="bad seam reference signature";return false;}
        const auto signature=b["reference_signature"].get<std::string>();
        if(loading)s.referenceSignature=signature;
        else if(signature!=s.referenceSignature){err="seam reference_signature is read-only; confirm the reference seam";return false;}
    }
    if(!num("mask_low",0,255,s.maskLow)||!num("mask_high",0,255,s.maskHigh)||!num("mask_coverage",.3,1,s.maskCoverage)||!num("mask_max_gap",0,1,s.maskMaxGap))return false;
    if(!num("mask_defect_run",3,100,s.maskDefectRun)||!num("mask_width_tolerance",.05,2,s.maskWidthTolerance))return false;
    if(s.maskLow>s.maskHigh){err="seam mask_low must not exceed mask_high";return false;}
    if (b.contains("mode")) {
        if (!b["mode"].is_string() || (b["mode"] != "ridge" && b["mode"] != "step")) { err = "bad seam value for mode"; return false; }
        s.mode = b["mode"] == "step" ? SeamParams::Step : SeamParams::Ridge;
    }
    if (b.contains("pts")) {
        const json& a = b["pts"];
        if (!a.is_array() || a.size() > 2) { err = "position-x-y seam uses two endpoints"; return false; }
        std::vector<cv::Point2d> pts(a.size());
        for (size_t i = 0; i < a.size(); ++i)
            if (!parsePt(a[i], pts[i])) return false;
        if(!loading&&s.pts!=pts)s.referenceSignature.clear();
        s.pts = std::move(pts);
        s.skip.clear();                                // segment numbers refer to the old points
    } else if (b.contains("p0") && b.contains("p1")) {
        cv::Point2d p0, p1;
        if (!parsePt(b["p0"], p0) || !parsePt(b["p1"], p1)) return false;
        const auto pts=(p0 == p1) ? std::vector<cv::Point2d>{} : std::vector<cv::Point2d>{p0, p1};
        if(!loading&&s.pts!=pts)s.referenceSignature.clear();s.pts=pts;
        s.skip.clear();
    }
    if (b.contains("skip")) {
        const json& a = b["skip"];
        if (!a.is_array() || a.size() > 64) { err = "seam skip must be an array of segment numbers"; return false; }
        std::vector<int> skip;
        for (auto& v : a) {
            if (!v.is_number_integer() || v < 0 || v > 62) { err = "bad seam skip segment"; return false; }
            skip.push_back(v.get<int>());
        }
        s.skip = std::move(skip);
    }
    double polarity = s.polarity, fitDeg = s.fitDeg;
    if (!num("polarity", -1, 1, polarity) || !num("fit_deg", 0, 6, fitDeg)) return false;
    s.polarity = int(polarity);
    s.fitDeg = int(fitDeg);
    return num("band", 5, 200, s.bandHalf) && num("tol_mid", 0.1, 50, s.tolMid) && num("tol_edge", 0.1, 50, s.tolEdge) &&
           num("edge_frac", 0, 0.5, s.edgeFrac) && num("smooth_win", 15, 400, s.smoothWin) && num("min_contrast", 1, 100, s.minContrast) && num("max_gap", 0, 1, s.maxGap);
}

App::App(fs::path sourceDir, fs::path configPath, fs::path logDir, fs::path legacyConfigPath)
    : source_(std::move(sourceDir)), cfgPath_(std::move(configPath)), legacyCfgPath_(std::move(legacyConfigPath)),
      learning_(cfgPath_.parent_path() / (cfgPath_.stem().string() + "_learning"), 10),
      log_(std::move(logDir)) {
    for (int i = 0; i < kCameras; ++i) {
        auto c = std::make_unique<Cam>();
        c->product = "camera-" + std::to_string(i);
        c->p.applyNativeSettings(cas::Settings{}.withMetricDefaults(i));
        c->dir = source_ / ("camera_" + std::to_string(i));
        std::error_code ec;
        for (auto& d : fs::directory_iterator(c->dir, ec))
            if (d.is_directory() && fs::exists(d.path() / "frame.jpg")) c->frames.push_back(d.path().filename().string());
        std::sort(c->frames.begin(), c->frames.end());
        if (!c->frames.empty()) {            // default reference = earliest frame (KB D3)
            c->refName = c->frames[0];
            c->ref = cv::imread((c->dir / c->refName / "frame.jpg").string());
        }
        cams_[i] = std::move(c);
    }
    load();
    for (auto& c : cams_) rebuild(*c);
    if (importedLegacy_) save(); // new profile only; the old config and uploaded references stay intact
    worker_ = std::thread(&App::loop, this);
}

App::~App() {
    quit_ = true;
    if (worker_.joinable()) worker_.join();
}

cas::Service& App::featureStore() {
    std::lock_guard<std::mutex> lock(featureStoreMutex_);
    if(!featureLearning_)featureLearning_=std::make_unique<cas::Service>(cfgPath_.parent_path()/(cfgPath_.stem().string()+"_feature_learning"),10);
    return *featureLearning_;
}

GeometricStore& App::geometricStore() {
    std::lock_guard<std::mutex> lock(geometricStoreMutex_);
    if(!geometricLearning_)geometricLearning_=std::make_unique<GeometricStore>(cfgPath_.parent_path()/(cfgPath_.stem().string()+"_geometric_learning"));
    return *geometricLearning_;
}

void App::rebuild(Cam& c) {
    ++c.tuningRevision;
    c.inspected.release();
    c.geometricImage.release();c.geometricValid.release();c.geometricMask.release();c.geometricMapX.release();c.geometricMapY.release();c.geometricAutoBox={};
    for(auto& image:c.comparisonMaps)image.clear();
    c.overlay.clear();c.seamMask.clear();c.last=json::object();++c.ver;
    if (!c.ref.empty()) {
        c.insp.setReference(c.ref, c.roi, c.p);
        c.insp.configureSeamReference(c.seam);
        learning_.setReference(c.product, c.ref);
        c.insp.setLearned(learning_.reference(c.product)->learned());
        if(c.p.geometricLearningEnabled) {
            auto& store=geometricStore();store.setReference(c.product,c.ref);
            c.insp.setGeometricLearned(store.active(c.product));
        }
        if(c.p.featureLearning.enabled) {
            auto& features=featureStore();features.setReference(c.product,c.ref);
            c.insp.setFeatureLearned(features.reference(c.product)->learned());
        }
    }
}

void App::load() {
    fs::path readPath = cfgPath_;
    if (!fs::exists(cfgPath_) && !legacyCfgPath_.empty() && fs::exists(legacyCfgPath_)) {
        readPath = legacyCfgPath_;
        importedLegacy_ = true;
    }
    std::ifstream in(readPath);
    if (!in) return;
    json j = json::parse(in, nullptr, false);
    if (j.is_discarded()) return;
    std::string err;
    if (j.contains("period_ms") && j["period_ms"].is_number()) periodMs_ = std::clamp(j["period_ms"].get<int>(), 100, 60000);
    if (!importedLegacy_ && j.contains("defect") && j["defect"].is_boolean()) defect_ = j["defect"].get<bool>();
    if (!j.contains("cameras") || !j["cameras"].is_array()) return;
    for (int i = 0; i < kCameras && i < (int)j["cameras"].size(); ++i) {
        json cj = j["cameras"][i];
        if (cj.contains("sensitivity") && cj["sensitivity"].is_number())
            cj["sensitivity"] = std::clamp(cj["sensitivity"].get<double>(), 0.0, 1.0);
        Cam& c = *cams_[i];
        // A clean native baseline, not a reinterpretation of the old amplified score / working-px settings.
        if (!importedLegacy_) {
            InspectParams parsed = c.p;
            if (applyParams(cj, parsed, err, i)) c.p = parsed;
        }
        if (cj.contains("roi")) parseRoi(cj["roi"], c.roi, err);
        if (cj.contains("seam")) {
            json seam = cj["seam"];
            if (seam.contains("pts") && seam["pts"].is_array() && seam["pts"].size() > 2)
                seam["pts"] = {seam["pts"].front(), seam["pts"].back()};
            applySeam(seam, cv::Size(), c.seam, err, true);
        }
        if (c.seam.mode == SeamParams::Step) c.seam = SeamParams();
        c.seam.skip.clear();
        c.seam.mode = SeamParams::Ridge;
        c.edge.enabled = false; // there is no edge check in the source production detector
        c.edge.mode = SeamParams::Step;
        std::string ref = cj.value("reference", "");
        if (ref == "upload") {
            if (!fs::exists(refImagePath(i)) && !legacyCfgPath_.empty()) {
                const auto oldImage = legacyCfgPath_.parent_path() /
                    ("ref_" + legacyCfgPath_.stem().string() + "_cam" + std::to_string(i) + ".png");
                if (fs::exists(oldImage)) {
                    fs::create_directories(cfgPath_.parent_path());
                    fs::copy_file(oldImage, refImagePath(i), fs::copy_options::skip_existing);
                }
            }
            cv::Mat m = cv::imread(refImagePath(i).string());
            if (!m.empty()) { c.ref = m; c.refName = "upload"; }
        } else if (!ref.empty() && std::find(c.frames.begin(), c.frames.end(), ref) != c.frames.end()) {
            c.refName = ref;
            c.ref = cv::imread((c.dir / ref / "frame.jpg").string());
        }
        if (cj.contains("label_outline")) parseLabel(cj["label_outline"],c.ref.size(),c.p.labelOutline,err);
        if (cj.contains("exclusions")) parseExclusions(cj["exclusions"], c.ref.size(), c.p.exclusions, err);
    }
}

void App::save() {
    std::lock_guard<std::mutex> lk(saveM_);
    json j;
    j["source_dir"] = source_.string();
    j["inspection_engine"] = kInspectionEngine;
    j["engine_source_commit"] = kEngineSourceCommit;
    j["period_ms"] = periodMs_.load();
    j["defect"] = defect_.load();
    j["cameras"] = json::array();
    for (auto& c : cams_) {
        std::lock_guard<std::mutex> cl(c->m);
        json cj = paramsToJson(c->p);
        cj["reference"] = c->refName;
        cj["roi"] = roiToJson(c->roi);
        cj["seam"] = seamToJson(c->seam);
        cj["edge"] = seamToJson(c->edge);
        j["cameras"].push_back(cj);
    }
    fs::create_directories(cfgPath_.parent_path());
    std::ofstream(cfgPath_) << j.dump(2);
}

json App::state() {
    json j = status();
    j["config_path"] = cfgPath_.string();
    j["source_dir"] = source_.string();
    j["cameras_info"] = json::array();
    for (int i = 0; i < kCameras; ++i) {
        Cam& c = *cams_[i];
        std::lock_guard<std::mutex> lk(c.m);
        json cj = paramsToJson(c.p);
        cj["id"] = i;
        cj["frames"] = c.frames;
        cj["reference"] = c.refName;
        cj["roi"] = roiToJson(c.roi);
        cj["seam"] = seamToJson(c.seam);
        cj["seam_reference"]=c.insp.seamReferenceInfo();
        cj["edge"] = seamToJson(c.edge);
        cj["width"] = c.ref.cols;
        cj["height"] = c.ref.rows;
        j["cameras_info"].push_back(cj);
    }
    return j;
}

json App::status() {
    json j;
    j["inspection_engine"] = kInspectionEngine;
    j["engine_source_commit"] = kEngineSourceCommit;
    j["running"] = running_.load();
    j["period_ms"] = periodMs_.load();
    j["defect"] = defect_.load();
    j["batch"] = batch_.load();
    j["batch_ms"] = batchMs_.load();
    j["batch_max_frame_ms"] = batchMaxFrameMs_.load();
    j["budget_ms"] = 500;
    j["last"] = json::array();
    for (int i = 0; i < kCameras; ++i) {
        std::lock_guard<std::mutex> lk(cams_[i]->m);
        j["last"].push_back(cams_[i]->last.is_null() ? json::object() : cams_[i]->last);
    }
    return j;
}

bool App::setCamera(int cam, const json& b, std::string& err) {
    if (!validCam(cam)) { err = "bad camera"; return false; }
    if (b.contains("edge")) { err = "edge check is not part of position-x-y"; return false; }
    Cam& c = *cams_[cam];
    {
        std::lock_guard<std::mutex> lk(c.m);
        InspectParams p = c.p;
        std::vector<cv::Point> roi = c.roi;
        if (!applyParams(b, p, err, cam)) return false;
        if (b.contains("exclusions") && !parseExclusions(b["exclusions"], c.ref.size(), p.exclusions, err)) return false;
        if (b.contains("label_outline") && !parseLabel(b["label_outline"],c.ref.size(),p.labelOutline,err)) return false;
        if (b.contains("roi") && !parseRoi(b["roi"], roi, err)) return false;
        for (auto& pt : roi)
            if (c.ref.empty() || pt.x < 0 || pt.y < 0 || pt.x >= c.ref.cols || pt.y >= c.ref.rows) {
                err = "roi point outside image";
                return false;
            }
        SeamParams seam = c.seam;
        if (b.contains("seam") && !applySeam(b["seam"], c.ref.size(), seam, err)) return false;
        seam.mode = SeamParams::Ridge;
        c.p = p;
        c.roi = roi;
        c.seam = seam;
        rebuild(c);
    }
    save();
    return true;
}

bool App::setGlobal(const json& b, std::string& err) {
    if (b.contains("period_ms")) {
        if (!b["period_ms"].is_number() || b["period_ms"] < 100 || b["period_ms"] > 60000) {
            err = "period_ms must be 100..60000";
            return false;
        }
        periodMs_ = b["period_ms"].get<int>();
    }
    if (b.contains("defect") && b["defect"].is_boolean()) defect_ = b["defect"].get<bool>();
    save();
    return true;
}

bool App::readFrame(Cam& c, const std::string& frame, cv::Mat& out) {
    // only names from our own listing are accepted, which also blocks path tricks
    if (std::find(c.frames.begin(), c.frames.end(), frame) == c.frames.end()) return false;
    out = cv::imread((c.dir / frame / "frame.jpg").string());
    return !out.empty();
}

bool App::setReferenceFromFrame(int cam, const std::string& frame, std::string& err) {
    if (!validCam(cam)) { err = "bad camera"; return false; }
    Cam& c = *cams_[cam];
    {
        std::lock_guard<std::mutex> lk(c.m);
        cv::Mat m;
        if (!readFrame(c, frame, m)) { err = "unknown frame"; return false; }
        if (!c.ref.empty() && m.size() != c.ref.size()) { c.roi.clear(); c.p.exclusions.clear(); }
        c.p.labelOutline.clear();
        c.seam.referenceSignature.clear();
        c.ref = m;
        c.refName = frame;
        rebuild(c);
    }
    save();
    return true;
}

bool App::setReferenceFromImage(int cam, const cv::Mat& img, std::string& err) {
    if (!validCam(cam)) { err = "bad camera"; return false; }
    if (img.empty()) { err = "cannot decode image"; return false; }
    Cam& c = *cams_[cam];
    {
        std::lock_guard<std::mutex> lk(c.m);
        if (!c.ref.empty() && img.size() != c.ref.size()) { c.roi.clear(); c.p.exclusions.clear(); }
        c.p.labelOutline.clear();
        c.seam.referenceSignature.clear();
        c.ref = img;
        c.refName = "upload";
        fs::create_directories(cfgPath_.parent_path());
        cv::imwrite(refImagePath(cam).string(), img);
        rebuild(c);
    }
    save();
    return true;
}

// Synthetic defect so rejection can be tested on clean frames: dark spot + scratch near the ROI centre.
static void drawDefect(cv::Mat& img, const std::vector<cv::Point>& roi) {
    cv::Point c(img.cols / 2, img.rows / 2);
    if (!roi.empty()) { cv::Rect bb = cv::boundingRect(roi); c = {bb.x + bb.width / 2, bb.y + bb.height / 2}; }
    int r = std::max(8, img.cols / 25);
    cv::ellipse(img, c, cv::Size(r, r * 2 / 3), 20, 0, 360, cv::Scalar(40, 40, 160), cv::FILLED);
    cv::line(img, c + cv::Point(-4 * r, -3 * r), c + cv::Point(-r, -r), cv::Scalar(30, 30, 30), std::max(2, r / 12));
}

// Geometry line detail: the reference line (white), the measured edge (green, red where over tolerance), rows with
// no edge found (magenta) and skipped segments (orange) on the image, and a deviation graph over the bottom strip.
static void drawSeamDetail(cv::Mat& vis, const SeamParams& sp, const SeamResult& sr, int slot, const char* name) {
    const int N = int(sr.rowPos.size());
    if (N < 2) return;
    const cv::Scalar white(255, 255, 255), green(0, 230, 0), red(0, 0, 255), magenta(255, 0, 255), orange(0, 150, 255);
    if(sr.pairedMask&&sr.sides.size()==2&&sr.sides[0].state.size()==size_t(N)){
        for(int i=0;i<N;++i){
            if(i%20==0&&sr.sides[0].state[i]!=1&&sr.sides[0].state[i]!=2)
                cv::line(vis,sr.sides[0].reference[i],sr.sides[1].reference[i],cv::Scalar(200,180,0),1,cv::LINE_AA);
            for(const auto& side:sr.sides){
                if(side.state[i]==3&&i%3==0)cv::circle(vis,side.reference[i],2,magenta,1,cv::LINE_AA);
                if(side.state[i]!=0)continue;
                const bool bad=std::abs(side.deviation[i])>sr.rowTol[i]||sr.rowWidthReject[i];
                if(i>0&&side.state[i-1]==0)cv::line(vis,side.edge[i-1],side.edge[i],bad?red:sr.rowWidthBad[i]?orange:green,1,cv::LINE_AA);
            }
        }
    }
    auto over = [&](int i) { return std::fabs(sr.rowDev[i]) > sr.rowTol[i]; };

    // runs of evaluated rows -> polylines
    auto runs = [&](auto&& draw) {
        std::vector<cv::Point> ref, edge;
        for (int i = 0; i <= N; ++i) {
            if (i < N && sr.rowState[i] == 0) {
                ref.emplace_back(sr.rowRef[i]);
                edge.emplace_back(sr.rowEdge[i]);
            } else if (!ref.empty()) {
                draw(ref, edge);
                ref.clear();
                edge.clear();
            }
        }
    };
    if(!sr.pairedMask)runs([&](const std::vector<cv::Point>& ref, const std::vector<cv::Point>& edge) {
        if (ref.size() > 1) cv::polylines(vis, ref, false, white, 1, cv::LINE_AA);
        if (edge.size() > 1) cv::polylines(vis, edge, false, green, 1, cv::LINE_AA);
    });
    for (int i = 0; i < N; ++i) {
        if (!sr.pairedMask && sr.rowState[i] == 3 && i % 3 == 0) cv::circle(vis, sr.rowPos[i], 1, magenta, -1);
        else if (sr.rowState[i] == 1) cv::circle(vis, sr.rowPos[i], 1, orange, -1);
        else if (!sr.pairedMask && sr.rowState[i] == 0 && over(i)) cv::circle(vis, sr.rowEdge[i], 2, red, -1);
    }

    // deviation graph
    const int H = std::min(150, vis.rows / 3), M = 8;
    cv::Mat panel = vis(cv::Rect(0, vis.rows - H * (slot + 1), vis.cols, H));
    cv::Mat dark(panel.size(), panel.type(), cv::Scalar(20, 20, 20));
    cv::addWeighted(panel, 0.3, dark, 0.7, 0, panel);
    const double tolMax = sr.referenceSearch ? sp.referenceTolerance : std::max(sp.tolMid, sp.tolEdge);
    const double range = std::max((sr.pairedMask?1.35:3.0) * tolMax, 3.0);
    const double mid = sr.pairedMask?48:H/2.0, scale = (sr.pairedMask?25:(H/2.0-16))/range;
    const int left=sr.pairedMask?62:M;
    auto X = [&](int i) { return left + (vis.cols - left - M) * double(i) / (N - 1); };
    auto Y = [&](double d) { return mid - std::clamp(d, -range, range) * scale; };
    cv::line(panel, {M, int(mid)}, {vis.cols - M, int(mid)}, cv::Scalar(120, 120, 120), 1);
    std::vector<cv::Point> up, lo;
    int worst = -1;
    for (int i = 0; i < N; ++i) {
        up.emplace_back(int(X(i)), int(Y(sr.rowTol[i])));
        lo.emplace_back(int(X(i)), int(Y(-sr.rowTol[i])));
        if (sr.rowState[i] == 0 && (worst < 0 || std::fabs(sr.rowDev[i]) > std::fabs(sr.rowDev[worst]))) worst = i;
    }
    cv::polylines(panel, up, false, cv::Scalar(0, 215, 255), 1);
    cv::polylines(panel, lo, false, cv::Scalar(0, 215, 255), 1);
    for (int i = 0; !sr.pairedMask && i < N; ++i) {
        const int x = int(X(i));
        if (sr.rowState[i] == 1) cv::line(panel, {x, 0}, {x, 5}, orange, 1);
        else if (sr.rowState[i] == 3) cv::line(panel, {x, H - 6}, {x, H - 1}, magenta, 1);
        else if (sr.rowState[i] == 0) cv::circle(panel, {x, int(Y(sr.rowDev[i]))}, 1, over(i) ? red : green, -1);
    }
    char txt[160];
    if(sr.pairedMask&&sr.sides.size()==2&&sr.sides[0].state.size()==size_t(N)){
        std::snprintf(txt,sizeof txt,"%s: edge deviation px; green/teal = sides 1/2, yellow = tolerance, scale +-%.1f",name,range);
        cv::putText(panel,txt,{M,12},cv::FONT_HERSHEY_SIMPLEX,.34,white,1,cv::LINE_AA);
        double widthRange=std::max(.75,sp.maskWidthTolerance*1.35);
        for(int i=0;i<N;++i)if(std::isfinite(sr.rowWidth[i])&&sr.rowReferenceWidth[i]>0)widthRange=std::max(widthRange,std::abs(sr.rowWidth[i]/sr.rowReferenceWidth[i]-1.)*1.15);
        auto W=[&](double d){return 105.-std::clamp(d,-widthRange,widthRange)*12./widthRange;};
        cv::line(panel,{left,105},{vis.cols-M,105},cv::Scalar(100,100,100),1);
        for(int sign:{-1,1})cv::line(panel,{left,int(W(sign*sp.maskWidthTolerance))},{vis.cols-M,int(W(sign*sp.maskWidthTolerance))},cv::Scalar(0,215,255),1);
        std::snprintf(txt,sizeof txt,"width change %%: limit +-%.0f%%; orange = short change, red = run >= %.0f px",sp.maskWidthTolerance*100,sp.maskDefectRun);
        cv::putText(panel,txt,{M,87},cv::FONT_HERSHEY_SIMPLEX,.32,white,1,cv::LINE_AA);
        cv::putText(panel,"0%",{M,109},cv::FONT_HERSHEY_SIMPLEX,.3,white,1,cv::LINE_AA);
        for(int k=0;k<2;++k){const auto& side=sr.sides[k];const cv::Scalar color=k?cv::Scalar(200,210,40):green;const int lane=H-19+k*11;
            cv::line(panel,{left,lane},{vis.cols-M,lane},cv::Scalar(80,80,80),1);
            cv::putText(panel,k?"edge 2":"edge 1",{M,lane+3},cv::FONT_HERSHEY_SIMPLEX,.3,color,1,cv::LINE_AA);
            for(int i=0;i<N;++i){const int x=int(X(i));
                if(side.state[i]==0)cv::circle(panel,{x,int(Y(side.deviation[i]))},1,std::abs(side.deviation[i])>sr.rowTol[i]?red:color,-1);
                if(side.state[i]==3)cv::line(panel,{x,lane-3},{x,lane+3},magenta,1);
                else if(side.state[i]==4)cv::line(panel,{x,lane-2},{x,lane+2},cv::Scalar(145,145,145),1);
                else if(side.state[i]==1)cv::line(panel,{x,lane-3},{x,lane+3},orange,1);
            }
        }
        for(int i=0;i<N;++i)if(std::isfinite(sr.rowWidth[i])&&sr.rowReferenceWidth[i]>0){const double d=sr.rowWidth[i]/sr.rowReferenceWidth[i]-1.;
            cv::circle(panel,{int(X(i)),int(W(d))},1,sr.rowWidthReject[i]?red:sr.rowWidthBad[i]?orange:green,-1);
        }
        std::snprintf(txt,sizeof txt,"max %.2f px; tolerance %.1f..%.1f px",sr.maxDev,sp.tolMid,sp.tolEdge);
        cv::putText(panel,txt,{left,23},cv::FONT_HERSHEY_SIMPLEX,.34,white,1,cv::LINE_AA);
        return;
    }
    std::snprintf(txt, sizeof txt, "%s: deviation, px (yellow = tolerance, scale +-%.1f)   magenta = not found, orange = skipped", name, range);
    cv::putText(panel, txt, {M, 12}, cv::FONT_HERSHEY_SIMPLEX, 0.4, cv::Scalar(220, 220, 220), 1, cv::LINE_AA);
    if (worst >= 0) {
        std::snprintf(txt, sizeof txt, "max %.2f px", std::fabs(sr.rowDev[worst]));
        cv::line(panel, {int(X(worst)), 14}, {int(X(worst)), H - 8}, cv::Scalar(255, 255, 255), 1);
        cv::putText(panel, txt, {std::min(int(X(worst)) + 4, vis.cols - 90), 26}, cv::FONT_HERSHEY_SIMPLEX, 0.45, cv::Scalar(255, 255, 255), 1, cv::LINE_AA);
    }
}

static std::vector<uchar> renderOverlay(const cv::Mat& img, const InspectResult& r, const std::vector<cv::Point>& roi,
                                        const SeamParams& sp, const SeamResult& sr, const SeamParams& ep,
                                        const SeamResult& er) {
    cv::Mat vis = img.clone();
    if(!r.adaptive.checkedCurrent.empty()) {
        cv::Mat original=cv::Mat::zeros(img.size(),CV_8U);
        if(roi.size()>=3)cv::fillPoly(original,std::vector<std::vector<cv::Point>>{roi},255);else original.setTo(255);
        cv::Mat unknown;cv::bitwise_and(original,~r.adaptive.checkedCurrent,unknown);
        cv::Mat grey(vis.size(),vis.type(),cv::Scalar(90,90,90)),dim;
        cv::addWeighted(vis,.4,grey,.6,0,dim);dim.copyTo(vis,unknown);
        std::vector<std::vector<cv::Point>> contours;
        cv::findContours(r.adaptive.checkedCurrent.clone(),contours,cv::RETR_LIST,cv::CHAIN_APPROX_SIMPLE);
        cv::polylines(vis,contours,true,cv::Scalar(40,230,40),2);
        for(size_t i=0;i<r.adaptive.currentPoints.size();i+=std::max(size_t(1),r.adaptive.currentPoints.size()/48)) {
            cv::line(vis,r.adaptive.referencePoints[i],r.adaptive.currentPoints[i],cv::Scalar(180,180,70),1);
            cv::circle(vis,r.adaptive.currentPoints[i],3,cv::Scalar(40,230,40),-1);
        }
    }
    if (!r.heatmap.empty()) {
        cv::Mat hm, heat;
        cv::resize(r.heatmap, hm, img.size());
        // Native buildHeatmap already normalises energy and adds the same halo as position-x-y.
        cv::applyColorMap(hm, heat, cv::COLORMAP_JET);
        cv::Mat mask = hm > 0;
        cv::Mat blended;
        cv::addWeighted(vis, 0.45, heat, 0.55, 0, blended);
        blended.copyTo(vis, mask);
    }
    if (roi.size() >= 3) cv::polylines(vis, roi, true, cv::Scalar(0, 255, 255), 2);
    for (const auto& polygon : r.exclusions) cv::polylines(vis, polygon, true, cv::Scalar(255, 80, 255), 2);
    for (auto& z : r.zones) cv::rectangle(vis, z, cv::Scalar(0, 0, 255), 2);
    int slot = 0;
    auto zone = [&](const SeamParams& zp, const SeamResult& zr, const char* name, const cv::Scalar& col) {
        if (!zp.enabled || zr.path.size() < 2) return;
        if(zr.referenceSearch){
            std::vector<cv::Point> lower,upper;
            const auto normal=zr.pathNormal.front();
            for(const auto& p:zr.rowRef){lower.emplace_back(p-normal*float(zp.referenceTolerance));upper.emplace_back(p+normal*float(zp.referenceTolerance));}
            if(lower.size()>1){cv::polylines(vis,lower,false,col,1,cv::LINE_AA);cv::polylines(vis,upper,false,col,1,cv::LINE_AA);}
            drawSeamDetail(vis,zp,zr,slot++,name);return;
        }
        if(zr.pairedMask){drawSeamDetail(vis,zp,zr,slot++,name);return;}
        // search band and axis, then the measured line and the deviation graph
        std::vector<cv::Point> axis, sideA, sideB;
        for (size_t i = 0; i < zr.path.size(); ++i) {
            cv::Point2f n = zr.pathNormal[i] * float(zp.bandHalf);
            axis.emplace_back(zr.path[i]);
            sideA.emplace_back(zr.path[i] + n);
            sideB.emplace_back(zr.path[i] - n);
        }
        cv::polylines(vis, axis, false, col, 1);
        cv::polylines(vis, sideA, false, col, 1);
        cv::polylines(vis, sideB, false, col, 1);
        cv::line(vis, sideA.front(), sideB.front(), col, 1);
        cv::line(vis, sideA.back(), sideB.back(), col, 1);
        std::vector<cv::Point> centres;
        for (const auto& p : zr.centerPts) centres.emplace_back(cvRound(p.x), cvRound(p.y));
        if (centres.size() > 1) cv::polylines(vis, centres, false, cv::Scalar(0, 230, 0), 1);
        for (const auto& p : zr.badPts) cv::circle(vis, p, 2, cv::Scalar(0, 0, 255), -1);
        drawSeamDetail(vis, zp, zr, slot++, name);
    };
    zone(sp, sr, "seam", cv::Scalar(255, 255, 0));
    zone(ep, er, "edge", cv::Scalar(255, 128, 200));
    std::vector<uchar> buf;
    cv::imencode(".jpg", vis, buf, {cv::IMWRITE_JPEG_QUALITY, 80});
    return buf;
}

// One debug set per manual inspection with the geometry line on: <date_time>_camN_<frame>.{txt,png,jpg} in logs/seam
// (parameters, result, per-row deviation table, the exact input image and the overlay). Only the newest kKeep sets stay.
static void writeSeamDebug(const fs::path& dir, int id, const std::string& frame, const char* zone, const std::string& source,
                           const cv::Mat& img, const SeamParams& sp, const SeamResult& sr,
                           const std::vector<uchar>& overlay, const json& verdict) {
    constexpr size_t kKeep = 60;
    std::error_code ec;
    fs::create_directories(dir, ec);
    const int64_t ms = nowMs();
    std::time_t tt = std::time_t(ms / 1000);
    std::tm tm{};
    localtime_s(&tm, &tt);
    std::ostringstream stem;
    stem << std::put_time(&tm, "%Y-%m-%d_%H-%M-%S") << "_" << std::setw(3) << std::setfill('0') << ms % 1000 << "_cam" << id << "_" << frame << "_" << zone;
    const fs::path base = dir / stem.str();

    std::ofstream t(base.string() + ".txt");
    t << "zone " << zone << ", camera " << id << ", frame " << frame << ", source " << source << "\n";
    t << "verdict: " << verdict.value("verdict", "") << ", reason: " << verdict.value("reason", "") << "\n";
    t << "params: " << seamToJson(sp).dump() << "\n";
    t << "result: found=" << sr.found << " reject=" << sr.reject << " gap_reject=" << sr.gapReject << " coverage=" << sr.coverage
      << " longest_gap=" << sr.longestGap << " ratio=" << sr.ratio << " max_dev=" << sr.maxDev << " worst_t=" << sr.worstT
      << " ms=" << sr.ms << " bad_points=" << sr.badPts.size() << "\n";
    if (sr.rowPos.empty()) t << "line was not built (disabled, fewer than 2 points, shorter than 50 px or outside the image)\n";
    t << "state: 0 evaluated, 1 skipped segment, 2 line end ignored, 3 no edge found, 4 reference unsupported\n";
    t << "row x y state dev_px\n";
    for (size_t i = 0; i < sr.rowPos.size(); ++i) {
        t << i << " " << std::fixed << std::setprecision(1) << sr.rowPos[i].x << " " << sr.rowPos[i].y << " " << int(sr.rowState[i]) << " ";
        if (std::isnan(sr.rowDev[i])) t << "-"; else t << std::setprecision(2) << sr.rowDev[i];
        t << "\n";
    }
    for(size_t k=0;k<sr.sides.size();++k){const auto& side=sr.sides[k];
        t<<"side "<<k+1<<" coverage="<<side.coverage<<" longest_missing_px="<<side.longestMissingPx<<"\n";
        for(size_t i=0;i<side.state.size();++i){t<<i<<" "<<int(side.state[i])<<" ";if(std::isfinite(side.deviation[i]))t<<side.deviation[i];else t<<"-";t<<"\n";}
    }
    t.close();
    cv::imwrite(base.string() + ".png", img);
    std::ofstream(base.string() + ".jpg", std::ios::binary).write(reinterpret_cast<const char*>(overlay.data()), overlay.size());

    std::vector<fs::path> sets;
    for (auto& e : fs::directory_iterator(dir, ec))
        if (e.path().extension() == ".txt") sets.push_back(e.path());
    std::sort(sets.begin(), sets.end());
    for (size_t i = 0; i + kKeep < sets.size(); ++i)
        for (const char* ext : {".txt", ".png", ".jpg"}) fs::remove(fs::path(sets[i]).replace_extension(ext), ec);
}

json App::inspectLocked(Cam& c, int id, const cv::Mat& imgIn, const std::string& name,
                        const std::string& source, bool defect, bool keepOverlay) {
    cv::Mat img = imgIn;
    if (defect) { img = imgIn.clone(); drawDefect(img, c.roi); }
    InspectResult r = c.insp.inspect(img, c.p, &c.seam);
    const SeamResult& sr = r.seam;
    const SeamResult er; // retained only for the overlay signature; never measured or used for verdicts
    const bool reject = r.reject;
    const std::string& reason = r.reason;

    json j;
    j["cam"] = id;
    j["frame"] = name;
    j["source"] = source;
    j["defect_injected"] = defect;
    j["metrics"] = inspectionMetrics(r,img.size());
    const auto learningBox = img.empty() ? cv::Rect{} : learnedRegionBounds(r.heatmap, img.size());
    j["learning_bbox"] = learningBox.empty() ? json(nullptr) : json{{"x",learningBox.x}, {"y",learningBox.y},
        {"width",learningBox.width}, {"height",learningBox.height}};
    j["inspection_engine"] = kInspectionEngine;
    j["engine_source_commit"] = kEngineSourceCommit;
    j["native_settings"] = r.settings.toJson();
    j["control_complete"] = r.controlComplete;
    j["adaptive_roi"] = {{"enabled",c.p.adaptiveRoi.enabled},{"valid",r.adaptive.valid},
        {"engine","bounded-quadratic-lk-v1"},{"coverage",r.adaptive.coverage},
        {"min_coverage",c.p.adaptiveRoi.minCoverage},{"max_motion_px",c.p.adaptiveRoi.maxMotion},
        {"features",r.adaptive.features},{"tracked",r.adaptive.tracked},{"inliers",r.adaptive.inliers},
        {"residual_px",r.adaptive.residual},{"ms",r.adaptive.ms},{"model",r.adaptive.model},
        {"learning_enabled",!c.p.adaptiveRoi.enabled||c.p.geometricLearningEnabled},
        {"tracking_ms",r.adaptive.trackingMs},{"mapping_ms",r.adaptive.mappingMs},{"flow_ms",r.adaptive.flowMs}};
    j["anomaly_score"] = r.native.anomalyScore;
    j["geometric_learning_enabled"]=c.p.geometricLearningEnabled;
    j["geometric_learning_available"]=c.p.geometricLearningEnabled&&r.adaptive.valid&&r.controlComplete;
    j["learning_engine"] = c.p.geometricLearningEnabled ? "geometric-reference-v1" : c.p.featureLearning.enabled ? "mobilenetv2-local-v1" : (c.p.learning.robust ? "robust-v2" : "native-52aa31ea");
    j["feature_learning_enabled"] = c.p.featureLearning.enabled;
    j["learning_diagnostics"] = r.learningDiagnostics;
    j["learning_ms"] = r.learningMs;
    j["photometric"] = r.native.photometric;
    j["comparison"]=r.native.comparison;j["pose_check"]=r.native.pose;
    j["learning_robust_enabled"] = c.p.learning.robust;
    j["raw_anomaly_score"] = r.native.rawAnomalyScore;
    j["learned_normal_matches_count"] = r.native.matchedCaseIds.size();
    j["learned_normal_adjustment"] = std::max(0.0, r.native.rawAnomalyScore - r.native.anomalyScore);
    j["matched_accepted_case_ids"] = r.native.matchedCaseIds;
    j["area_percent"] = r.native.areaPercent;
    j["main_roi_score"] = r.native.mainRoiScore;
    j["upper_corner_sensitivity"] = r.native.upperCornerSensitivity;
    j["upper_corner_extra_score"] = r.native.upperCornerExtraScore;
    j["upper_corner_pixel_threshold"] = r.native.upperCornerPixelThreshold;
    j["upper_corner_area"] = r.native.upperCornerArea;
    j["upper_corner_boost"] = {{"sensitivity_multiplier", cas::kUpperCornerSensitivityMultiplier},
        {"score_normalizer", "global"}, {"sensitivity", r.native.upperCornerSensitivity},
        {"extra_score", r.native.upperCornerExtraScore}, {"width_fraction", cas::kUpperCornerWidthFraction},
        {"height_fraction", cas::kUpperCornerHeightFraction}, {"area_px", r.native.upperCornerArea},
        {"pixel_threshold", r.native.upperCornerPixelThreshold}};
    const auto units = r.settings.mmPerPixel(img.size());
    j["shift_mm"] = {r.shift.x * units.x, r.shift.y * units.y};
    j["shift_raw_mm"] = {r.native.rawShift.x * units.x, r.native.rawShift.y * units.y};
    j["shift_limit_mm"] = {r.shiftLimit.x * units.x, r.shiftLimit.y * units.y};
    j["mm_per_pixel"] = {units.x, units.y};
    j["metric_scale_source"] = r.settings.calibration.ready() ? "calibrated" : "estimated";
    j["horizontal_shift_tolerance_mm"] = r.settings.horizontalShiftMm ? json(*r.settings.horizontalShiftMm) : json(nullptr);
    j["vertical_shift_tolerance_mm"] = r.settings.verticalShiftMm ? json(*r.settings.verticalShiftMm) : json(nullptr);
    j["analysis_pixel_mm"] = {units.x / r.settings.inspectScale, units.y / r.settings.inspectScale};
    j["score"] = std::round(r.score * 1000) / 1000;
    j["reject"] = reject;
    j["verdict"] = !r.controlComplete ? "NOT_INSPECTED" : reject ? "REJECT" : (r.reason == "no_reference" || r.reason == "size_mismatch" ? "NO_REFERENCE" : "OK");
    j["reason"] = reason;
    auto zoneJson = [](const SeamResult& z) {
        return json{{"found", z.found}, {"reject", z.reject}, {"ratio", std::round(z.ratio * 100) / 100},
                    {"max_dev", std::round(z.maxDev * 100) / 100}, {"worst_t", std::round(z.worstT * 1000) / 1000},
                    {"coverage", std::round(z.coverage * 100) / 100},
                    {"ms", std::round(z.ms * 100) / 100}};
    };
    if (r.native.seamEnabled) {
        j["seam"] = zoneJson(sr);
        j["seam"]["search_method"]=sr.referenceSearch?"reference":sr.maskSearch?"mask":"native";
        if(sr.referenceSearch)j["seam"]["reference_tolerance"]=c.seam.referenceTolerance;
        j["seam"]["control_complete"]=sr.controlComplete;
        j["seam"]["mask_reason"]=sr.maskReason;
        j["seam"]["gap"]=sr.longestGap;
        j["seam"]["mask_sides"]=sr.maskSides;
        j["seam"]["paired_mask"]=sr.pairedMask;
        j["seam"]["used_params"]=seamToJson(c.seam);
        if(sr.pairedMask){
            j["seam"]["reference_coverage"]=sr.pairReferenceCoverage;
            j["seam"]["defect_run_px"]=c.seam.maskDefectRun;
            j["seam"]["width_tolerance"]=c.seam.maskWidthTolerance;
            j["seam"]["longest_width_run_px"]=sr.longestWidthRun;
            auto& sides=j["seam"]["sides"]=json::array();
            for(const auto& side:sr.sides){
                json samples=json::array();
                for(size_t i=0;i<side.state.size();++i)samples.push_back({{"t",i/double(std::max(size_t(1),side.state.size()))},{"state",int(side.state[i])},
                    {"deviation",side.state[i]==0?json(side.deviation[i]):json(nullptr)}});
                sides.push_back({{"polarity",side.sign},{"coverage",side.coverage},{"longest_missing_px",side.longestMissingPx},{"samples",std::move(samples)}});
            }
        }
        j["seam"]["mask_preview"]=!sr.maskPreview.empty();
        auto& trace = j["seam"]["samples"] = json::array();
        const double length = c.seam.pts.size() >= 2 ? cv::norm(c.seam.pts.back() - c.seam.pts.front()) : 0;
        for (size_t i = 0; i < sr.rowState.size(); ++i) {
            trace.push_back({{"t", length > 0 ? i / length : 0}, {"state", int(sr.rowState[i])},
                             {"deviation", sr.rowState[i] == 0 ? json(sr.rowDev[i]) : json(nullptr)},
                             {"tolerance", sr.rowTol[i]}});
            if(sr.pairedMask){auto& sample=trace.back();sample["width"]=std::isfinite(sr.rowWidth[i])?json(sr.rowWidth[i]):json(nullptr);
                sample["reference_width"]=std::isfinite(sr.rowReferenceWidth[i])?json(sr.rowReferenceWidth[i]):json(nullptr);sample["width_bad"]=bool(sr.rowWidthBad[i]);sample["width_reject"]=bool(sr.rowWidthReject[i]);}
        }
    }
    j["exclusions"] = paramsToJson(c.p)["exclusions"];
    j["threshold"] = c.p.rejectThreshold;
    j["sensitivity"] = c.p.sensitivity;
    j["shift"] = {std::round(r.shift.x * 100) / 100, std::round(r.shift.y * 100) / 100};
    j["shift_raw"] = {r.native.rawShift.x, r.native.rawShift.y};
    j["shift_response"] = r.native.shiftResponse;
    j["shift_refined"] = r.native.shiftRefined;
    j["label_tracking"] = {{"enabled",r.native.labelEnabled},{"coverage",r.native.labelCoverage},{"boundary_support",r.native.labelBoundarySupport}};
    j["applied_shift"] = {r.native.shift.x, r.native.shift.y};
    j["shift_units"] = "original_px";
    j["shift_tolerance_x"] = c.p.shiftToleranceX;
    j["shift_tolerance_y"] = c.p.shiftToleranceY;
    j["shift_limit"] = {r.shiftLimit.x, r.shiftLimit.y};
    j["envelope_kernel"] = {r.envelopeKernel.width, r.envelopeKernel.height};
    j["downscale"] = c.p.downscale;
    j["zones"] = json::array();
    for (auto& z : r.zones) j["zones"].push_back({z.x, z.y, z.width, z.height});
    j["ms"] = std::round(r.ms * 100) / 100;
    j["align_ms"] = r.native.alignMs;
    j["diff_ms"] = r.native.diffMs;
    j["heatmap_ms"] = r.heatmapMs;
    j["ts"] = nowMs();

    if (keepOverlay) {
        c.inspected = img.clone();
        c.geometricImage.release();c.geometricValid.release();c.geometricMask.release();c.geometricMapX.release();c.geometricMapY.release();c.geometricAutoBox={};
        if(c.p.geometricLearningEnabled&&r.adaptive.valid&&r.controlComplete&&!defect) {
            c.geometricImage=r.adaptive.aligned.clone();c.geometricValid=r.adaptive.validReference.clone();
            c.geometricMask=r.geometricAcceptanceMask.clone();c.geometricMapX=r.adaptive.mapX.clone();c.geometricMapY=r.adaptive.mapY.clone();
            cv::Mat canonical=cas::fullMask(r.native),native;
            cv::resize(canonical,native,img.size(),0,0,cv::INTER_NEAREST);
            auto box=cv::boundingRect(native);
            if(!box.empty())c.geometricAutoBox=(box+cv::Size(20,20)-cv::Point(10,10))&cv::Rect({},img.size());
        }
        c.seamMask.clear();
        if(!sr.maskPreview.empty())cv::imencode(".png",sr.maskPreview,c.seamMask);
        c.overlay = renderOverlay(img, r, c.roi, c.seam, sr, c.edge, er);
        j["ver"] = ++c.ver;
        for(auto& image:c.comparisonMaps)image.clear();
        if(c.p.comparison.diagnostics) {
            const std::array<cv::Mat,3> maps{r.native.comparisonStrict,r.native.comparisonRelaxed,r.native.comparisonRemoved};
            j["comparison"]["maps"]=json::array();
            for(int i=0;i<3;++i)if(!maps[i].empty()) {
                cv::Mat canvas=cv::Mat::zeros(r.native.workSize,CV_8U),source;
                maps[i].copyTo(canvas(r.native.region));cv::resize(canvas,source,img.size(),0,0,cv::INTER_NEAREST);
                if(r.adaptive.valid)source=r.adaptive.toCurrentImage(source,cv::INTER_NEAREST);
                if(source.cols>512)cv::resize(source,source,{512,std::max(1,cvRound(source.rows*512./source.cols))},0,0,cv::INTER_AREA);
                cv::imencode(".png",source,c.comparisonMaps[i]);
                j["comparison"]["maps"].push_back({{"kind",i},{"url","/api/comparison_map?cam="+std::to_string(id)+"&version="+std::to_string(c.ver)+"&kind="+std::to_string(i)}});
            }
        }
        // Legacy polyline/edge debug files do not describe the native seam calculation; keep JSON diagnostics.
    }
    c.last = j;

    // reject artifacts: always for manual runs, throttled for the emulated stream
    json rec = j;
    if (reject && keepOverlay) {
        int64_t t = nowMs();
        if (source != "emulation" || t - c.lastRejectSaveMs > 5000) {
            c.lastRejectSaveMs = t;
            fs::path p = log_.rejectsDir() / ("cam" + std::to_string(id) + "_" + std::to_string(t) + "_" + name + ".jpg");
            std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char*>(c.overlay.data()), c.overlay.size());
            rec["overlay"] = p.filename().string();
        }
    }
    log_.append(rec);
    return j;
}

json App::inspectFrame(int cam, const std::string& frame, bool defect, std::string& err, bool keepOverlay) {
    if (!validCam(cam)) { err = "bad camera"; return {}; }
    Cam& c = *cams_[cam];
    std::lock_guard<std::mutex> lk(c.m);
    cv::Mat img;
    if (!readFrame(c, frame, img)) { err = "unknown frame"; return {}; }
    return inspectLocked(c, cam, img, frame, "manual", defect, keepOverlay);
}

json App::inspectUpload(int cam, const cv::Mat& img, const std::string& name, bool defect, std::string& err) {
    if (!validCam(cam)) { err = "bad camera"; return {}; }
    if (img.empty()) { err = "cannot decode image"; return {}; }
    Cam& c = *cams_[cam];
    std::lock_guard<std::mutex> lk(c.m);
    if (!c.ref.empty() && img.size() != c.ref.size()) { err = "image size differs from the reference"; return {}; }
    return inspectLocked(c, cam, img, name, "upload", defect);
}

json App::inspectAll(int cam, bool defect, std::string& err) {
    if (!validCam(cam)) { err = "bad camera"; return {}; }
    Cam& c = *cams_[cam];
    std::lock_guard<std::mutex> lk(c.m);
    json out = json::array();
    for (auto& f : c.frames) {
        cv::Mat img;
        if (f == c.refName || !readFrame(c, f, img)) continue;
        json j = inspectLocked(c, cam, img, f, "manual_all", defect, false);
        out.push_back({{"frame", f}, {"score", j["score"]}, {"verdict", j["verdict"]}, {"reason", j["reason"]}, {"ms", j["ms"]}});
    }
    return out;
}

bool App::autoRoi(int cam, const std::string& frame, std::vector<cv::Point>& out, std::string& err) {
    if (!validCam(cam)) { err = "bad camera"; return false; }
    Cam& c = *cams_[cam];
    std::lock_guard<std::mutex> lk(c.m);
    cv::Mat img = c.ref;
    if (!frame.empty() && !readFrame(c, frame, img)) { err = "unknown frame"; return false; }
    if (img.empty()) { err = "no image"; return false; }
    out = cd::autoRoi(img);
    if (out.empty()) { err = "auto ROI found nothing"; return false; }
    return true;
}

bool App::frameJpeg(int cam, const std::string& frame, std::vector<uchar>& out) {
    if (!validCam(cam)) return false;
    Cam& c = *cams_[cam];
    std::lock_guard<std::mutex> lk(c.m);
    if (frame.empty()) return !c.ref.empty() && cv::imencode(".jpg", c.ref, out, {cv::IMWRITE_JPEG_QUALITY, 90});
    if (std::find(c.frames.begin(), c.frames.end(), frame) == c.frames.end()) return false;
    std::ifstream in(c.dir / frame / "frame.jpg", std::ios::binary);
    out.assign(std::istreambuf_iterator<char>(in), {});
    return !out.empty();
}

bool App::overlayJpeg(int cam, std::vector<uchar>& out) {
    if (!validCam(cam)) return false;
    std::lock_guard<std::mutex> lk(cams_[cam]->m);
    out = cams_[cam]->overlay;
    return !out.empty();
}

bool App::confirmSeamReference(int cam,json& result,std::string& error) {
    if(!validCam(cam)){error="bad camera";return false;}
    {
        auto& c=*cams_[cam];std::lock_guard<std::mutex> lock(c.m);
        auto settings=c.seam;settings.enabled=true;
        if(!c.insp.confirmSeamReference(settings,error))return false;
        c.seam=std::move(settings);c.inspected.release();c.overlay.clear();c.seamMask.clear();c.last=json::object();++c.ver;
        ++c.tuningRevision;
        result={{"seam",seamToJson(c.seam)},{"reference",c.insp.seamReferenceInfo()}};
    }
    save();return true;
}

bool App::seamMaskPng(int cam,uint64_t version,std::vector<uchar>& out) {
    if(!validCam(cam))return false;
    auto& c=*cams_[cam];std::lock_guard<std::mutex> lock(c.m);
    if(version!=c.ver||c.seamMask.empty())return false;
    out=c.seamMask;return true;
}

// ---- emulated stream: every period one frame of every camera, processed in parallel ----

void App::tick() {
    auto t0 = Clock::now();
    const bool defect = defect_;
    std::vector<std::future<double>> fut;
    for (int i = 0; i < kCameras; ++i)
        fut.push_back(std::async(std::launch::async, [this, i, defect]() -> double {
            Cam& c = *cams_[i];
            std::lock_guard<std::mutex> lk(c.m);
            if (c.frames.empty() || c.ref.empty()) return 0;
            std::string name;
            for (size_t tries = 0; tries < c.frames.size(); ++tries) {
                name = c.frames[c.cursor++ % c.frames.size()];
                if (name != c.refName) break;
            }
            cv::Mat img;
            if (!readFrame(c, name, img)) return 0;
            return inspectLocked(c, i, img, name, "emulation", defect)["ms"].get<double>();
        }));
    double maxMs = 0;
    for (auto& f : fut) maxMs = std::max(maxMs, f.get());
    batchMs_ = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
    batchMaxFrameMs_ = maxMs;
    ++batch_;
}

void App::loop() {
    while (!quit_) {
        if (!running_) { std::this_thread::sleep_for(std::chrono::milliseconds(50)); continue; }
        auto t0 = Clock::now();
        tick();
        while (!quit_ && running_ &&
               std::chrono::duration<double, std::milli>(Clock::now() - t0).count() < periodMs_)
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

}

namespace cd {

// Extra test images (e.g. real labelled shots) live next to the camera folders.
std::vector<std::string> App::testFiles() const {
    std::vector<std::string> v;
    std::error_code ec;
    for (auto& d : fs::directory_iterator(source_.parent_path() / "test-pr-ph", ec)) {
        std::string ext = d.path().extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char ch) { return (char)std::tolower(ch); });
        if (d.is_regular_file() && (ext == ".jpg" || ext == ".jpeg" || ext == ".png" || ext == ".bmp"))
            v.push_back(d.path().filename().string());
    }
    std::sort(v.begin(), v.end());
    return v;
}

bool App::readTestFile(const std::string& name, cv::Mat& out) const {
    auto list = testFiles();
    if (std::find(list.begin(), list.end(), name) == list.end()) return false;   // listing only: no path tricks
    out = cv::imread((source_.parent_path() / "test-pr-ph" / name).string());
    return !out.empty();
}

}
