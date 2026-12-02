#include "photometric.h"
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>

namespace cd {
nlohmann::json correctLocalLighting(const cv::Mat& reference,const cv::Mat& current,
    const cv::Mat& mask,double workScale,const PhotometricOptions& options,cv::Mat& corrected) {
    const auto started=std::chrono::steady_clock::now();
    nlohmann::json d={{"enabled",true},{"status","insufficient_support"},{"max_change",options.maxChange},
        {"radius_px",options.radius},{"max_gain_change",.12},{"ms",0}};
    auto finish=[&](){d["ms"]=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();return d;};
    corrected.release();
    try {
        if(reference.type()!=CV_8U||current.type()!=CV_8U||mask.type()!=CV_8U||
           reference.size()!=current.size()||reference.size()!=mask.size())
            throw std::invalid_argument("Invalid photometric input");
        const int checked=cv::countNonZero(mask);
        if(checked<256)return finish();
        const double factor=std::min(1.,192./std::max(reference.cols,reference.rows));
        const cv::Size small(std::max(1,cvRound(reference.cols*factor)),std::max(1,cvRound(reference.rows*factor)));
        cv::Mat fullMask,refMasked,curMasked,coverage,r,c;
        mask.convertTo(fullMask,CV_32F,1./255.);
        reference.convertTo(refMasked,CV_32F);current.convertTo(curMasked,CV_32F);
        cv::multiply(refMasked,fullMask,refMasked);cv::multiply(curMasked,fullMask,curMasked);
        cv::resize(fullMask,coverage,small,0,0,cv::INTER_AREA);
        cv::resize(refMasked,r,small,0,0,cv::INTER_AREA);cv::resize(curMasked,c,small,0,0,cv::INTER_AREA);
        cv::Mat denominator;cv::max(coverage,1e-6,denominator);cv::divide(r,denominator,r);cv::divide(c,denominator,c);
        cv::Mat usable=(r>5)&(r<250)&(c>5)&(c<250),base=coverage.clone();base.setTo(0,usable==0);
        const int window=std::max(3,cvRound(options.radius*workScale*factor)|1);
        // Box moments use OpenCV's constant-cost sliding sums; wide Gaussian kernels
        // here were both too expensive and too diffuse to follow mild local shadows.
        auto blur=[&](const cv::Mat& image){cv::Mat result;cv::boxFilter(image,result,-1,{window,window},{-1,-1},true,cv::BORDER_REFLECT_101);return result;};
        const auto baseSupport=blur(base);
        cv::Mat weights=base.clone(),gain=cv::Mat::ones(small,CV_32F),bias=cv::Mat::zeros(small,CV_32F),support;
        // Robust local affine regression. Spatial fields can explain only smooth lighting;
        // large residuals receive zero weight and cannot determine the next fit.
        for(int iteration=0;iteration<3;++iteration) {
            support=blur(weights);cv::Mat safe;cv::max(support,1e-6,safe);
            cv::Mat ec,er,ecc,ecr;
            cv::divide(blur(weights.mul(c)),safe,ec);cv::divide(blur(weights.mul(r)),safe,er);
            cv::divide(blur(weights.mul(c.mul(c))),safe,ecc);cv::divide(blur(weights.mul(c.mul(r))),safe,ecr);
            for(int y=0;y<small.height;++y)for(int x=0;x<small.width;++x) {
                const double muC=ec.at<float>(y,x),muR=er.at<float>(y,x);
                const double variance=std::max(0.,double(ecc.at<float>(y,x))-muC*muC);
                const double covariance=ecr.at<float>(y,x)-muC*muR;
                const double a=variance>9?std::clamp(covariance/variance,.88,1.12):1.;
                gain.at<float>(y,x)=float(a);bias.at<float>(y,x)=float(muR-a*muC);
                if(iteration<2) {
                    const double residual=r.at<float>(y,x)-(a*c.at<float>(y,x)+bias.at<float>(y,x));
                    const double ratio=residual/16.;
                    const double weight=1-ratio*ratio;
                    weights.at<float>(y,x)=std::abs(ratio)<1?float(base.at<float>(y,x)*weight*weight):0;
                }
            }
        }
        cv::Mat reliable=(support>=baseSupport*.5)&(baseSupport>.05);
        cv::GaussianBlur(gain,gain,{},std::max(1.,window/6.));
        cv::GaussianBlur(bias,bias,{},std::max(1.,window/6.));
        // Upsample the smoothly fitted gain and bias; unsupported regions receive identity.
        gain.setTo(1,reliable==0);bias.setTo(0,reliable==0);
        cv::Mat fullGain,fullBias,valid;
        cv::resize(gain,fullGain,current.size(),0,0,cv::INTER_LINEAR);
        cv::resize(bias,fullBias,current.size(),0,0,cv::INTER_LINEAR);
        cv::resize(reliable,valid,current.size(),0,0,cv::INTER_NEAREST);
        cv::Mat output=current.clone();double sum=0,peak=0,before=0,after=0;int adjusted=0,clipped=0;
        const int integerLimit=int(std::floor(options.maxChange));
        for(int y=0;y<current.rows;++y) {
            const auto* src=current.ptr<uchar>(y);const auto* ref=reference.ptr<uchar>(y);const auto* active=mask.ptr<uchar>(y);
            const auto* a=fullGain.ptr<float>(y);const auto* b=fullBias.ptr<float>(y);const auto* allowed=valid.ptr<uchar>(y);auto* dst=output.ptr<uchar>(y);
            for(int x=0;x<current.cols;++x)if(active[x]) {
                before+=std::abs(int(ref[x])-src[x]);
                if(allowed[x]) {
                    const double requested=(a[x]-1)*src[x]+b[x];
                    const double delta=std::clamp(requested,-options.maxChange,options.maxChange);
                    if(std::abs(requested)>options.maxChange)++clipped;
                    const int lower=std::max(0,int(src[x])-integerLimit);
                    const int upper=std::min(255,int(src[x])+integerLimit);
                    dst[x]=uchar(std::clamp(int(cv::saturate_cast<uchar>(src[x]+delta)),lower,upper));
                }
                const double change=std::abs(int(dst[x])-src[x]);sum+=change;peak=std::max(peak,change);
                if(change)++adjusted;after+=std::abs(int(ref[x])-dst[x]);
            }
        }
        d["status"]=adjusted?"applied":"no_change";d["adjusted_pixels"]=adjusted;
        d["clipped_pixels"]=clipped;d["mean_abs_correction"]=sum/checked;d["max_abs_correction"]=peak;
        d["mean_error_before"]=before/checked;d["mean_error_after"]=after/checked;
        d["fit_size"]={small.width,small.height};
        corrected=std::move(output);
    }catch(const std::exception& e){corrected.release();d["status"]="error";d["error"]=e.what();}
    return finish();
}
}
