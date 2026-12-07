#include "inspect/comparison.h"
#include "inspect/inspector.h"
#include "app/app.h"
#include <opencv2/imgproc.hpp>
#include <opencv2/imgcodecs.hpp>
#include <iostream>
#include <chrono>

namespace {
void require(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
cv::Mat envelope(const cv::Mat& ref,const cv::Mat& cur,int radius) {
    cv::Mat low,high,a,b,result;const auto kernel=cv::getStructuringElement(cv::MORPH_RECT,{2*radius+1,2*radius+1});
    cv::erode(ref,low,kernel);cv::dilate(ref,high,kernel);cv::subtract(low,cur,a);cv::subtract(cur,high,b);cv::max(a,b,result);return result;
}
cv::Mat texture() {
    cv::Mat result(256,256,CV_8U,cv::Scalar(170));cv::RNG rng(941);
    for(int y=8;y<245;y+=12)for(int x=8;x<245;x+=12)
        cv::rectangle(result,{x,y,rng.uniform(3,8),rng.uniform(3,8)},cv::Scalar(rng.uniform(20,100)),-1);
    cv::rectangle(result,{0,0,256,7},cv::Scalar(230),-1);return result;
}
cv::Mat colorFixture(bool marked) {
    cv::Mat image(160,160,CV_8UC3,cv::Scalar(45,160,170));
    if(marked) {
        cv::line(image,{95,50},{95,115},cv::Scalar::all(150),3);
        cv::line(image,{120,50},{120,115},cv::Scalar::all(150),3);
        cv::line(image,{95,82},{120,82},cv::Scalar::all(150),3);
    }
    return image;
}
cas::InspectOutcome compare(const cv::Mat& ref,const cv::Mat& cur,const cv::Mat& mask,const cd::ComparisonOptions& options,int radius,cv::Mat& diff) {
    cas::Settings settings;cas::InspectOutcome out;out.envelopeKernel={2*radius+1,2*radius+1};
    diff=envelope(ref,cur,radius);diff.setTo(0,mask==0);cd::compareSurface(ref,cur,mask,1,settings,options,diff,out);return out;
}
void cachedChromaParity() {
    cv::Mat reference(113,151,CV_8UC2),current(reference.size(),reference.type());
    cv::RNG rng(1761);rng.fill(reference,cv::RNG::UNIFORM,0,256);rng.fill(current,cv::RNG::UNIFORM,0,256);
    const auto original=reference.clone();
    for(auto bounds:std::vector<cv::Rect>{{0,0,151,113},{7,11,117,87}}) {
        const cv::Mat ref=reference(bounds),cur=current(bounds);
        for(cv::Size kernel:std::vector<cv::Size>{{1,1},{3,7},{11,11},{21,5}}) {
            const auto cached=cd::prepareChromaEnvelope(ref,kernel);
            for(int kind=0;kind<4;++kind) {
                cv::Mat mask(ref.size(),CV_8U,cv::Scalar(255));
                if(kind==1){cv::rectangle(mask,{0,0,mask.cols,4},0,-1);cv::circle(mask,{40,35},7,0,-1);}
                if(kind==2){mask.setTo(0);cv::fillPoly(mask,std::vector<std::vector<cv::Point>>{{{5,3},{mask.cols-2,8},{mask.cols-15,mask.rows-2},{11,mask.rows-12}}},255);}
                if(kind==3){rng.fill(mask,cv::RNG::UNIFORM,0,2);mask*=255;}
                for(double sensitivity:{.5,.85}) {
                    const auto baseline=cd::compareChroma(ref,cur,mask,kernel,8,sensitivity);
                    const auto fast=cd::compareChroma(ref,cur,mask,kernel,8,sensitivity,nullptr,&cached);
                    require(cv::norm(baseline,fast,cv::NORM_INF)==0,
                        "cached chroma equals full masked envelope, including holes, borders, strided crops and dense-mask fallback");
                }
                if(kind!=3) {
                    const auto maskedCache=cd::prepareChromaEnvelope(ref,kernel,mask);
                    cv::Mat clipped=mask.clone();cv::rectangle(clipped,{0,clipped.rows-9,clipped.cols,9},0,-1);
                    const auto expected=cd::compareChroma(ref,cur,clipped,kernel,12,.85);
                    const auto actual=cd::compareChroma(ref,cur,clipped,kernel,12,.85,nullptr,&maskedCache);
                    require(cv::norm(expected,actual,cv::NORM_INF)==0,
                        "cached nominal ROI stays exact when this frame loses boundary coverage");
                }
            }
        }
    }
    require(cv::norm(reference,original,cv::NORM_INF)==0,"chroma cache never changes reference pixels");
}
}
int main(int argc,char** argv) {
    try {
        cv::setNumThreads(1);
        cachedChromaParity();
        if(argc==3&&std::string(argv[1])=="--fixtures") {
            const auto directory=std::filesystem::path(argv[2]);std::filesystem::create_directories(directory);
            auto base=texture(),cut=base.clone();cv::rectangle(cut,{100,7,12,3},cv::Scalar(230),-1);
            cv::Mat shifted;cv::warpAffine(base,shifted,cv::Matx23d(1,0,10,0,1,6),base.size(),cv::INTER_LINEAR,cv::BORDER_REPLICATE);
            cv::imwrite((directory/"base.png").string(),base);cv::imwrite((directory/"cut.png").string(),cut);cv::imwrite((directory/"shifted.png").string(),shifted);
            cv::imwrite((directory/"color-base.png").string(),colorFixture(false));cv::imwrite((directory/"color-cut.png").string(),colorFixture(true));return 0;
        }
        cd::ComparisonOptions options;require(!options.active()&&!options.separatePose,"all experiments default off");
        const auto defaults=options.toJson();require(!options.apply({{"comparison_max_suppressed_fraction",1.1}}).empty()&&options.toJson()==defaults,"invalid fraction atomic");
        require(!options.apply({{"comparison_paired_enabled",1}}).empty(),"boolean type checked");
        require(!options.apply({{"comparison_color_enabled",1}}).empty()&&!options.apply({{"comparison_color_threshold",0}}).empty(),"color options validated");

        const auto colorBase=colorFixture(false),colorCut=colorFixture(true);
        cv::Mat colorMask(colorBase.size(),CV_8U,cv::Scalar(255)),grayBase,grayCut;
        cv::cvtColor(colorBase,grayBase,cv::COLOR_BGR2GRAY);cv::cvtColor(colorCut,grayCut,cv::COLOR_BGR2GRAY);
        require(cv::norm(grayBase,grayCut,cv::NORM_INF)==0,"fixture has equal luminance but different colour");
        const auto refChroma=cd::prepareComparisonChroma(colorBase,colorBase.size());
        const auto curChroma=cd::prepareComparisonChroma(colorCut,colorBase.size());
        const auto evidence=cd::compareChroma(refChroma,curChroma,colorMask,{7,7},8,.8);
        require(cv::countNonZero(evidence)>100,"colour detects equal-luminance letter");
        cv::Mat luminance,combined=cv::Mat::zeros(grayBase.size(),CV_8U);cas::InspectOutcome separated;
        separated.envelopeKernel={7,7};cd::ComparisonOptions jointOptions;jointOptions.color=true;cas::Settings jointSettings;
        cd::compareSurface(grayBase,grayCut,colorMask,1,jointSettings,jointOptions,combined,separated,evidence,&luminance);
        require(cv::countNonZero(luminance)==0&&cv::countNonZero(combined)>100,"learning receives only luminance while colour remains in combined comparison");
        colorMask({85,40,45,85}).setTo(0);
        require(cv::countNonZero(cd::compareChroma(refChroma,curChroma,colorMask,{7,7},8,.8))==0,"colour respects excluded pixels");
        cv::Mat shaded;colorBase.convertTo(shaded,CV_8U,.85);
        colorMask.setTo(255);
        require(cv::countNonZero(cd::compareChroma(refChroma,cd::prepareComparisonChroma(shaded,shaded.size()),colorMask,{7,7},8,.8))==0,"mild achromatic shadow stays below colour threshold");
        cd::InspectParams colorParams;colorParams.sensitivity=.8;colorParams.rejectThreshold=22;
        cd::Inspector colorInspector;colorInspector.setReference(colorBase,{},colorParams);
        require(!colorInspector.inspect(colorCut,colorParams).reject,"colour-off preserves grayscale comparison");
        colorParams.comparison.color=true;const auto colorResult=colorInspector.inspect(colorCut,colorParams);
        require(colorResult.reject&&colorResult.native.comparison.value("color_pixels",0)>100,"colour evidence reaches native component scoring");
        colorParams.comparison.paired=true;colorParams.comparison.budget=true;colorParams.comparison.maxSuppressedFraction=0;
        const auto colorProtected=colorInspector.inspect(colorCut,colorParams);
        require(colorProtected.reject&&colorProtected.native.comparison.value("suppressed_pixels",-1)==0,"paired comparison cannot erase colour evidence");

        cv::Mat base(64,64,CV_8U,cv::Scalar(60));base.rowRange(0,5).setTo(220);
        auto cut=base.clone();cut({20,5,10,3}).setTo(220);
        cv::Mat mask(base.size(),CV_8U,cv::Scalar(255)),diff;
        require(cv::countNonZero(envelope(base,cut,3))==0,"fixture demonstrates classic white reuse");
        options.paired=true;options.diagnostics=true;
        const auto protectedCut=compare(base,cut,mask,options,3,diff);
        require(cv::countNonZero(diff)==30,"new unpaired white pixels are retained");
        require(protectedCut.comparison["matched_cells"]==0,"isolated cut cannot define a surface translation");
        require(!protectedCut.comparisonStrict.empty()&&!protectedCut.comparisonRemoved.empty(),"diagnostic maps captured");

        cv::Mat edge(64,64,CV_8U,cv::Scalar(60));edge.colRange(0,8).setTo(220);
        auto edgeCut=edge.clone();edgeCut({8,20,3,20}).setTo(220);mask.colRange(0,8).setTo(0);
        options={};options.roiGuard=true;const auto guarded=compare(edge,edgeCut,mask,options,3,diff);
        require(cv::countNonZero(diff)>0,"white outside ROI cannot explain an interior cut");
        require(cv::countNonZero(diff&~mask)==0,"guard never restores excluded output pixels");
        cv::Mat guardedLuminance;cas::InspectOutcome guardOutput;guardOutput.envelopeKernel={7,7};cas::Settings guardSettings;
        cd::compareSurface(edge,edgeCut,mask,1,guardSettings,options,diff,guardOutput,{},&guardedLuminance);
        require(cv::countNonZero(guardedLuminance&~mask)==0&&cv::norm(guardedLuminance,diff,cv::NORM_INF)==0,"separate luminance map cannot leak excluded envelope pixels into learning");

        base=texture();cv::Mat moved;cv::warpAffine(base,moved,cv::Matx23d(1,0,1,0,1,1),base.size(),cv::INTER_NEAREST,cv::BORDER_REPLICATE);
        mask=cv::Mat(base.size(),CV_8U,cv::Scalar(255));options={};options.paired=true;options.diagnostics=true;
        auto normal=compare(base,moved,mask,options,2,diff);
        std::cout<<"paired "<<normal.comparison<<"\n";
        require(normal.comparison["matched_cells"].get<int>()>0,"coherent residual translation is compensated");
        require(normal.comparison["suppressed_pixels"].get<int>()>0,"confirmed paired edge changes are removed");
        auto damaged=moved.clone();damaged({100,100,3,25}).setTo(255);compare(base,damaged,mask,options,2,diff);
        require(cv::countNonZero(diff({100,100,3,25})>40)>=15,"new cut remains under a valid coherent motion");

        options={};options.budget=true;options.maxSuppressedFraction=.01;
        auto limited=compare(base,moved,mask,options,2,diff);
        require(!limited.comparisonComplete&&limited.reject&&limited.reason=="comparison_budget_exceeded","budget excess marks an incomplete comparison");
        require(limited.comparison["budget_cells"].get<int>()>0&&cv::countNonZero(diff)>0,"whole over-budget cells revert to strict comparison");

        cv::Mat bgr,shifted;cv::cvtColor(base,bgr,cv::COLOR_GRAY2BGR);
        cv::warpAffine(bgr,shifted,cv::Matx23d(1,0,10,0,1,6),bgr.size(),cv::INTER_LINEAR,cv::BORDER_REPLICATE);
        cd::InspectParams p;p.maxAlignmentShiftX=p.maxAlignmentShiftY=4;p.comparison.separatePose=true;p.comparison.searchRadius=32;
        cd::Inspector inspector;inspector.setReference(bgr,{},p);
        auto pose=inspector.inspect(shifted,p);
        std::cout<<"pose "<<pose.native.pose<<" reason="<<pose.reason<<"\n";
        require(pose.reject&&pose.reason=="pose_tolerance_exceeded","product placement is independently rejected");
        require(!pose.native.aligned.empty()&&cv::norm(pose.shift)>5,"placement rejection retains compensated comparison");
        p.comparison.searchRadius=8;auto outsideSearch=inspector.inspect(shifted,p);
        require(!outsideSearch.controlComplete&&!outsideSearch.native.pose.value("evaluated",true)&&outsideSearch.reason=="positioning_search_exceeded","technical search failure cannot be a complete placement verdict");
        p.comparison.searchRadius=32;
        p.comparison.separatePose=false;auto legacy=inspector.inspect(shifted,p);
        require(legacy.reason=="shift_exceeded"&&cv::norm(legacy.shift)<.01,"disabled experiment preserves legacy positioning");
        p.comparison.separatePose=true;p.adaptiveRoi.enabled=true;p.adaptiveRoi.maxMotion=32;inspector.setReference(bgr,{},p);
        pose=inspector.inspect(shifted,p);
        require(pose.adaptive.valid&&pose.native.pose.value("reject",false)&&pose.reject,"adaptive geometry also enforces manufacturing pose limits");

        cv::Mat sample=bgr.clone();sample({100,7,12,3}).setTo(cv::Scalar::all(230));
        cd::InspectParams learnedParams;learnedParams.learningRobustEnabled=false;
        inspector.setReference(bgr,{},learnedParams);inspector.setLearned({{"normal",{0,0,bgr.cols,bgr.rows},sample}});
        const auto learned=inspector.inspect(sample,learnedParams);
        learnedParams.comparison.paired=true;
        const auto isolated=inspector.inspect(sample,learnedParams);
        require(isolated.native.comparison.value("learning_bypassed",false)&&cv::sum(isolated.native.diff)[0]>cv::sum(learned.native.diff)[0],"paired comparison bypasses already attached native normal samples");

        const auto directory=std::filesystem::temp_directory_path()/("cpp-comparison-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        {
            cd::App app(directory/"frames",directory/"config/test.json",directory/"logs");std::string error;
            require(app.setReferenceFromImage(0,bgr,error),"test reference");
            require(app.setCamera(0,{{"comparison_paired_enabled",true}},error),"enable paired mode");
            const auto state=app.state()["cameras_info"][0];require(state["comparison_paired_enabled"]==true&&state["feature_learning_enabled"]==false&&state["geometric_learning_enabled"]==false,"isolated mode excludes sample learning");
            const auto result=app.inspectUpload(0,bgr,"normal",false,error);
            app.learnRegion(0,{{"version",result["ver"]}},error);require(!error.empty(),"training is explicitly blocked in isolated comparison");
        }
        std::filesystem::remove_all(directory);
        std::cout<<"Comparison guard, pairing, budget, pose separation and mode lifecycle passed\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
