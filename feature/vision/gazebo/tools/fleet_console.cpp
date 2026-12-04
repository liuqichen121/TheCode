/**
 * Gazebo双车摆位/相机光心调试面板与可重复协同测试（仅仿真，不参与视觉算法）。
 * 输入：fleet配置、Gazebo世界位姿、视觉JSONL；输出：精确摆位/速度命令、仅GUI可见的光心标记。
 * GUI分别显示两车真实光心xyz与视觉估计，提供数字摆位和按住移动按钮。
 * --test模式依次摆放两车，向既有UDP接口发送明确标为测试的模拟测距，验证两车定位误差及协同输出。
 * 真值仅用于显示、生成仿真测距和评估；不会作为视觉先验。测试结束发送停车命令。
 */
#include "VisionConfig.h"
#include <gz/transport/Node.hh>
#include <gz/msgs/pose_v.pb.h>
#include <gz/msgs/boolean.pb.h>
#include <gz/msgs/marker.pb.h>
#include <gz/msgs/twist.pb.h>
#include <gz/math/Pose3.hh>
#include <QApplication>
#include <QWidget>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QDoubleSpinBox>
#include <QTimer>
#include <QTextEdit>
#include <QProcess>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <array>
#include <mutex>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <thread>
#include <chrono>
#include <cmath>

