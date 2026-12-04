/**
 * 外部UMB/UWB等测距与双车视觉结果的软约束。
 * 参数：两帧位姿、天线外参、距离/可选质量分/标准差，以及同步和异常值门限。
 * 步骤：物理/时间检查→把光心转换成天线位置→斜距换算水平距离→残差门控→加权径向校正。
 * 结果：校正后的光心x/y，yaw保持视觉值；返回status说明跳过原因。不是EKF或完整协同SLAM。
 */
#include "Cooperative.h"
#include <algorithm>
#include <cmath>
namespace vision {
CooperativeResult constrainDistance(const VehicleObservation& first,
 const VehicleObservation& second, const RangeObservation& range, const CooperativeOptions& options) {
    const auto& a=first; const auto& b=second; const auto& r=range; const auto& o=options;
    CooperativeResult out; out.first=a.pose; out.second=b.pose;
    auto reject=[&](const char* why){out.status=why; return out;};
    auto finitePose=[](const VehicleObservation& v){return v.pose.valid &&
        std::isfinite(v.pose.x)&&std::isfinite(v.pose.y)&&std::isfinite(v.pose.yaw)&&
        std::isfinite(v.confidence)&&v.confidence>0&&v.confidence<=1&&
        std::isfinite(v.cameraHeightM)&&v.cameraHeightM>0&&cv::checkRange(cv::Mat(v.rangeOffset));};
    if(!finitePose(a)||!finitePose(b)) return reject("missing_visual_pose");
    if(r.stampNs<0||a.stampNs<0||b.stampNs<0||!std::isfinite(r.distanceM)||r.distanceM<=0||
       !std::isfinite(r.confidence)||r.confidence<=0||r.confidence>1||
       !std::isfinite(r.sigmaM)||r.sigmaM<=0) return reject("invalid_range");
    if(o.maxSkewMs<0||!std::isfinite(o.visualSigmaM)||o.visualSigmaM<=0||
       !std::isfinite(o.maxResidualM)||o.maxResidualM<=0||
       !std::isfinite(o.maxCorrectionM)||o.maxCorrectionM<=0) return reject("invalid_options");
    auto lo=std::min({a.stampNs,b.stampNs,r.stampNs}), hi=std::max({a.stampNs,b.stampNs,r.stampNs});
    if(hi-lo>static_cast<int64_t>(o.maxSkewMs)*1000000LL) return reject("time_skew");
    auto antenna=[](const VehicleObservation& v){double c=std::cos(v.pose.yaw),s=std::sin(v.pose.yaw);
        return cv::Vec3d(v.pose.x+c*v.rangeOffset[0]-s*v.rangeOffset[1],
            v.pose.y+s*v.rangeOffset[0]+c*v.rangeOffset[1],v.cameraHeightM+v.rangeOffset[2]);};
    auto d=antenna(b)-antenna(a); double horizontal=std::hypot(d[0],d[1]);
    const double predicted=r.slant?cv::norm(d):horizontal;
    if (!std::isfinite(predicted)) return reject("invalid_geometry");
    out.predictedM=predicted;
    out.residualM=r.distanceM-out.predictedM;
    if(horizontal<.02) return reject("degenerate_baseline");
    if(std::abs(out.residualM)>o.maxResidualM) return reject("range_outlier");
    double target=r.distanceM, sigma=r.sigmaM;
    if(r.slant){
        if(r.distanceM<=std::abs(d[2])) return reject("impossible_slant_range");
        target=std::sqrt(r.distanceM*r.distanceM-d[2]*d[2]);
        if(target<.02) return reject("degenerate_baseline");
        sigma*=r.distanceM/target;
    }
    const double va=o.visualSigmaM*o.visualSigmaM/std::max(.01,a.confidence);
    const double vb=o.visualSigmaM*o.visualSigmaM/std::max(.01,b.confidence);
    const double vr=sigma*sigma/std::max(.01,r.confidence);
    if(!std::isfinite(va+vb+vr)||va+vb+vr<=0) return reject("invalid_variance");
    const double delta=(target-horizontal)/(va+vb+vr);
    const double ca=va*delta,cb=vb*delta;
    if(std::max(std::abs(ca),std::abs(cb))>o.maxCorrectionM) return reject("correction_too_large");
    out.first.x-=ca*d[0]/horizontal; out.first.y-=ca*d[1]/horizontal;
    out.second.x+=cb*d[0]/horizontal; out.second.y+=cb*d[1]/horizontal;
    out.applied=true; out.status="applied"; return out;
}
}
