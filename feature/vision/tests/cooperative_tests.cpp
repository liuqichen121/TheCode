/**
 * 距离约束回归：构造可独立计算的两车几何，验证修正方向/质量权重/斜距和天线偏移。
 * 同时覆盖缺失位姿、零质量、时钟偏差、异常测距、重合位置和非法参数。
 * 无相机/网络依赖；断言失败以非零退出，不把启发式质量分解释为概率。
 */
#include "Cooperative.h"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace vision;
void check(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
int main(){try{
 VehicleObservation a,b;a.pose={0,0,0,true};b.pose={1,0,0,true};
 a.stampNs=b.stampNs=1000000000;a.confidence=b.confidence=.8;
 RangeObservation r;r.stampNs=a.stampNs;r.distanceM=1.2;r.sigmaM=.03;r.confidence=.9;
 auto out=constrainDistance(a,b,r);
 check(out.applied&&out.first.x<0&&out.second.x>1,"测距变长应向两侧修正");
 check(std::abs(out.first.x+out.second.x-1)<1e-10,"等权时中心应保持");
 check(out.first.y==0&&out.second.y==0&&out.first.yaw==a.pose.yaw,"不得伪造横向及航向信息");
 auto weak=r;weak.confidence=.01;auto w=constrainDistance(a,b,weak);
 check(w.applied&&std::abs(w.first.x)<std::abs(out.first.x),"低置信度测距应弱修正");
 r.distanceM=1.1;b.confidence=.1;auto uneven=constrainDistance(a,b,r);
 check(uneven.applied&&std::abs(uneven.first.x)<std::abs(uneven.second.x-1),"低质量视觉承担更多修正");b.confidence=.8;
 r.distanceM=3;check(constrainDistance(a,b,r).status=="range_outlier","离群距离应拒绝");r.distanceM=1;
 r.stampNs+=200000000;check(constrainDistance(a,b,r).status=="time_skew","异步结果应拒绝");r.stampNs=a.stampNs;
 r.confidence=0;check(!constrainDistance(a,b,r).applied,"零质量不应融合");r.confidence=.5;
 b.pose.valid=false;check(!constrainDistance(a,b,r).applied,"一车失踪不能单靠距离恢复");b.pose.valid=true;
 a.rangeOffset={.2,0,0};r.distanceM=.8;out=constrainDistance(a,b,r);
 check(out.applied&&std::abs(out.residualM)<1e-9&&std::abs(out.first.x)<1e-9,"应使用天线位置而非光心");
 a.rangeOffset={0,0,0};b.cameraHeightM=.8;r.distanceM=std::sqrt(1+.6*.6);
 out=constrainDistance(a,b,r);check(out.applied&&std::abs(out.first.x)<1e-9,"斜距应考虑高度差");
 r.slant=false;r.distanceM=1;check(std::abs(constrainDistance(a,b,r).residualM)<1e-9,"水平距离忽略高度差");
 b.pose=a.pose;check(!constrainDistance(a,b,r).applied,"重合位置无法确定连线方向");
 std::cout<<"cooperative PASS\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
