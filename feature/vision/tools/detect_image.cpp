/** 单张图片识别检查：读取视觉配置和BGR图片→配置选定检测器→推理→输出类别分数/原图框。
 * 用法：vision_detect 配置.json 原图.png 标注结果.png；不执行定位，不输出场地米制坐标。
 * 标注结果仅供检查，不可拿回训练作为原始数据。 */
#include "TargetDetector.h"
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <iostream>
#include <stdexcept>
int main(int argc,char** argv){try{
    if(argc!=4)throw std::runtime_error("用法: vision_detect 配置.json 原图.png 标注结果.png");
    std::string warning,err;auto cfg=vision::loadVisionConfig(argv[1],warning);
    if(!vision::validateVisionConfig(cfg,err))throw std::runtime_error(err);
    auto detector=vision::makeDetector(cfg.detector.backend);
    if(!detector->configure(cfg,err))throw std::runtime_error(err);
    cv::Mat image=cv::imread(argv[2]);std::vector<vision::TargetDetection> out;
    if(!detector->detect(image,out))throw std::runtime_error("图片读取或检测失败");
    for(const auto& d:out){std::cout<<d.label<<" "<<d.confidence<<" "<<d.box<<'\n';
        cv::rectangle(image,d.box,cv::Scalar(0,255,0),2);
        cv::putText(image,d.label+" "+std::to_string(d.confidence),
            {static_cast<int>(d.box.x),std::max(16,static_cast<int>(d.box.y)-4)},cv::FONT_HERSHEY_SIMPLEX,.5,cv::Scalar(0,255,0),1);}
    if(!cv::imwrite(argv[3],image))throw std::runtime_error("标注结果保存失败");
    std::cout<<"detections="<<out.size()<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
