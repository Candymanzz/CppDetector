#include "comparison.h"
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>

namespace cd {
using json=nlohmann::json;
json ComparisonOptions::toJson() const {
    return {{"comparison_roi_guard_enabled",roiGuard},{"comparison_paired_enabled",paired},
        {"comparison_budget_enabled",budget},{"comparison_diagnostics_enabled",diagnostics},
        {"pose_limits_independent_enabled",separatePose},{"comparison_max_suppressed_fraction",maxSuppressedFraction},
        {"positioning_search_radius_px",searchRadius},{"comparison_color_enabled",color},{"comparison_color_threshold",colorThreshold}};
}
std::string ComparisonOptions::apply(const json& j) {
    auto next=*this;
    for(auto field:{std::make_pair("comparison_roi_guard_enabled",&next.roiGuard),
        std::make_pair("comparison_paired_enabled",&next.paired),std::make_pair("comparison_budget_enabled",&next.budget),
        std::make_pair("comparison_diagnostics_enabled",&next.diagnostics),std::make_pair("pose_limits_independent_enabled",&next.separatePose),
        std::make_pair("comparison_color_enabled",&next.color)}) {
        if(!j.contains(field.first))continue;
        if(!j[field.first].is_boolean())return std::string(field.first)+" must be boolean";
        *field.second=j[field.first].get<bool>();
    }
    for(auto field:{std::make_pair("comparison_max_suppressed_fraction",&next.maxSuppressedFraction),
        std::make_pair("positioning_search_radius_px",&next.searchRadius),std::make_pair("comparison_color_threshold",&next.colorThreshold)}) {
        if(!j.contains(field.first))continue;
        if(!j[field.first].is_number())return std::string(field.first)+" must be a number";
        const double value=j[field.first].get<double>();
        const bool radius=std::string(field.first)=="positioning_search_radius_px";
        const bool color=std::string(field.first)=="comparison_color_threshold";
        if(!std::isfinite(value)||value<(radius?8.:(color?2.:0.))||value>(radius?240.:(color?40.:1.)))return std::string(field.first)+" out of range";
        *field.second=value;
    }
    *this=next;return {};
}

cv::Mat prepareComparisonChroma(const cv::Mat& bgr,cv::Size size) {
    cv::Mat resized=bgr,blurred,lab,chroma;
    if(bgr.size()!=size)cv::resize(bgr,resized,size,0,0,cv::INTER_AREA);
    cv::GaussianBlur(resized,blurred,{5,5},0);
    if(blurred.channels()==1)cv::cvtColor(blurred,blurred,cv::COLOR_GRAY2BGR);
    cv::cvtColor(blurred,lab,cv::COLOR_BGR2Lab);
    chroma.create(size,CV_8UC2);const int channels[]={1,0,2,1};cv::mixChannels(&lab,1,&chroma,1,channels,2);
    return chroma;
}

ChromaEnvelope prepareChromaEnvelope(const cv::Mat& ref,cv::Size kernelSize,const cv::Mat& mask) {
    ChromaEnvelope result;result.kernel=kernelSize;
    const auto kernel=cv::getStructuringElement(cv::MORPH_RECT,kernelSize);
    result.mask=mask.empty()?cv::Mat(ref.size(),CV_8U,cv::Scalar(255)):mask.clone();
    auto lower=ref.clone(),upper=ref.clone();const cv::Mat outside=result.mask==0;
    lower.setTo(cv::Scalar::all(255),outside);upper.setTo(cv::Scalar::all(0),outside);
    cv::erode(lower,result.lower,kernel);cv::dilate(upper,result.upper,kernel);
    return result;
}

cv::Mat compareChroma(const cv::Mat& ref,const cv::Mat& cur,const cv::Mat& mask,
    cv::Size kernelSize,double colorThreshold,double sensitivity,ChromaTiming* timing,const ChromaEnvelope* cached) {
    const auto start=std::chrono::steady_clock::now();
    const auto kernel=cv::getStructuringElement(cv::MORPH_RECT,kernelSize);
    if(cached && cached->kernel==kernelSize && cached->lower.size()==ref.size() && cached->upper.size()==ref.size() &&
       cached->mask.size()==mask.size() && cv::countNonZero(mask&~cached->mask)==0) {
        cv::Mat affected;cv::dilate(cached->mask&~mask,affected,kernel,{-1,-1},1,cv::BORDER_CONSTANT,0);
        const cv::Mat boundary=mask&affected;
        // Recompute only neighborhoods touching this frame's actual mask.
        // Dense exclusions use the full masked implementation instead.
        if(cv::countNonZero(boundary)<=mask.total()/5) {
            const auto envelopeEnd=std::chrono::steady_clock::now();
            cv::Mat result=cv::Mat::zeros(mask.size(),CV_8U);
            const int nativeThreshold=std::max(1,cvRound(80.-75.*std::clamp(sensitivity,0.,1.)));
            const double squaredThreshold=colorThreshold*colorThreshold;
            const int rx=kernelSize.width/2,ry=kernelSize.height/2;
            for(int y=0;y<mask.rows;++y) {
                const auto* valid=mask.ptr<uchar>(y);const auto* changed=affected.ptr<uchar>(y);
                const auto* current=cur.ptr<cv::Vec2b>(y);
                const auto* lower=cached->lower.ptr<cv::Vec2b>(y);const auto* upper=cached->upper.ptr<cv::Vec2b>(y);
                auto* output=result.ptr<uchar>(y);
                for(int x=0;x<mask.cols;++x)if(valid[x]) {
                    cv::Vec2b lo=lower[x],hi=upper[x];
                    if(changed[x]) {
                        lo={255,255};hi={0,0};
                        for(int sy=std::max(0,y-ry);sy<=std::min(mask.rows-1,y+ry);++sy) {
                            const auto* active=mask.ptr<uchar>(sy);const auto* values=ref.ptr<cv::Vec2b>(sy);
                            for(int sx=std::max(0,x-rx);sx<=std::min(mask.cols-1,x+rx);++sx)if(active[sx])
                                for(int c=0;c<2;++c){lo[c]=std::min(lo[c],values[sx][c]);hi[c]=std::max(hi[c],values[sx][c]);}
                        }
                    }
                    int squared=0;
                    for(int c=0;c<2;++c){const int d=std::max({0,int(lo[c])-current[x][c],int(current[x][c])-hi[c]});squared+=d*d;}
                    if(squared>squaredThreshold)output[x]=cv::saturate_cast<uchar>(std::sqrt(double(squared))*nativeThreshold/colorThreshold);
                }
            }
            if(timing){timing->envelopeMs=std::chrono::duration<double,std::milli>(envelopeEnd-start).count();
                timing->distanceMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-envelopeEnd).count();}
            return result;
        }
    }
    cv::Mat lower=ref.clone(),upper=ref.clone();lower.setTo(cv::Scalar::all(255),mask==0);upper.setTo(cv::Scalar::all(0),mask==0);
    cv::erode(lower,lower,kernel);cv::dilate(upper,upper,kernel);
    const auto envelopeEnd=std::chrono::steady_clock::now();
    cv::Mat a,b,delta;cv::subtract(lower,cur,a);cv::subtract(cur,upper,b);cv::max(a,b,delta);
    cv::Mat result=cv::Mat::zeros(mask.size(),CV_8U);
    const int nativeThreshold=std::max(1,cvRound(80.-75.*std::clamp(sensitivity,0.,1.)));
    const double squaredThreshold=colorThreshold*colorThreshold;
    for(int y=0;y<mask.rows;++y) {
        const auto* valid=mask.ptr<uchar>(y);const auto* row=delta.ptr<cv::Vec2b>(y);auto* output=result.ptr<uchar>(y);
        for(int x=0;x<mask.cols;++x)if(valid[x]) {
            const auto d=row[x];const int squared=int(d[0])*d[0]+int(d[1])*d[1];
            if(squared>squaredThreshold)output[x]=cv::saturate_cast<uchar>(std::sqrt(double(squared))*nativeThreshold/colorThreshold);
        }
    }
    if(timing) {
        timing->envelopeMs=std::chrono::duration<double,std::milli>(envelopeEnd-start).count();
        timing->distanceMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-envelopeEnd).count();
    }
    return result;
}