namespace {
using Steady=std::chrono::steady_clock;
const std::array<std::string,2> names{"vision_car","vision_slave"};
const std::array<std::string,2> ids{"master","slave"};
bool boolean(const cv::FileNode& n){return n.isString()?static_cast<std::string>(n)=="true":static_cast<int>(n)!=0;}
int64_t visualTimestamp(const std::string& line){
    // OpenCV FileStorage的JSON整数节点可能截断为32位；直接解析原始十进制纳秒。
    auto at=line.find("\"stamp_ns\":");if(at==std::string::npos)return -1;at+=11;
    while(at<line.size()&&(line[at]==' '||line[at]=='\"'))++at;
    return std::stoll(line.substr(at));
}
struct View {bool truth=false,valid=false;gz::math::Pose3d body;double x=0,y=0,yaw=0,conf=0;int inliers=0;int64_t stamp=-1,visualStamp=-1;};
class Bridge {
    std::mutex mutex;
    std::array<View,2> state;
    std::ifstream results;
    std::string resultPath;
    std::streamoff offset=0;
public:
    gz::transport::Node node;
    std::array<gz::transport::Node::Publisher,2> commands;
    gz::math::Vector3d mount{.15,0,.06};
    double pitch=65;
    bool coop=false;int64_t coopStamp=-1;
    int port=15150;
    explicit Bridge(const std::string& config){
        cv::FileStorage f(config,cv::FileStorage::READ);
        if(!f.isOpened())throw std::runtime_error("无法打开fleet配置");
        resultPath=static_cast<std::string>(f["outputFile"]);
        port=static_cast<int>(f["rangeUdp"]["port"]);
        auto sim=f["simulation"];
        if(!sim.empty()){auto a=sim["cameraOffset"];if(a.size()!=3)throw std::runtime_error("simulation.cameraOffset需3项");
            mount.Set(static_cast<double>(a[0]),static_cast<double>(a[1]),static_cast<double>(a[2]));
            pitch=static_cast<double>(sim["cameraPitchDeg"]);}
        for(int i=0;i<2;++i)commands[i]=node.Advertise<gz::msgs::Twist>("/model/"+names[i]+"/cmd_vel");
        std::function<void(const gz::msgs::Pose_V&)> callback=[this](const auto& msg){
            std::lock_guard<std::mutex> lock(mutex);
            for(const auto& p:msg.pose())for(int i=0;i<2;++i)if(p.name()==names[i]){
                const auto& v=p.position();const auto& q=p.orientation();
                state[i].body=gz::math::Pose3d({v.x(),v.y(),v.z()},{q.w(),q.x(),q.y(),q.z()});state[i].truth=true;
                state[i].stamp=msg.header().stamp().sec()*1000000000LL+msg.header().stamp().nsec();
            }};
        if(!node.Subscribe("/world/vision_arena/dynamic_pose/info",callback))throw std::runtime_error("世界位姿订阅失败");
    }
    ~Bridge(){node.Unsubscribe("/world/vision_arena/dynamic_pose/info");stop();}
    std::array<View,2> snapshot(){std::lock_guard<std::mutex> lock(mutex);return state;}
    gz::math::Vector3d camera(const View& v)const{return v.body.Pos()+v.body.Rot().RotateVector(mount);}
    void drive(int i,double speed,double turn){gz::msgs::Twist m;m.mutable_linear()->set_x(speed);m.mutable_angular()->set_z(turn);commands[i].Publish(m);}
    void stop(){for(int i=0;i<2;++i)drive(i,0,0);}
    bool place(int i,double x,double y,double degrees){drive(i,0,0);gz::msgs::Pose p;p.set_name(names[i]);
        p.mutable_position()->set_x(x);p.mutable_position()->set_y(y);p.mutable_position()->set_z(.041);
        const double a=vision::deg2rad(degrees)*.5;p.mutable_orientation()->set_z(std::sin(a));p.mutable_orientation()->set_w(std::cos(a));
        gz::msgs::Boolean reply;bool ok=false;
        return node.Request("/world/vision_arena/set_pose",p,2000,reply,ok)&&ok&&reply.data();}
    void readResults(){
        // 跟随追加文件；fleet重启截断文件时从新文件开头读取。读取发生在GUI/测试主线程。
        std::ifstream file(resultPath,std::ios::binary|std::ios::ate);if(!file)return;
        if(file.tellg()<offset)offset=0;file.seekg(offset);std::string line;
        while(std::getline(file,line)){
            auto at=file.tellg();if(at<0)break;offset=at;
            try{cv::FileStorage j(line,cv::FileStorage::READ|cv::FileStorage::MEMORY|cv::FileStorage::FORMAT_JSON);auto r=j.root();
                auto type=static_cast<std::string>(r["type"]);
                if(type=="cooperative_pose"){coop=boolean(r["applied"]);coopStamp=std::stoll(static_cast<std::string>(r["range_stamp_ns"]));continue;}
                if(type!="pose")continue;auto id=static_cast<std::string>(r["vehicle_id"]);
                std::lock_guard<std::mutex> lock(mutex);for(int i=0;i<2;++i)if(id==ids[i]){
                    auto& v=state[i];v.valid=boolean(r["valid"]);v.visualStamp=visualTimestamp(line);
                    if(v.valid){v.x=static_cast<double>(r["x"]);v.y=static_cast<double>(r["y"]);v.yaw=static_cast<double>(r["yaw_deg"]);v.conf=static_cast<double>(r["confidence"]);v.inliers=static_cast<int>(r["inliers"]);}
                }
            }catch(const std::exception&){} // 未完成/非结果行不影响现场控制
        }
    }
    void markers(){auto views=snapshot();for(int i=0;i<2;++i)if(views[i].truth){
        auto c=camera(views[i]);const auto direction=views[i].body.Rot().RotateVector(gz::math::Vector3d(std::cos(vision::deg2rad(pitch)),0,-std::sin(vision::deg2rad(pitch))));
        // Ogre2不支持TEXT marker；坐标文字放在Qt面板中，三维场景只显示光心球和光轴线。
        for(int kind=0;kind<2;++kind){gz::msgs::Marker m;m.set_ns("camera_actual");m.set_id(10*i+kind);m.set_action(gz::msgs::Marker::ADD_MODIFY);m.set_visibility(gz::msgs::Marker::GUI);
            auto* color=m.mutable_material()->mutable_diffuse();color->set_r(i==0?1:.1);color->set_g(i==0?.25:1);color->set_b(.2);color->set_a(1);
            *m.mutable_material()->mutable_ambient()=*color;
            if(kind==0){m.set_type(gz::msgs::Marker::SPHERE);m.mutable_pose()->mutable_position()->set_x(c.X());m.mutable_pose()->mutable_position()->set_y(c.Y());m.mutable_pose()->mutable_position()->set_z(c.Z());m.mutable_scale()->set_x(.018);m.mutable_scale()->set_y(.018);m.mutable_scale()->set_z(.018);}
            if(kind==1){m.set_type(gz::msgs::Marker::LINE_LIST);for(auto p:{c,c+direction*.18}){auto* point=m.add_point();point->set_x(p.X());point->set_y(p.Y());point->set_z(p.Z());}}
            m.mutable_pose()->mutable_orientation()->set_w(1);node.Request("/marker",m);
        }
    }}
};

int cooperativeTest(Bridge& b){
    int sock=socket(AF_INET,SOCK_DGRAM|SOCK_CLOEXEC,0);if(sock<0)throw std::runtime_error("创建模拟测距socket失败");
    struct Close{int fd;~Close(){close(fd);}} closeSocket{sock};
    sockaddr_in dest{};dest.sin_family=AF_INET;dest.sin_port=htons(b.port);inet_pton(AF_INET,"127.0.0.1",&dest.sin_addr);
    const std::array<std::array<double,6>,4> stages{{{{.4,.4,90,1.2,.4,90}},{{.55,.55,75,1.1,.55,105}},{{.65,.75,45,1.25,.75,135}},{{.8,1.,0,1.5,1.,180}}}};
    std::cout<<"[TEST] 模拟测距来自Gazebo真值，仅用于协同接口测试；不是实测UMB。"<<std::endl;
    for(size_t stage=0;stage<stages.size();++stage){auto p=stages[stage];b.stop();std::this_thread::sleep_for(std::chrono::milliseconds(150));
        if(!b.place(0,p[0],p[1],p[2])||!b.place(1,p[3],p[4],p[5]))throw std::runtime_error("测试摆位失败");
        auto start=Steady::now();int stable=0;int64_t previous=-1;bool passed=false;
        while(Steady::now()-start<std::chrono::seconds(8)){
            b.readResults();auto v=b.snapshot();if(v[0].truth&&v[1].truth){
                const auto stamp=std::min(v[0].stamp,v[1].stamp);
                double distance=(v[0].body.Pos()-v[1].body.Pos()).Length();
                if(stamp>previous){previous=stamp;std::ostringstream message;message<<"{\"from\":\"master\",\"to\":\"slave\",\"stamp_ns\":\""<<stamp<<"\",\"distance_m\":"<<distance<<",\"confidence\":0.9,\"sigma_m\":0.04}";
                    auto s=message.str();sendto(sock,s.data(),s.size(),0,reinterpret_cast<sockaddr*>(&dest),sizeof(dest));}
                bool good=Steady::now()-start>std::chrono::milliseconds(700);
                for(int i=0;i<2;++i){auto c=b.camera(v[i]);double error=std::hypot(v[i].x-c.X(),v[i].y-c.Y());
                    double yaw=std::abs(vision::wrapPi(vision::deg2rad(v[i].yaw)-v[i].body.Rot().Yaw()));
                    good=good&&v[i].valid&&std::abs(v[i].visualStamp-stamp)<200000000&&error<.04&&yaw<vision::deg2rad(4);}
                good=good&&b.coop&&std::abs(b.coopStamp-stamp)<300000000;
                stable=good?stable+1:0;if(stable>=3){passed=true;break;}
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        if(!passed){b.stop();throw std::runtime_error("协同场景"+std::to_string(stage+1)+"未通过（定位/同步/测距约束），请查看fleet日志");}
        std::cout<<"[TEST] stage "<<stage+1<<" PASS: 两车位置<4cm、朝向<4deg、协同约束有效"<<std::endl;
    }
    // 连续运动阶段：两车以4cm/s各前进约5cm，测试光流/全局切换及实时测距。
    const auto before=b.snapshot();auto start=Steady::now();int validPairs=0;int64_t previous=-1;
    b.drive(0,.04,0);b.drive(1,.04,0);
    while(Steady::now()-start<std::chrono::seconds(3)){
        if(Steady::now()-start>std::chrono::milliseconds(1200))b.stop();
        b.readResults();auto v=b.snapshot();auto stamp=std::min(v[0].stamp,v[1].stamp);
        if(stamp>previous){previous=stamp;std::ostringstream message;
            message<<"{\"from\":\"master\",\"to\":\"slave\",\"stamp_ns\":\""<<stamp<<"\",\"distance_m\":"<<(v[0].body.Pos()-v[1].body.Pos()).Length()<<",\"confidence\":0.9,\"sigma_m\":0.04}";
            auto s=message.str();sendto(sock,s.data(),s.size(),0,reinterpret_cast<sockaddr*>(&dest),sizeof(dest));}
        bool good=true;for(int i=0;i<2;++i){auto c=b.camera(v[i]);good=good&&v[i].valid&&
            std::abs(v[i].visualStamp-stamp)<200000000&&std::hypot(v[i].x-c.X(),v[i].y-c.Y())<.04&&
            std::abs(vision::wrapPi(vision::deg2rad(v[i].yaw)-v[i].body.Rot().Yaw()))<vision::deg2rad(4);}
        good=good&&b.coop&&std::abs(b.coopStamp-stamp)<300000000;
        if(good)++validPairs;std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    b.stop();auto after=b.snapshot();
    for(int i=0;i<2;++i){auto d=(after[i].body.Pos()-before[i].body.Pos()).Length();
        if(d<.025||d>.09)throw std::runtime_error("运动阶段物理位移不符合预期");}
    if(validPairs<10)throw std::runtime_error("运动阶段有效协同采样不足");
    std::cout<<"[TEST] stage 5 PASS: 连续低速运动，有效协同采样="<<validPairs<<std::endl;
    std::cout<<"COOPERATIVE TEST PASS (5/5)"<<std::endl;return 0;
}
} // namespace

int main(int argc,char** argv){
    try{
        if(argc>1&&std::string(argv[1])=="--selftest"){
            if(visualTimestamp("{\"stamp_ns\":526634000000}")!=526634000000LL||
               visualTimestamp("{\"stamp_ns\":\"1000000000000000000\"}")!=1000000000000000000LL)
                throw std::runtime_error("纳秒时间戳精度回归");
            std::cout<<"SIM CONSOLE SELFTEST PASS"<<std::endl;return 0;
        }
        const bool test=argc>1&&std::string(argv[1])=="--test";
        std::string config=argc>(test?2:1)?argv[test?2:1]:"config/fleet.json";
        if(test){Bridge b(config);std::this_thread::sleep_for(std::chrono::seconds(1));return cooperativeTest(b);}
        QApplication app(argc,argv);Bridge b(config);QWidget window;window.setWindowTitle("Gazebo 双车位置控制 / 实际光心（真值仅显示）");
        auto* layout=new QVBoxLayout(&window);layout->addWidget(new QLabel("数字摆位：底盘x/y/yaw；按住按钮移动、松开停车。光心标记仅GUI可见。"));
        std::array<QLabel*,2> actual,vision;std::array<std::array<QDoubleSpinBox*,3>,2> fields;
        for(int i=0;i<2;++i){auto* box=new QGroupBox(i==0?"MASTER 主车（橙色光心）":"SLAVE 从车（绿色光心）");auto* grid=new QGridLayout(box);
            actual[i]=new QLabel("等待Gazebo实际位姿…");vision[i]=new QLabel("等待视觉定位…");grid->addWidget(actual[i],0,0,1,5);grid->addWidget(vision[i],1,0,1,5);
            for(int j=0;j<3;++j){auto* field=new QDoubleSpinBox;field->setRange(j==2?-180:0,j==2?180:(j==0?3.2:2.4));field->setDecimals(j==2?1:3);field->setSingleStep(j==2?5:.05);field->setPrefix(j==0?"x=":j==1?"y=":"yaw=");field->setValue(j==0?(i==0?.4:1.2):j==1?.4:90);fields[i][j]=field;grid->addWidget(field,2,j);}
            auto* place=new QPushButton("应用位置");grid->addWidget(place,2,3,1,2);QObject::connect(place,&QPushButton::clicked,[&,i]{if(!b.place(i,fields[i][0]->value(),fields[i][1]->value(),fields[i][2]->value()))actual[i]->setText("摆位失败，请检查仿真/通信分组");});
            const std::array<QString,5> titles{"前进","后退","原地左转","原地右转","停车"};
            for(int k=0;k<5;++k){auto* button=new QPushButton(titles[k]);grid->addWidget(button,3,k);QObject::connect(button,&QPushButton::pressed,[&,i,k]{b.drive(i,k==0?.12:k==1?-.12:0,k==2?.5:k==3?-.5:0);});QObject::connect(button,&QPushButton::released,[&,i]{b.drive(i,0,0);});}
            layout->addWidget(box);
        }
        auto* testButton=new QPushButton("运行协同测试（自动摆位两车，注入模拟距离）");auto* log=new QTextEdit;log->setReadOnly(true);log->setMaximumHeight(130);layout->addWidget(testButton);layout->addWidget(log);
        QProcess testProcess;QObject::connect(testButton,&QPushButton::clicked,[&]{testButton->setEnabled(false);log->clear();testProcess.start(QCoreApplication::applicationFilePath(),{"--test",QString::fromStdString(config)});});
        QObject::connect(&testProcess,&QProcess::readyReadStandardOutput,[&]{log->append(QString::fromUtf8(testProcess.readAllStandardOutput()));});
        QObject::connect(&testProcess,&QProcess::readyReadStandardError,[&]{log->append(QString::fromUtf8(testProcess.readAllStandardError()));});
        QObject::connect(&testProcess,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),[&](int,QProcess::ExitStatus){testButton->setEnabled(true);});
        QTimer timer;QObject::connect(&timer,&QTimer::timeout,[&]{b.readResults();b.markers();auto views=b.snapshot();for(int i=0;i<2;++i){auto v=views[i];if(v.truth){auto c=b.camera(v);actual[i]->setText(QString("实际光心 x=%1 y=%2 z=%3 m | 底盘yaw=%4°").arg(c.X(),0,'f',3).arg(c.Y(),0,'f',3).arg(c.Z(),0,'f',3).arg(vision::rad2deg(v.body.Rot().Yaw()),0,'f',1));}
                vision[i]->setText(v.valid?QString("视觉 x=%1 y=%2 yaw=%3° | conf=%4 inliers=%5").arg(v.x,0,'f',3).arg(v.y,0,'f',3).arg(v.yaw,0,'f',1).arg(v.conf,0,'f',2).arg(v.inliers):"视觉定位无效（未沿用旧坐标）");}});timer.start(250);
        window.resize(680,550);window.show();
        if(argc==4&&std::string(argv[2])=="--capture")QTimer::singleShot(2000,[&]{window.grab().save(argv[3]);});
        int code=app.exec();if(testProcess.state()!=QProcess::NotRunning){testProcess.terminate();testProcess.waitForFinished(2000);}b.stop();return code;
    }catch(const std::exception& e){std::cerr<<"[SIM] "<<e.what()<<std::endl;return 1;}
}
