/**
 * 主车集中处理双路图像：读取fleet JSON→分别装配FrameSource/Pipeline→两线程独立定位。
 * 输入：每车视觉配置、车辆ID、天线相对光心偏移；UDP接收外部UMB/UWB距离JSON。
 * 输出：所有原始pose/target/object消息带vehicle_id；cooperative_pose另给距离校正结果。
 * 测距与视觉时间戳必须同域；接收端检查数据时间差和墙钟超时，只消费一次同一组快照。
 * 不把仿真真值当测距，不修改原始光流状态；原始目标账本仍使用视觉坐标，不冒充融合目标。
 * OpenCV线程数全局设置一次；限制线程数并不等于硬性CPU配额。SIGINT/SIGTERM停止并等待线程。
 */
#include "Cooperative.h"
#include "Pipeline.h"
#include "Log.h"
#include <opencv2/core.hpp>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <atomic>
#include <chrono>
#include <csignal>
#include <fstream>
#include <iostream>
#include <mutex>
#include <thread>
#include <array>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <stdexcept>
#include <map>
#include <iomanip>

namespace vision { namespace {
using Clock=std::chrono::steady_clock;
volatile std::sig_atomic_t interrupted=0;
void onSignal(int){interrupted=1;}
void require(bool ok,const std::string& message){if(!ok)throw std::invalid_argument(message);}
std::string str(const cv::FileNode& n,const char* key,const std::string& fallback={}){
    auto v=n[key];if(v.empty())return fallback;require(v.isString(),std::string(key)+"必须是字符串");return static_cast<std::string>(v);
}
double num(const cv::FileNode& n,const char* key,double fallback){auto v=n[key];if(v.empty())return fallback;
    require(v.isInt()||v.isReal(),std::string(key)+"必须是数值");double x=static_cast<double>(v);
    require(std::isfinite(x),std::string(key)+"必须有限");return x;}
int integer(const cv::FileNode& n,const char* key,int fallback,int lo,int hi){double x=num(n,key,fallback);
    require(x>=lo&&x<=hi&&std::floor(x)==x,std::string(key)+"整数超出范围");return static_cast<int>(x);}
struct Socket {int fd=-1;~Socket(){if(fd>=0)::close(fd);}};
// 串行写结果，避免两个处理线程把JSON行交错。文件在主线程打开，生命周期覆盖所有工作线程。
class Output {
    std::mutex mutex;std::ofstream file;
    int summaryMs;
    std::map<std::string, Clock::time_point> lastPrinted;
public:
    explicit Output(const std::string& path, int period):summaryMs(period){if(!path.empty()){file.open(path);require(file.good(),"无法打开fleet输出文件");}}
    void write(const std::string& line){std::lock_guard<std::mutex> lock(mutex);
        if(file.is_open()){file<<line<<'\n';file.flush();}
        if(summaryMs==0){std::cout<<line<<std::endl;return;}
        // 文件保留完整JSONL，终端只按每车/协同分别节流，避免60Hz消息淹没定位属性。
        cv::FileStorage message(line, cv::FileStorage::READ|cv::FileStorage::MEMORY|cv::FileStorage::FORMAT_JSON);
        auto m=message.root();auto type=str(m,"type");
        if(type=="target"){
            auto vehicle=str(m,"vehicle_id"); auto label=str(m,"label");
            auto key=vehicle+":"+label; auto now=Clock::now();
            if(now-lastPrinted[key]>=std::chrono::milliseconds(summaryMs)){
                lastPrinted[key]=now; std::cout<<"["<<vehicle<<"] target="<<label
                    <<" score="<<num(m,"confidence",0)<<" pixel=("<<num(m,"u",0)<<","<<num(m,"v",0)<<")"<<std::endl;
            }return;
        }
        if(type!="pose"&&type!="cooperative_pose")return;
        auto id=type=="pose"?str(m,"vehicle_id"):"COOP";
        auto now=Clock::now();if(now-lastPrinted[id]<std::chrono::milliseconds(summaryMs))return;
        lastPrinted[id]=now;std::cout<<std::fixed<<std::setprecision(3)<<"["<<id<<"] ";
        if(type=="pose"){
            auto value=m["valid"];
            const bool ok=value.isString()?static_cast<std::string>(value)=="true":static_cast<int>(value)!=0;
            if(!ok)std::cout<<"定位无效（未沿用旧坐标）";
            else std::cout<<"x="<<num(m,"x",0)<<"m y="<<num(m,"y",0)<<"m yaw="<<num(m,"yaw_deg",0)
                <<"deg conf="<<num(m,"confidence",0)<<" inliers="<<static_cast<int>(num(m,"inliers",0))
                <<" latency="<<num(m,"latency_ms",0)<<"ms";
        }else {auto status=str(m,"status");std::cout<<"status="<<status<<" range="<<num(m,"distance_m",0)<<"m residual="<<num(m,"residual_m",0)<<"m";
            if(status=="stale_input")std::cout<<" （测距或视觉已过期，等待新数据）";}
        std::cout<<std::endl;
    }
};
struct TaggedSink final:IResultSink {
    Output& output;std::string id;
    TaggedSink(Output& out,std::string vehicle):output(out),id(std::move(vehicle)){}
    bool open(std::string&)override{return true;}
    std::string describe()const override{return "fleet:"+id;}
    void publish(const std::string& line)override{
        if(!line.empty()&&line.front()=='{')output.write("{\"vehicle_id\":\""+id+"\","+line.substr(1));
    }
};
struct Vehicle {
    std::string id;VisionConfig cfg;std::unique_ptr<FrameSource> source;
    Pipeline pipeline;std::unique_ptr<TaggedSink> sink;VehicleObservation latest;
    Clock::time_point received{};uint64_t sequence=0;std::atomic<bool> done{false};
};
int64_t timestamp(const cv::FileNode& n){
    // 纳秒时间戳用十进制字符串，避免JSON浮点数在长运行时丢失整数精度。
    auto s=str(n,"stamp_ns");require(!s.empty()&&s.size()<=19&&
        std::all_of(s.begin(),s.end(),[](unsigned char c){return std::isdigit(c);}),"stamp_ns需要十进制纳秒字符串");
    size_t used=0;auto value=std::stoll(s,&used);require(used==s.size()&&value>=0,"stamp_ns无效");return value;
}
} // namespace

int runFleet(int argc,char** argv){
    require(argc>=2,"用法: vision_node --fleet config/fleet.json [--max-frames N]");
    int maxFrames=0;
    require(argc==2||argc==4,"fleet仅接受配置路径和可选--max-frames N");
    if(argc==4){require(std::string(argv[2])=="--max-frames","未知fleet选项");
        std::string s=argv[3];require(!s.empty()&&std::all_of(s.begin(),s.end(),[](unsigned char c){return std::isdigit(c);}),"帧数必须非负整数");
        auto value=std::stoll(s);require(value<=1000000000,"帧数过大");maxFrames=static_cast<int>(value);}
    cv::FileStorage storage(argv[1],cv::FileStorage::READ);require(storage.isOpened(),"无法打开fleet配置");
    auto root=storage.root();auto list=root["vehicles"];
    require(list.isSeq()&&list.size()==2,"当前fleet要求恰好两辆车");
    cv::setNumThreads(integer(root,"opencvThreads",3,1,64));
    const int staleMs=integer(root,"staleMs",500,10,10000);
    CooperativeOptions options;auto constraints=root["constraint"];
    options.maxSkewMs=integer(constraints,"maxSkewMs",150,0,10000);
    options.visualSigmaM=num(constraints,"visualSigmaM",.03);
    options.maxResidualM=num(constraints,"maxResidualM",.5);
    options.maxCorrectionM=num(constraints,"maxCorrectionM",.15);
    require(options.visualSigmaM>0&&options.maxResidualM>0&&options.maxCorrectionM>0,"constraint尺度必须为正");
    Output output(str(root,"outputFile"),integer(root,"terminalSummaryMs",0,0,10000));std::array<Vehicle,2> cars;
    for(int i=0;i<2;++i){auto node=list[i];auto& car=cars[i];car.id=str(node,"id");
        require(!car.id.empty()&&std::all_of(car.id.begin(),car.id.end(),[](unsigned char c){return std::isalnum(c)||c=='_'||c=='-';}),"车辆ID仅允许字母数字下划线及连字符");
        std::string warning,error;car.cfg=loadVisionConfig(str(node,"config"),warning);
        require(validateVisionConfig(car.cfg,error),error);
        // 有界等待确保暂停/断流时主循环仍可响应退出；真实网络视频取流需设备后端支持超时。
        car.cfg.gazebo.waitTimeoutMs=1000;
        car.latest.cameraHeightM=car.cfg.localizer.cameraHeightM;
        auto offset=node["rangeOffset"];
        if(!offset.empty()){require(offset.isSeq()&&offset.size()==3,"rangeOffset需[x,y,z]三项");
            for(int j=0;j<3;++j){require(offset[j].isInt()||offset[j].isReal(),"rangeOffset必须数值");
                car.latest.rangeOffset[j]=static_cast<double>(offset[j]);}
            require(cv::checkRange(cv::Mat(car.latest.rangeOffset)),"rangeOffset必须有限");}
        car.source=FrameSource::create(car.cfg,error);require(car.source!=nullptr,error);
        require(car.pipeline.init(car.cfg,error),error);
        car.sink=std::make_unique<TaggedSink>(output,car.id);car.pipeline.setMapSink(car.sink.get());
    }
    require(cars[0].id!=cars[1].id,"车辆ID不能重复");
    require(cars[0].cfg.localizer.mapImage==cars[1].cfg.localizer.mapImage&&
        cars[0].cfg.localizer.fieldWidthM==cars[1].cfg.localizer.fieldWidthM&&
        cars[0].cfg.localizer.fieldHeightM==cars[1].cfg.localizer.fieldHeightM,"两车必须使用相同地图路径及场地尺寸");
    auto udp=root["rangeUdp"];Socket receiver;const int port=integer(udp,"port",15150,0,65535);
    if(port){receiver.fd=::socket(AF_INET,SOCK_DGRAM|SOCK_NONBLOCK|SOCK_CLOEXEC,0);require(receiver.fd>=0,"创建测距UDP失败");
        sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_port=htons(port);
        require(inet_pton(AF_INET,str(udp,"bind","127.0.0.1").c_str(),&addr.sin_addr)==1,"rangeUdp.bind需要IPv4地址");
        require(::bind(receiver.fd,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))==0,"测距UDP端口绑定失败");}
    std::atomic<bool> stop{false},failed{false};std::mutex state;std::vector<std::thread> workers;
    interrupted=0;auto oldInt=std::signal(SIGINT,onSignal),oldTerm=std::signal(SIGTERM,onSignal);
    auto finish=[&]{stop=true;for(auto& t:workers)if(t.joinable())t.join();
        std::signal(SIGINT,oldInt);std::signal(SIGTERM,oldTerm);};
    try{
        for(auto& car:cars){Vehicle* vehicle=&car;workers.emplace_back([&,vehicle]{auto& v=*vehicle;
            try{int count=0;while(!stop&&!interrupted){Frame frame;
                try{if(!v.source->read(frame))break;}
                catch(const std::exception& e){if(v.cfg.runtime.source=="gazebo"&&std::string(e.what()).find("等待 Gazebo 相机超时")!=std::string::npos)continue;throw;}
                PipelineOutput out;v.pipeline.processFrame(frame,out);
                {std::lock_guard<std::mutex> lock(state);v.latest.pose=out.hasPose?out.pose.pose:Pose2D{};
                    v.latest.stampNs=frame.stampNs;v.latest.confidence=out.hasPose?out.pose.confidence:0;
                    v.received=Clock::now();++v.sequence;}
                if(maxFrames>0&&++count>=maxFrames)break;
            }}catch(const std::exception& e){VLOG_ERROR("fleet","%s: %s",v.id.c_str(),e.what());failed=true;stop=true;}
            v.done=true;
        });}
        RangeObservation range;Clock::time_point receivedRange{};bool hasRange=false;
        int64_t lastRangeStamp=-1;uint64_t rangeSequence=0;std::array<uint64_t,3> consumed{};
        unsigned badPackets=0;
        bool reportedStale=false;
        std::array<int64_t,2> previousStamps{{-1,-1}};
        while(!stop&&!interrupted){
            if(receiver.fd>=0){for(int k=0;k<32;++k){char packet[4096];auto n=recv(receiver.fd,packet,sizeof(packet),MSG_TRUNC);
                if(n<0)break;
                try{require(n>0&&n<static_cast<ssize_t>(sizeof(packet)),"测距消息过长或为空");
                    cv::FileStorage msg(std::string(packet,n),cv::FileStorage::READ|cv::FileStorage::MEMORY|cv::FileStorage::FORMAT_JSON);
                    auto m=msg.root();auto from=str(m,"from"),to=str(m,"to");
                    require((from==cars[0].id&&to==cars[1].id)||(from==cars[1].id&&to==cars[0].id),"测距车辆ID不匹配");
                    RangeObservation r;r.stampNs=timestamp(m);r.distanceM=num(m,"distance_m",-1);
                    r.confidence=num(m,"confidence",.5);r.sigmaM=num(m,"sigma_m",.1);
                    auto kind=str(m,"kind","slant");require(kind=="slant"||kind=="horizontal","kind需要slant或horizontal");r.slant=kind=="slant";
                    require(r.distanceM>0&&r.sigmaM>0&&r.confidence>=0&&r.confidence<=1,"测距数值超出范围");
                    require(r.stampNs>lastRangeStamp,"过期或乱序测距");
                    range=r;lastRangeStamp=r.stampNs;hasRange=true;receivedRange=Clock::now();++rangeSequence;
                }catch(const std::exception& e){if(++badPackets%30==1)VLOG_WARN("range","丢弃消息: %s",e.what());}
            }}
            std::array<VehicleObservation,2> observations;std::array<Clock::time_point,2> arrivals;std::array<uint64_t,3> versions;
            {std::lock_guard<std::mutex> lock(state);for(int i=0;i<2;++i){observations[i]=cars[i].latest;arrivals[i]=cars[i].received;versions[i]=cars[i].sequence;}}
            versions[2]=rangeSequence;
            // 仿真reset/视频回放回卷后允许新的低时间戳，旧测距不得跨时间段使用。
            for(int i=0;i<2;++i){
                if(observations[i].stampNs>=0&&observations[i].stampNs<previousStamps[i]){
                    hasRange=false;lastRangeStamp=-1;consumed={};
                }
                previousStamps[i]=observations[i].stampNs;
            }
            auto now=Clock::now();
            const bool expired=now-receivedRange>std::chrono::milliseconds(staleMs)||
                now-arrivals[0]>std::chrono::milliseconds(staleMs)||now-arrivals[1]>std::chrono::milliseconds(staleMs);
            if(hasRange&&versions[0]&&versions[1]&&(versions!=consumed||(expired&&!reportedStale))){
                consumed=versions;reportedStale=expired;
                auto result=constrainDistance(observations[0],observations[1],range,options);
                if(expired){
                    result.applied=false;result.status="stale_input";result.first=observations[0].pose;result.second=observations[1].pose;}
                // 两车都有效且约束通过才输出校正坐标；其余情况只发诊断，不伪造位姿。
                std::string line="{\"type\":\"cooperative_pose\",\"applied\":"+std::string(result.applied?"true":"false")+
                    ",\"status\":\""+result.status+"\",\"range_stamp_ns\":\""+std::to_string(range.stampNs)+
                    "\",\"distance_m\":"+std::to_string(range.distanceM)+
                    ",\"range_confidence\":"+std::to_string(range.confidence)+
                    ",\"range_sigma_m\":"+std::to_string(range.sigmaM)+
                    ",\"predicted_m\":"+std::to_string(result.predictedM)+
                    ",\"residual_m\":"+std::to_string(result.residualM);
                if(result.applied){line+=",\"vehicles\":[";
                    for(int i=0;i<2;++i){auto p=i==0?result.first:result.second;if(i)line+=",";
                        line+="{\"vehicle_id\":\""+cars[i].id+"\",\"stamp_ns\":\""+std::to_string(observations[i].stampNs)+
                            "\",\"x\":"+std::to_string(p.x)+",\"y\":"+std::to_string(p.y)+",\"yaw_deg\":"+std::to_string(rad2deg(p.yaw))+"}";}line+="]";}
                output.write(line+"}");
            }
            if(cars[0].done&&cars[1].done)break;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }catch(...){finish();throw;}
    finish();return failed?1:0;
}
} // namespace vision
