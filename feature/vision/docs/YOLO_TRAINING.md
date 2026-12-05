# 两车目标识别：采集、训练与部署

## 1. 现在已经接入了什么

- 两车光心仍为离地 **10 cm**；相机由向下65°改为**向下35°**，水平视场角120°、1280×720不变。
- 垂直视场角约88.5°，画面顶部约朝水平线上方9.3°，底部约朝下79.3°。可看前方玩偶及近处地面，但这不等于360°可见，也不保证任何距离的目标都有足够像素。
- 上述计算基于仿真针孔模型；真实120°广角镜头必须标定畸变及内参，HFOV不能代替标定。
- [两车配置](../gazebo/vision.json)默认启用YOLOv8n COCO示例ONNX。它只用于跑通网络，**没有训练比赛玩偶**；红色椭球代理不属于COCO类别，未检出是正常结果。
- [YOLO后端](../cpp/YoloDetector.cpp)：BGR→保持比例缩放+灰色补边→RGB/255→OpenCV DNN CPU推理→按类别NMS→还原像素框。
- 每车独立网络和检测周期200ms；单车和双车共用[检测接口](../h/TargetDetector.h)。当前是CPU推理，未启用i.MX95 NPU，实际帧率需单独测量。
- 当前mapFeatureScale由2改为1以适配新透视尺度。带YOLO的协同测试静态场景1～3通过，第4组从车定位不稳定，运动阶段未执行；尚未全场验收通过。
- SIFT地面定位继续运行。YOLO识别类别/框，不直接给小车全局位置。相机仰得更高会改变地面特征分布，需要重新检查定位覆盖率。

在视觉项目目录运行：

```bash
cd /home/liuqichen121/TheCode/feature/vision
./tools/fetch_yolo_model.sh
VISION_CPUSET=0-2 ./gazebo/demo.sh
```

Gazebo两路图像显示原始传感器画面，不自动叠YOLO框。终端出现`target=类别 score=分数 pixel=(u,v)`表示检出；完整`target` JSON还含`box:[x,y,width,height]`，记录于`build-gazebo/fleet-results.jsonl`。
单张图可用`./gazebo/gz.sh --exec ./build-gazebo/vision_detect gazebo/vision.json 原图.png 标注结果.png`检查导出模型。单车可用`./gazebo/gz.sh --exec ./build-gazebo/vision_node --config gazebo/vision.json --max-frames 60 --dump build-gazebo/yolo-preview`保存带框图片；不要同时占用同一套联调输出做混淆的比较。

## 2. 先决定“识别哪一种”

如果只需判断“有玩偶”，所有实物标成一个`doll`类别即可。如果比赛要求区分熊、兔、鸭，就分别设`bear/rabbit/duck`。如果要求区分两只外观不同的熊，则需要不同类别，并保证相机确实能看清区分特征。外观相同的两件实物通常不能靠单帧类别识别区分身份。

[示例数据配置](../training/dolls.yaml)和[示例类别文件](../models/dolls.names)目前仅放了bear/rabbit/duck占位，**不是最终比赛类别**。类别确定后两者同步修改，从0连续编号。

## 3. 怎么拍数据

1. 尽量用最终安装的相机，在10cm高、35°向下的角度采集。主车、从车都要有数据；更换镜头或安装角度后补拍。
2. 每类先收集约300～1000张有变化的图片作为起步建议，不是准确率保证。覆盖远近、左右边缘、正侧背面、遮挡、多个目标、运动模糊、不同照明和背景位置。
3. 必须拍大量**无实物玩偶的场地图**作为负样本，尤其是地图中印刷的动物、船、鸟等。负样本不要给地图动物框上玩偶标签，否则训练目标会自相矛盾。
4. 同时拍“玩偶放在地图动物附近”的难例。单纯增加负样本未必能完全分清二维图案与三维实物；要通过独立测试确认。如果仍混淆，可补充不同时刻/视角数据，必要时增加分割或多帧几何检验。
5. 从视频抽帧时不用每帧都取；每秒1～3张可作为起点，根据车速调整。保留原始图像，**不要用已经画过框或定位文字的图片训练**。
6. 仿真红色椭球不能代表真实玩偶外观。可以用于流程演示；最终训练/验证需要真实玩偶。

已增加[原图采集工具](../tools/capture_dataset.cpp)，不画框、不写定位文字。打开仿真后，另一个终端执行：

```bash
# 每500ms保存一张，共200张；为每个场次使用不存在的新目录。
./gazebo/gz.sh --exec ./build-gazebo/vision_capture gazebo/vision.json datasets/session_master_001 200 500
./gazebo/gz.sh --exec ./build-gazebo/vision_capture gazebo/slave.json datasets/session_slave_001 200 500
```

真实相机将配置的runtime.source改为设备索引字符串，例如"0"，并填入真实标定内参；也可将runtime.source置空，使用camera.index。工具保存原图，不会把相机姿态真值混入训练。单车程序的`--record`保存的是结果JSONL，不是相机视频。如果已有视频，也可手工抽帧：

```bash
mkdir -p datasets/capture
ffmpeg -i capture.mp4 -vf fps=2 datasets/capture/frame_%06d.jpg
```

拍摄时给不同场次/相机加不同文件名前缀，避免覆盖。

## 4. 怎么标注与划分

使用支持导出“YOLO Detection”格式的标注工具（例如本机已有的CVAT/Label Studio）。对**实际摆放的玩偶**画紧贴可见轮廓的矩形框，标正确类别；同图所有目标都要标，不能只标最明显的一个。遮挡和截断标注保持一致。空场地图片保留，并给同名空标签文件。

