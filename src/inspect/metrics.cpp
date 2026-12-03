#include "metrics.h"
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <chrono>

namespace cd {
nlohmann::json inspectionMetrics(const InspectResult& r, cv::Size frameSize) {
    using json = nlohmann::json;
    const auto start = std::chrono::steady_clock::now();
    const auto& n = r.native;
    const double scale = n.scale > 0 ? n.scale : 1;
    const auto mm = r.settings.mmPerPixel(frameSize);
    json result = {{"schema_version",1},{"frame_size_px",{frameSize.width,frameSize.height}},
        {"measurement_space","reference_original_px"},{"position_space","current_frame_px"},
        {"metric_scale_source",r.settings.calibration.ready()?"calibrated":"estimated"},
        {"mm_per_pixel",{mm.x,mm.y}},{"work_scale",scale},
        {"roi_area_px",n.roiArea/(scale*scale)},{"surface_skipped",n.surfaceSkipped},
        {"pixel_threshold",n.pixelThreshold},{"min_blob_area_px",r.settings.minBlobArea},
        {"blobs_before_filter",n.blobsTotal},{"largest_dropped_blob_area_px",n.largestDroppedBlob/(scale*scale)},
        {"brightness",{{"reference_mean",n.refMean},{"current_mean",n.curMean},{"gain",n.gain}}},
        {"difference",{{"mean",n.diffMean},{"max",n.diffMax},{"p99",n.diffP99}}},
        {"timing_ms",{{"inspection",r.ms},{"alignment",n.alignMs},{"difference",n.diffMs},
            {"anomaly",n.anomalyMs},{"learning",r.learningMs},{"seam",n.seamMs}}},
        {"surface_defects",json::array()}};
    double totalArea = 0, largestArea = 0;
    if (!n.kept.empty()) {
        cv::Mat labels, stats, centres;
        const int count = cv::connectedComponentsWithStats(n.kept,labels,stats,centres,8,CV_32S);
        for (int id=1; id<count; ++id) {
            const cv::Rect box(stats.at<int>(id,cv::CC_STAT_LEFT),stats.at<int>(id,cv::CC_STAT_TOP),
                stats.at<int>(id,cv::CC_STAT_WIDTH),stats.at<int>(id,cv::CC_STAT_HEIGHT));
            const cv::Mat mask = labels(box)==id;
            const int pixels = stats.at<int>(id,cv::CC_STAT_AREA);
            const double area = pixels/(scale*scale);
            totalArea += area; largestArea = std::max(largestArea,area);
            cv::Point2f centre(float((centres.at<double>(id,0)+n.region.x)/scale),
                float((centres.at<double>(id,1)+n.region.y)/scale));
            const cv::Point2f current = r.adaptive.valid ? r.adaptive.toCurrent(centre) :
                centre + cv::Point2f(float(n.shift.x),float(n.shift.y));
            std::vector<std::vector<cv::Point>> contours;
            cv::findContours(mask,contours,cv::RETR_EXTERNAL,cv::CHAIN_APPROX_SIMPLE);
            // Pixel support corners preserve width/length for single-pixel and thin defects.
            std::vector<cv::Point2f> corners, metricCorners;
            for (const auto& contour:contours) for (const auto& p:contour)
                for (int y=0;y<2;++y) for(int x=0;x<2;++x) {
                    cv::Point2f q(float((p.x+x)/scale),float((p.y+y)/scale));
                    corners.push_back(q);metricCorners.emplace_back(float(q.x*mm.x),float(q.y*mm.y));
                }
            const auto oriented=cv::minAreaRect(corners), metric=cv::minAreaRect(metricCorners);
            double peak=0;cv::minMaxLoc(n.diff(box),nullptr,&peak,nullptr,nullptr,mask);
            cv::Scalar mean,sd;cv::meanStdDev(n.diff(box),mean,sd,mask);
            const double length=std::max(oriented.size.width,oriented.size.height);
            const double width=std::min(oriented.size.width,oriented.size.height);
            double angle=oriented.angle+(oriented.size.width<oriented.size.height?90:0);
            if(angle>=180)angle-=180;
            result["surface_defects"].push_back({{"id",id},{"area_px",area},{"area_mm2",area*mm.x*mm.y},
                {"area_percent_roi",n.roiArea>0?100.*pixels/n.roiArea:0.},
                {"bbox_reference_px",{(box.x+n.region.x)/scale,(box.y+n.region.y)/scale,box.width/scale,box.height/scale}},
                {"centroid_reference_px",{centre.x,centre.y}},{"centroid_current_px",{current.x,current.y}},
                {"centroid_current_normalized",{current.x/std::max(1,frameSize.width),current.y/std::max(1,frameSize.height)}},
                {"bbox_width_mm",box.width/scale*mm.x},{"bbox_height_mm",box.height/scale*mm.y},
                {"length_px",length},{"width_px",width},{"angle_deg",angle},
                {"length_mm",std::max(metric.size.width,metric.size.height)},
                {"width_mm",std::min(metric.size.width,metric.size.height)},
                {"aspect_ratio",width>0?length/width:0.},{"bbox_fill_fraction",double(pixels)/box.area()},
                {"diff_mean",mean[0]},{"diff_stddev",sd[0]},{"diff_max",peak}});
        }
    }
    result["surface_defect_count"]=result["surface_defects"].size();
    result["surface_anomaly_area_px"]=totalArea;
    result["largest_surface_defect_area_px"]=largestArea;
    result["timing_ms"]["metrics"]=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    return result;
}
}