void compareSurface(const cv::Mat& ref,const cv::Mat& cur,const cv::Mat& mask,double scale,
    const cas::Settings& settings,const ComparisonOptions& options,cv::Mat& diff,cas::InspectOutcome& out,const cv::Mat& colorEvidence,cv::Mat* luminanceOutput) {
    const auto started=std::chrono::steady_clock::now();
    json report=options.toJson();report["enabled"]=true;report["learning_bypassed"]=options.isolated();
    int matched=0,unconfirmed=0,budgetCells=0,phaseCells=0;
    cv::Mat strict;cv::absdiff(ref,cur,strict);strict.setTo(0,mask==0);
    const cv::Mat strictGray=luminanceOutput?strict.clone():cv::Mat{};
    if(!colorEvidence.empty())cv::max(strict,colorEvidence,strict);
    report["color_pixels"]=colorEvidence.empty()?0:cv::countNonZero(colorEvidence);
    const double sensitivity=std::clamp(settings.sensitivity,0.,1.);
    const double corner=std::min(1.,sensitivity*cas::kUpperCornerSensitivityMultiplier);
    const int threshold=std::max(1,cvRound(80.-75.*corner));
    // Same visible-energy cutoff as native scoring, conservatively using the corner threshold.
    auto flagged=[&](const cv::Mat& value){cv::Mat energy;value.convertTo(energy,CV_8U,128./threshold);return energy>63;};
    const cv::Mat rawFlags=flagged(strict)&mask;
    try {
        if(options.roiGuard && !options.paired) {
            cv::Mat lower=ref.clone(),upper=ref.clone(),lo,hi;
            lower.setTo(255,mask==0);upper.setTo(0,mask==0);
            const auto kernel=cv::getStructuringElement(cv::MORPH_RECT,out.envelopeKernel);
            cv::erode(lower,lower,kernel);cv::dilate(upper,upper,kernel);
            cv::subtract(lower,cur,lo);cv::subtract(cur,upper,hi);cv::max(lo,hi,diff);
        }
        if(options.paired)diff=luminanceOutput?strictGray.clone():strict.clone();
        if(luminanceOutput)*luminanceOutput=diff.clone();
        const int tileSize=std::max(16,cvRound(64*scale));
        const int rx=(out.envelopeKernel.width-1)/2,ry=(out.envelopeKernel.height-1)/2;
        // Without local matching/budget the whole-image max is identical to
        // visiting every tile, and luminanceOutput already holds the gray diff.
        if(!options.paired && !options.budget) {
            if(!colorEvidence.empty())cv::max(diff,colorEvidence,diff);
        } else for(int top=0;top<ref.rows;top+=tileSize)for(int left=0;left<ref.cols;left+=tileSize) {
            const cv::Rect tile(left,top,std::min(tileSize,ref.cols-left),std::min(tileSize,ref.rows-top));
            const int area=cv::countNonZero(mask(tile));if(!area)continue;
            if(options.paired && (rx||ry) && cv::countNonZero(rawFlags(tile))>=4) {
                bool accepted=false;
                double brightMass=0,darkMass=0;
                for(int y=tile.y;y<tile.br().y;++y)for(int x=tile.x;x<tile.br().x;++x)if(mask.at<uchar>(y,x)) {
                    const int delta=int(cur.at<uchar>(y,x))-ref.at<uchar>(y,x);
                    if(delta>4)brightMass+=delta;if(delta< -4)darkMass-=delta;
                }
                const double mass=std::max(brightMass,darkMass);
                if(tile.width>=16 && tile.height>=16 && area>=.95*tile.area() && mass>0 && std::min(brightMass,darkMass)>=.60*mass) {
                    ++phaseCells;
                    cv::Mat a,b,hann;ref(tile).convertTo(a,CV_32F);cur(tile).convertTo(b,CV_32F);
                    a-=cv::mean(a,mask(tile))[0];b-=cv::mean(b,mask(tile))[0];
                    a.setTo(0,mask(tile)==0);b.setTo(0,mask(tile)==0);
                    cv::createHanningWindow(hann,tile.size(),CV_32F);
                    double response=0;const auto shift=cv::phaseCorrelate(a,b,hann,&response);
                    if(std::isfinite(shift.x)&&std::isfinite(shift.y)&&response>=.25 &&
                       std::abs(shift.x)<=rx+.35 && std::abs(shift.y)<=ry+.35) {
                        const cv::Point offset(cvRound(shift.x),cvRound(shift.y));
                        const auto source=tile-offset;
                        if(offset!=cv::Point{} && std::abs(offset.x)<=rx && std::abs(offset.y)<=ry &&
                           (source&cv::Rect({},ref.size()))==source) {
                            const cv::Mat valid=mask(tile)&mask(source);
                            cv::Mat candidate;cv::absdiff(ref(source),cur(tile),candidate);
                            double positive=0,negative=0,before=0,after=0;int improved=0;bool worse=false;
                            for(int qy=0;qy<2;++qy)for(int qx=0;qx<2;++qx) {
                                const cv::Rect q(qx*tile.width/2,qy*tile.height/2,
                                    (qx?tile.width:tile.width/2)-qx*tile.width/2,
                                    (qy?tile.height:tile.height/2)-qy*tile.height/2);
                                double oldError=0,newError=0;int count=0;
                                for(int y=q.y;y<q.br().y;++y)for(int x=q.x;x<q.br().x;++x)if(valid.at<uchar>(y,x)) {
                                    const int delta=int(cur.at<uchar>(tile.y+y,tile.x+x))-ref.at<uchar>(tile.y+y,tile.x+x);
                                    if(delta>4)positive+=delta;if(delta< -4)negative-=delta;
                                    oldError+=std::min(32,int(strict.at<uchar>(tile.y+y,tile.x+x)));
                                    newError+=std::min(32,int(candidate.at<uchar>(y,x)));++count;
                                }
                                before+=oldError;after+=newError;
                                if(count>=16) {
                                    oldError/=count;newError/=count;
                                    if(oldError-newError>.15)++improved;
                                    if(newError-oldError>std::max(.35,oldError*.10))worse=true;
                                }
                            }
                            const double larger=std::max(positive,negative);
                            if(cv::countNonZero(valid)>=.95*area && larger>0 &&
                               std::min(positive,negative)>=.60*larger && improved>=2 && !worse && after<before*.80) {
                                // One translated source per cell; do not choose a different white source per pixel.
                                candidate.copyTo(diff(tile),valid);accepted=true;++matched;
                            }
                        }
                    }
                }
                if(!accepted)++unconfirmed;
            }
            // A colour defect cannot be erased by luminance matching or its budget.
            if(luminanceOutput)diff(tile).copyTo((*luminanceOutput)(tile));
            if(!colorEvidence.empty()){cv::Mat target=diff(tile);cv::max(target,colorEvidence(tile),target);}
            if(options.budget) {
                const cv::Mat removed=rawFlags(tile)&~flagged(diff(tile));
                if(cv::countNonZero(removed)>options.maxSuppressedFraction*area) {
                    // Reject the whole local relaxation, rather than keep an arbitrary subset of pixels.
                    strict(tile).copyTo(diff(tile));++budgetCells;
                    if(luminanceOutput)strictGray(tile).copyTo((*luminanceOutput)(tile));
                }
            }
        }
        diff.setTo(0,mask==0);
        if(luminanceOutput)luminanceOutput->setTo(0,mask==0);
        if(budgetCells) {
            out.comparisonComplete=false;out.reject=settings.sensitivity>0;
            if(out.reason.empty())out.reason="comparison_budget_exceeded";
        }
        const cv::Mat finalFlags=flagged(diff)&mask,removed=rawFlags&~finalFlags;
        report["status"]=budgetCells?"budget_exceeded":"compared";
        report["strict_changed_pixels"]=cv::countNonZero(rawFlags);
        report["final_changed_pixels"]=cv::countNonZero(finalFlags);
        report["suppressed_pixels"]=cv::countNonZero(removed);
        if(options.diagnostics) {
            out.comparisonStrict=strict.clone();out.comparisonRelaxed=diff.clone();
            out.comparisonRemoved=cv::Mat::zeros(diff.size(),CV_8U);strict.copyTo(out.comparisonRemoved,removed);
        }
    }catch(const std::exception& e) {
        if(luminanceOutput)*luminanceOutput=strictGray.clone();
        diff=strict.clone();out.comparisonComplete=false;out.reject=settings.sensitivity>0;
        if(out.reason.empty())out.reason="comparison_error";report["status"]="error";report["error"]=e.what();
    }
    report["matched_cells"]=matched;report["unconfirmed_cells"]=unconfirmed;
    report["phase_cells"]=phaseCells;report["budget_cells"]=budgetCells;
    report["ms"]=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();
    out.comparison=std::move(report);
}
}