目录结构：

```text
datasets/dolls/
  images/train/       # 训练图片
  images/val/         # 调参验证图片
  images/test/        # 最后独立测试图片
  labels/train/       # 与图片同名的txt
  labels/val/
  labels/test/
```

例如`images/train/master_001.jpg`对应`labels/train/master_001.txt`。每个目标一行：

```text
0 0.50 0.60 0.20 0.30
```

含义：`类别编号 中心x/图宽 中心y/图高 框宽/图宽 框高/图高`。坐标归一化到0～1，不是像素，也不是米。

可按约70%训练、20%验证、10%测试起步，**按拍摄场次/视频/布置划分**：同一连续视频的邻近帧不要随机散进三个集合。测试集应包含没有参与训练的摆位、照明和采集场次。

## 5. 训练环境与命令

训练可在有NVIDIA显卡的电脑上完成，训练得到权重后再拷回主车；C++运行程序不需要安装PyTorch。下面命令是训练机操作，不会由仿真启动脚本自动执行。

建议单独创建Python虚拟环境；若当前系统Python无法安装PyTorch，使用训练机上PyTorch支持的Python版本（常用3.11/3.12），避免修改系统Python。

```bash
cd /home/liuqichen121/TheCode/feature/vision
python3 -m venv .venv-yolo
source .venv-yolo/bin/activate
python -m pip install --upgrade pip
# NVIDIA训练机先按PyTorch官网安装适配驱动的torch，再装下列依赖。
python -m pip install ultralytics onnx onnxslim

# 确认training/dolls.yaml的path和类别已改成自己的数据。
yolo detect train model=yolov8n.pt data=training/dolls.yaml \
  imgsz=640 epochs=100 batch=8 device=0 project=runs/dolls name=baseline
```

没有CUDA时将`device=0`换成`device=cpu`；训练通常明显更慢。显存不足先减小batch，不要先缩小到看不清远处玩偶。100轮是起点，要看独立验证结果与早停表现。记录ultralytics、torch版本及训练参数以便复现：

```bash
python -m pip freeze > runs/dolls/baseline/environment.txt
```

数据与训练产物默认不进入Git。

## 6. 怎么判断训练得好不好

```bash
yolo detect val model=runs/dolls/baseline/weights/best.pt \
  data=training/dolls.yaml split=test imgsz=640 device=0
yolo detect predict model=runs/dolls/baseline/weights/best.pt \
  source=datasets/dolls/images/test imgsz=640 conf=0.35 save=True
```

查看每类precision/recall、mAP50和mAP50-95、混淆矩阵，并人工看漏检和误检图片。还应记录“纯地图背景每分钟误报次数”和不同距离的召回率。不要只看训练loss下降。漏检多：补充对应视角/距离/遮挡样本；地图误检多：补充对应背景负样本；两种玩偶混淆：补充可区分角度并检查标签一致性。

## 7. 导出并接回两车

当前C++后端约定：YOLOv8或YOLO11的**detect**模型、固定batch=1、正方形640、FP32、原始无NMS输出`[1,4+C,N]`（或转置形式）。不支持YOLOv5 objectness格式、分割、姿态、OBB或端到端`[1,N,6]`输出。新版本YOLO不能只改模型名就假定兼容。

```bash
yolo export model=runs/dolls/baseline/weights/best.pt format=onnx \
  imgsz=640 batch=1 dynamic=False simplify=True opset=12 half=False nms=False
cp runs/dolls/baseline/weights/best.onnx models/dolls.onnx
```

确保[类别文件](../models/dolls.names)每行依次对应训练names里的0、1、2……，无空行。然后同时修改[主车配置](../gazebo/vision.json)和[从车配置](../gazebo/slave.json)的detector：

```json
{
  "backend": "yolo",
  "model": "models/dolls.onnx",
  "classesFile": "models/dolls.names",
  "inputSize": 640,
  "confidenceThreshold": 0.35,
  "nmsThreshold": 0.45,
  "periodMs": 200
}
```

在项目根目录先做模型契约检查：

```bash
./build-gazebo/vision_yolo_tests models/dolls.onnx models/dolls.names
```

该命令只证明网络能加载/前向，不证明识别准确率。随后重启`./gazebo/demo.sh`，摆放目标或切到真实相机，查看target消息和标注截图。修改JSON或SDF不会自动更新已启动的进程，需重启。

## 8. 识别与场地坐标的边界

YOLO框中心只提供一个观察方向。现有账本将该方向投影到`ledger.targetHeightM`平面（当前6cm）。玩偶实际中心高度不同，尤其光心只有10cm时，远处目标的位置误差会很大；高于光心或射线朝上的目标也可能无法投影。二维识别仍可输出，但不能把错误高度假设得到的坐标当成准确测量。

后续目标尺寸确定后，应改为接地点/底边配合地面投影，或训练关键点后进行几何估计，并为不同类别维护合适的参考点。不要简单把框底边当成任何玩偶都准确的接地点。YOLO分数也不能直接用作米制坐标的置信度。

## 官方资料

- [YOLOv8模型与训练](https://docs.ultralytics.com/models/yolov8/)
- [YOLO检测数据格式](https://docs.ultralytics.com/datasets/detect/)
- [训练参数](https://docs.ultralytics.com/modes/train/)
- [ONNX导出参数](https://docs.ultralytics.com/modes/export/)
- [PyTorch安装](https://pytorch.org/get-started/locally/)
