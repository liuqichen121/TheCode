/**
 * 采集训练用原始相机图片，不运行定位/识别，不添加框、文字或仿真真值。
 * 输入：视觉配置路径、输出目录、图片数、采集间隔ms（使用图像采集时间戳）。
 * 步骤：校验配置→创建现有FrameSource→读取最新帧→按间隔保存PNG。
 * 输出：带时间戳和序号的原始BGR图片；每个拍摄场次使用新的输出目录。
 * 支持Gazebo、真实相机及已有视频，源选择沿用runtime.source/camera配置。
 */
#include "FrameSource.h"
#include "VisionConfig.h"
#include <opencv2/imgcodecs.hpp>
#include <filesystem>
#include <iostream>
#include <stdexcept>
int main(int argc,char** argv){try{
    if(argc!=5)throw std::runtime_error("用法: vision_capture 配置.json 新输出目录 图片数 间隔ms");
    int count=std::stoi(argv[3]), interval=std::stoi(argv[4]);
    if(count<=0||interval<=0)throw std::runtime_error("图片数和间隔必须为正整数");
    if(std::filesystem::exists(argv[2]))throw std::runtime_error("输出目录已存在，请为新场次使用新目录，防止覆盖");
    std::string warning,err;auto cfg=vision::loadVisionConfig(argv[1],warning);
    if(!vision::validateVisionConfig(cfg,err))throw std::runtime_error(err);
    auto source=vision::FrameSource::create(cfg,err);
    if(!source)throw std::runtime_error(err);
    std::filesystem::create_directories(argv[2]);
    int saved=0;int64_t last=-1;vision::Frame frame;
    while(saved<count && source->read(frame)){
        if(last>=0 && frame.stampNs>=last && frame.stampNs-last<static_cast<int64_t>(interval)*1000000LL)continue;
        last=frame.stampNs;
        auto file=std::string(argv[2])+"/frame_"+std::to_string(saved)+"_"+std::to_string(last)+".png";
        if(!cv::imwrite(file,frame.bgr))throw std::runtime_error("保存失败: "+file);
        std::cout<<++saved<<"/"<<count<<" "<<file<<std::endl;
    }
    return saved==count?0:1;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
