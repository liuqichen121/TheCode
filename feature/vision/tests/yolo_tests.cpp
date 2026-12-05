/** YOLO后处理回归：已知输出张量验证补边还原、逐类NMS、格式拒绝和非法候选过滤。
 * 无需模型/网络下载；另可传ONNX路径与类别文件进行真实网络加载与空图前向检查。 */
#include "TargetDetector.h"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace vision;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
int main(int argc,char** argv){try{
    DetectorConfig cfg; cfg.confidenceThreshold=.35; cfg.nmsThreshold=.45;
    int shape[]={1,6,4}; cv::Mat tensor(3,shape,CV_32F,cv::Scalar(0));
    const float rows[4][6]={{320,320,100,100,.9f,.1f},{321,320,100,100,.8f,.1f},
                            {320,320,100,100,.1f,.85f},{320,320,100,100,.1f,.1f}};
    for(int n=0;n<4;++n)for(int c=0;c<6;++c)tensor.ptr<float>()[c*4+n]=rows[n][c];
    auto result=YoloTargetDetector::decode(tensor,{"bear","rabbit"},cfg,{1280,720},{640,360},{0,140});
    check(result.size()==2,"同类重叠框应抑制，异类框应保留");
    check(result[0].label=="bear" && result[1].label=="rabbit","类别索引与置信度顺序");
    check(std::abs(result[0].center.x-640)<.01 && std::abs(result[0].center.y-360)<.01,"补边必须去除并还原原图");
    check(std::abs(result[0].box.width-200)<.01,"尺度必须还原");
    int otherShape[]={1,4,6};cv::Mat other(3,otherShape,CV_32F);
    for(int n=0;n<4;++n)for(int c=0;c<6;++c)other.ptr<float>()[n*6+c]=rows[n][c];
    check(YoloTargetDetector::decode(other,{"bear","rabbit"},cfg,{1280,720},{640,360},{0,140}).size()==2,"两种布局应等价");
    bool rejected=false;try{YoloTargetDetector::decode(tensor,{"wrong"},cfg,{1280,720},{640,360},{0,140});}catch(...){rejected=true;}
    check(rejected,"错误类别数必须拒绝");
    tensor.setTo(0);check(YoloTargetDetector::decode(tensor,{"a","b"},cfg,{1280,720},{640,360},{0,140}).empty(),"空候选应正常返回空列表");
    if(argc==3){VisionConfig v=defaultVisionConfig();v.detector.model=argv[1];v.detector.classesFile=argv[2];
        YoloTargetDetector y;std::string err;check(y.configure(v,err),err.c_str());
        std::vector<TargetDetection> d;check(y.detect(cv::Mat(720,1280,CV_8UC3,cv::Scalar(114,114,114)),d),"实际ONNX前向失败");
        std::cout<<"ONNX forward PASS, detections="<<d.size()<<'\n';}
    std::cout<<"yolo PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
