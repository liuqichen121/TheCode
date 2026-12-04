/**
 * 视觉模块的配置数据结构、默认值与加载/校验接口。
 * 【职责与使用流程】
 *   1. VisionConfig 聚合相机、定位、检测、输出、仿真等参数；gazebo 分组控制话题和等帧超时。
 *   2. 结构体成员初值描述单字段默认值；defaultVisionConfig 还会计算匹配分辨率的内参并填 HSV。
 *   3. loadVisionConfig 读取 JSON 并返回结构；命令行覆盖之后调用 validateVisionConfig 完成语义检查。
 *   4. 读取阶段对字段类型错误抛异常；warning 为可继续运行的提示；校验阶段以 bool/err 返回结果。
 *   5. 建议从本文件认识调参入口，再到对应 cpp 看参数用途；距离用米、周期用毫秒、面积用像素平方。
 * 【接口与实现】
 *   本文件声明共享类型和接口；具体算法见同名 cpp（Log 为头文件内实现）。
 */

#pragma once

#include <opencv2/core.hpp>

#include <string>
#include <vector>

#include "Geometry.h"

namespace vision {

/// 单条 HSV 门限（OpenCV 约定：H in [0,180], S/V in [0,255]）。
struct HsvRange {
    int hmin = 0;    ///< 色相区间下限；红色跨首尾时拆成两组范围
    int hmax = 180;  ///< 色相区间上限，S/V 上限由检测器固定为 255
    int smin = 0;    ///< 最低饱和度，调高可过滤偏灰区域
    int vmin = 0;    ///< 最低亮度，调高可过滤暗部但可能漏掉阴影中的目标
};

/// 相机配置。fx/fy/cx/cy 未标定时用分辨率与水平视场角估算。
struct CameraConfig {
    int index = 0;                 ///< 摄像头设备索引，如 0 对应默认相机
    int width = 1280;              ///< 处理图像宽度，必须与实际帧及内参对应
    int height = 720;              ///< 处理图像高度，不会自动缩放输入来凑尺寸
    int fps = 30;                  ///< 相机请求帧率；也是合成源的数据时间基准
    CameraIntrinsics intrinsics;  ///< 完整标定值优先于 HFOV 估算值
    bool useFile = false;          ///< runtime.source 为空时，决定选文件还是设备
    std::string file;              ///< 视频文件/流路径，相对路径按工作目录解释
    double hfovDeg = 100.0;  ///< 未提供标定内参时估算焦距
};

/// 定位模块配置。
struct LocalizerConfig {
    std::string backend = "floor_pattern";  ///< floor_pattern | aruco | none
    std::string mapImage;                   ///< 印刷背景图纸（灰度读取）
    double fieldWidthM = 3.2;               ///< 地图左右方向的实际长度，决定米/像素尺度
    double fieldHeightM = 2.4;              ///< 地图上下方向的实际长度，参与 y 方向翻转
    double cameraHeightM = 0.5;             ///< 标定值，用于几何校验
    double heightToleranceM = 0.14;         ///< 估计光心高度偏离安装高度的允许误差
    double searchRadiusM = -1.0;            ///< >0 时只在先验附近搜索（跟踪态兜底）
    int siftFeatures = 6000;                ///< 地图/查询图 SIFT 的期望最大特征数
    double queryScale = 1.0;                ///< 全局查询图缩放(0,1]；匹配点还原到原像素，光流保持原图
    double siftContrastThreshold = 0.04;    ///< 降低可保留云层等低对比纹理；过低会增加噪声特征
    int mapGridSize = 0;                    ///< 地图横向网格数；0沿用全图最强特征，>0分区分配特征预算
    double mapFeatureScale = 1.0;           ///< 初始化提特征前放大地图，改善低位近景尺度匹配；点坐标还原
    double ratio = 0.80;                    ///< 最近邻/次近邻距离比上限，小值筛选更严格
    double ransacPx = 3.0;                  ///< 全局单应内点的图像重投影距离门限（像素）
    int minInliers = 15;                    ///< 接受全局定位的最低一致点数
    int maxHypotheses = 6;                  ///< 整集+随机子集候选的最大尝试次数
    bool tracking = true;                  ///< 允许在全局校准之间使用 LK 光流
    int minTrackPoints = 12;                ///< 跟踪有效所需最少对应点
    int reseedPoints = 40;                  ///< 低于此数量时不再续用种子，下一帧重新恢复
    int periodMs = 200;                     ///< 全局重定位节流（光流跟踪不受限）
    int maxTrackAgeMs = 1000;               ///< 超过此时长未全局校准则停止跟踪输出
};

/// ArUco 备用后端配置：场地平面标签。
struct ArucoConfig {
    std::string dictionary = "DICT_4X4_50";
    double tagSizeM = 0.20;                 ///< 标签实际边长，不是图中像素边长
    /// 每个标签的场地坐标：id,x,y,yaw_deg（扁平常量数组，每 4 个一组）
    std::vector<double> layout;
};

/// 目标识别配置。
struct DetectorConfig {
    std::string backend = "color";  ///< color | template | yolo | none
    int periodMs = 100;                     ///< Pipeline 的检测调用间隔；0 每帧运行
    std::string label = "target";          ///< 统一输出标签，不是训练得到的类别集合
    double minAreaPx = 300.0;               ///< 最小面积：颜色看轮廓，模板看外接框，单位 px²
    double maxAreaPx = 200000.0;            ///< 最大面积，过滤大块背景误检
    /// 扁平 HSV 门限：hmin,hmax,smin,vmin 每 4 个一组
    std::vector<int> hsv;
    // YOLOv8/YOLO11 detect ONNX：固定 batch=1、无内置 NMS、FP32；不支持分割/姿态输出。
    std::string model;                      ///< ONNX 路径，相对工作目录
    std::string classesFile;                ///< UTF-8 每行一个类别，顺序须与训练 names 一致
    int inputSize = 640;                    ///< 正方形网络输入，须与导出 imgsz 一致
    double confidenceThreshold = 0.35;      ///< 保留候选的类别分数下限
    double nmsThreshold = 0.45;             ///< 同类别框的 IoU 抑制阈值
    std::string templateImage;              ///< 模板后端的参考图路径，需要明显纹理
    double templateMinInliers = 12;         ///< 模板单应所需最少内点，使用时转换成整数
};

/// 多帧目标账本：把检测结果投影到场地坐标并跨帧合并。
struct LedgerConfig {
    bool enabled = true;                    ///< 是否维护/发布场地对象；不影响二维检测
    double mergeRadiusM = 0.10;             ///< 同类观测关联到旧对象的最大场地距离
    int minVotes = 2;                       ///< 累计命中次数达到此值才发布 object
    double targetHeightM = 0.06;  ///< 目标中心离地高度，用于反投影
    int maxMissFrames = 30;                 ///< 超过此漏检更新次数后删除，非所有相机帧数
};

/// 结果发放。端口信息未定，默认只输出到 stdout，UDP 关闭。
struct PublisherConfig {
    bool toStdout = true;
    std::string file;
    std::string udpHost = "127.0.0.1";
    int udpPort = 0;  ///< 0 表示不启用 UDP
};

struct RuntimeConfig {
    int maxFrames = 0;  ///< 0 表示不限
    int verbose = 1;    ///< 日志上限：0 错误，1 加警告，2 加信息，3 加调试
    std::string dumpDir;
    std::string source;  ///< 覆盖相机配置：索引/路径/synthetic
    int dumpEveryN = 10;  ///< 标注图片保存间隔
};

/// 简易图像仿真参数；地图与场地尺寸仍由 localizer 配置管理。
struct SyntheticConfig {
    int seed = 7;                     ///< 固定地图种子，逐帧干扰在此基础上加帧号
    int mapWidthPx = 1600;  ///< 高度按场地宽高比推导
    int occluders = 1;                 ///< 每帧随机圆形遮挡数量，不代表三维障碍物
    double blurSigma = 1.0;            ///< 高斯模糊标准差（像素），0 关闭
    double noiseSigma = 2.0;           ///< 像素通道高斯噪声标准差，0 关闭
    double lightGradient = 0.3;        ///< 从图像顶到底的亮度衰减比例，0 无梯度
    double pitchDeg = 35.0;  ///< 相机向下俯视角；(0,90)，不支持垂直向下定义航向
    double speedMps = 0.2;             ///< 脚本沿矩形路线移动速度（米/秒），0 停在起点
    double routeMarginM = 0.4;  ///< 闭合矩形路线距场地边界的距离
    bool targetEnabled = true;         ///< 是否绘制椭圆目标代理
    cv::Point2d targetGround{1.2, 1.4};  ///< JSON 的 targetX/targetY，场地坐标（米）
    double targetRadiusM = 0.04;       ///< 用焦距/相机深度换算为画面椭圆半径
    double targetCenterHeightM = 0.06; ///< 合成目标中心高度；应与账本假设的高度相符
    cv::Scalar targetBgr{40, 60, 200};  ///< 通道顺序是蓝、绿、红，每个范围 0～255
};

/// Gazebo 输入：使用相机消息的仿真时间，不订阅世界真值作为定位输入。
struct GazeboConfig {
    std::string topic = "/vision_car/camera";  ///< gz.msgs.Image 图像话题
    int waitTimeoutMs = 30000;               ///< 等待下一张图的墙钟超时；0 无限等待（便于长时间暂停）
};

struct VisionConfig {
    CameraConfig camera;
    LocalizerConfig localizer;
    ArucoConfig aruco;
    DetectorConfig detector;
    LedgerConfig ledger;
    PublisherConfig publisher;
    RuntimeConfig runtime;
    SyntheticConfig synthetic;
    GazeboConfig gazebo;
};

/// 读取 JSON；缺失标定参数时设置 warning，文件或字段类型错误时抛出异常。
VisionConfig loadVisionConfig(const std::string& path, std::string& warning);
VisionConfig defaultVisionConfig();

/// 由分辨率和水平视场角估算内参（标定值缺失时的兜底）。
CameraIntrinsics estimateIntrinsics(int width, int height, double hfovDeg);

/// 检查数值范围与后端名称。错误配置不得静默进入实时流水线。
bool validateVisionConfig(const VisionConfig& cfg, std::string& err);

}  // namespace vision
