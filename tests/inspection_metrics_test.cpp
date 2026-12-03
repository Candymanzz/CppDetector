#include "inspect/metrics.h"
#include <opencv2/imgproc.hpp>
#include <cmath>
#include <iostream>
#include <stdexcept>

void require(bool v,const char* message){if(!v)throw std::runtime_error(message);}
void near(double a,double b){require(std::abs(a-b)<.001,"measurement mismatch");}
int main(){try{
    cd::InspectResult r;
    auto& n=r.native;n.scale=.5;n.region={10,20,30,30};n.roiArea=900;
    n.kept=cv::Mat::zeros(30,30,CV_8U);n.diff=cv::Mat(30,30,CV_8U,cv::Scalar(80));
    n.kept(cv::Rect(2,3,10,6)).setTo(255);n.kept(cv::Rect(5,5,2,2)).setTo(0);
    n.shift={7,-3};
    // An appended seam zone must not become a measured surface component.
    r.zones={{0,0,20,20},{100,100,10,10}};
    auto m=cd::inspectionMetrics(r,{200,200});
    require(m["surface_defect_count"]==1,"one component, seam separate");
    const auto& d=m["surface_defects"][0];
    near(d["area_px"],224);near(d["length_px"],20);near(d["width_px"],12);
    near(d["bbox_reference_px"][0],24);near(d["bbox_reference_px"][1],46);
    near(d["centroid_current_px"][0].get<double>()-d["centroid_reference_px"][0].get<double>(),7);
    near(d["centroid_current_px"][1].get<double>()-d["centroid_reference_px"][1].get<double>(),-3);
    near(d["diff_mean"],80);near(d["diff_stddev"],0);near(d["bbox_fill_fraction"],56./60);
    r.adaptive.valid=true;r.adaptive.size={200,200};r.adaptive.model={.1,1,0,0,.05,0,1};
    auto adaptive=cd::inspectionMetrics(r,{200,200});
    const auto expected=r.adaptive.toCurrent({float(d["centroid_reference_px"][0]),float(d["centroid_reference_px"][1])});
    near(adaptive["surface_defects"][0]["centroid_current_px"][0],expected.x);
    n.kept.setTo(0);n.kept.at<uchar>(0,0)=255;n.scale=1;
    m=cd::inspectionMetrics(r,{200,200});near(m["surface_defects"][0]["width_px"],1);
    near(m["surface_defects"][0]["area_px"],1);
    n.kept.setTo(0);m=cd::inspectionMetrics(r,{200,200});
    require(m["surface_defects"].empty(),"clean mask");near(m["surface_anomaly_area_px"],0);
    std::cout<<"metrics passed: holes, scale, geometry, translation, adaptive pose, seam separation, single pixel, clean mask\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
