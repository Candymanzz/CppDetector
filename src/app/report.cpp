#include "report.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>

namespace cd {
namespace {
void roundNumbers(json& value) {
    if(value.is_number_float()) {
        const double v=value.get<double>();
        if(std::isfinite(v))value=std::round(v*10000.)/10000.;else value=nullptr;
    } else if(value.is_structured())for(auto& item:value)roundNumbers(item);
}
json distribution(std::vector<double> values) {
    if(values.empty())return nullptr;
    std::sort(values.begin(),values.end());double sum=0;for(double v:values)sum+=v;
    auto percentile=[&](double q){return values[std::max(size_t(1),size_t(std::ceil(q*values.size())))-1];};
    return {{"min",values.front()},{"mean",sum/values.size()},{"p50",percentile(.5)},
        {"p95",percentile(.95)},{"max",values.back()}};
}
void compactSeam(json& row) {
    if(!row.contains("seam"))return;
    auto& seam=row["seam"];
    if(seam.contains("samples")) {
        auto counts=json::object();double worst=0;
        for(const auto& sample:seam["samples"]) {
            auto key=std::to_string(sample.value("state",-1));counts[key]=counts.value(key,0)+1;
            if(sample.contains("deviation")&&sample["deviation"].is_number())
                worst=std::max(worst,std::abs(sample["deviation"].get<double>()));
        }
        seam["sample_state_counts"]=counts;seam["worst_abs_sample_deviation_px"]=worst;
        seam.erase("samples");
    }
    if(seam.contains("sides"))for(auto& side:seam["sides"])side.erase("samples");
    seam.erase("used_params");
}
}
int runReport(App& app, const fs::path& output, int camera, int limit, bool injectDefect) {
    const auto started=std::chrono::steady_clock::now();
    if(output.has_parent_path())fs::create_directories(output.parent_path());
    std::ofstream out(output);
    if(!out)throw std::runtime_error("cannot create report: "+output.string());
    auto snapshot=app.state();
    std::ofstream manifest(output.string()+".manifest.json");
    manifest << json{{"schema_version",1},{"engine",kInspectionEngine},{"opencv_threads",cv::getNumThreads()},{"camera_filter",camera},
        {"limit_per_camera",limit},{"defect_injected",injectDefect},{"state",snapshot}}.dump(2);
    if(!manifest)throw std::runtime_error("cannot write manifest");
    json summaries=json::array();int frames=0,errors=0;
    for(const auto& cam:snapshot["cameras_info"]) {
        const int id=cam["id"];if(camera>=0&&id!=camera)continue;
        json verdicts=json::object(),reasons=json::object();
        std::vector<double> wall,inspection,scores,areas,defects,metricsMs;
        int attempted=0,failed=0,skippedReference=0;
        for(const auto& entry:cam["frames"]) {
            const std::string frame=entry;
            if(entry==cam["reference"]){++skippedReference;continue;}
            if(limit>0&&attempted>=limit)break;
            ++attempted;++frames;
            const auto begin=std::chrono::steady_clock::now();
            json row;
            try {
                std::string error;row=app.inspectFrame(id,frame,injectDefect,error,false);
                if(!error.empty())throw std::runtime_error(error);
                if(row.value("reason","")=="no_reference"||row.value("reason","")=="size_mismatch")
                    throw std::runtime_error(row["reason"].get<std::string>());
                row["schema_version"]=1;row["type"]="frame";
                compactSeam(row);
                row.erase("native_settings");row.erase("exclusions");
                const std::string verdict=row["verdict"],reason=row.value("reason","");
                verdicts[verdict]=verdicts.value(verdict,0)+1;
                if(!reason.empty())reasons[reason]=reasons.value(reason,0)+1;
                inspection.push_back(row["ms"]);scores.push_back(row["score"]);
                areas.push_back(row["metrics"]["surface_anomaly_area_px"]);
                defects.push_back(row["metrics"]["surface_defect_count"]);
                metricsMs.push_back(row["metrics"]["timing_ms"]["metrics"]);
            } catch(const std::exception& e) {
                row={{"schema_version",1},{"type","error"},{"cam",id},{"frame",frame},{"error",e.what()}};
                ++errors;++failed;
            }
            const double elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
            row["wall_ms"]=elapsed;wall.push_back(elapsed);roundNumbers(row);
            out<<row.dump()<<'\n';
            if(!out)throw std::runtime_error("cannot write report");
        }
        summaries.push_back({{"cam",id},{"frames",attempted},{"errors",failed},{"reference_frames_skipped",skippedReference},
            {"verdicts",verdicts},{"reasons",reasons},{"wall_ms",distribution(wall)},
            {"inspection_ms",distribution(inspection)},{"metrics_ms",distribution(metricsMs)},
            {"score",distribution(scores)},{"surface_anomaly_area_px",distribution(areas)},
            {"surface_defect_count",distribution(defects)}});
        std::cerr<<"camera "<<id<<": "<<attempted<<" frames, "<<failed<<" errors\n";
    }
    json summary={{"schema_version",1},{"opencv_threads",cv::getNumThreads()},{"frames",frames},{"errors",errors},{"cameras",summaries},
        {"accuracy",nullptr},{"accuracy_note","No ground-truth labels; verdict counts are not accuracy."},
        {"wall_ms",std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count()}};
    roundNumbers(summary);
    std::ofstream summaryFile(output.string()+".summary.json");summaryFile<<summary.dump(2);
    if(!summaryFile)throw std::runtime_error("cannot write summary");
    std::cout<<summary.dump(2)<<'\n';
    return errors||frames==0?1:0;
}
}
