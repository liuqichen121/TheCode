# 示例脚本

全部脚本都在本机（Python 3.14 + OpenCV 4.10）真实跑通过，输出写到 `out/`（可再生，随意删）。

## 依赖

```bash
# 必需
pip install opencv-contrib-python numpy

# 可选（05 的对比部分需要）
pip install pupil-apriltags -i https://pypi.tuna.tsinghua.edu.cn/simple
```

> 注意 `cv2.aruco` 在 **opencv-contrib-python** 里；纯 `opencv-python` 没有 aruco 模块。4.7 以下的版本没有 `ArucoDetector` 类。

## 脚本一览

| 脚本 | 做什么 | 主要产物 |
| --- | --- | --- |
| [01_generate_tags.py](01_generate_tags.py) | 生成 0–9 号 36h11 tag（带静区）+ A4 300dpi 拼版，并**自检能否检出** | `out/tags/*.png`, `out/sheet_A4_300dpi.png` |
| [02_detect_scene.py](02_detect_scene.py) | 合成 4 个 tag 的场景 → 检测 → 画框 + 输出 JSON | `out/02_scene.png`, `out/02_detected.jpg`, `out/02_detections.json` |
| [03_pose_estimate.py](03_pose_estimate.py) | 已知位姿合成 → `solvePnP` → 误差统计 + 画 XYZ 轴；`--show-convention` 演示坐标约定 | `out/03_pose.jpg`, `out/03_pose.json` |
| [04_benchmark.py](04_benchmark.py) | 四个家族的最远检出距离、距离误差 vs 像素宽度、单帧耗时 | `out/04_benchmark_<版本>.json` |
| [05_compare_libs.py](05_compare_libs.py) | OpenCV vs pupil-apriltags：id 集合、角点顺序、速度、位姿 | `out/05_compare.jpg`, `out/05_compare.json` |
| [06_multi_tag_fusion.py](06_multi_tag_fusion.py) | 单 tag vs 9-tag 板融合的位置/姿态误差与抖动（含真值） | `out/06_fusion.json` |
| [april_utils.py](april_utils.py) | 公共工具：字典、检测器、合成渲染、位姿、绘图 | — |

## 跑法

```bash
cd examples
python 01_generate_tags.py          # 生成 tag
python 02_detect_scene.py           # 检测演示
python 03_pose_estimate.py          # 位姿
python 03_pose_estimate.py --show-convention
python 04_benchmark.py              # 跑得久一点（几十秒）
python 05_compare_libs.py           # 没装 pupil 会自动跳过对比部分
python 06_multi_tag_fusion.py
```

## 实测结果摘要

### 01 生成

10 张 tag 全部自检检出；A4 拼版含说明文字，禁止缩放打印。

### 02 检测

4 个 tag 场景：`ids=[2,0,1,3]`，4/4 全部检出，角点顺序为图像坐标下顺时针、从左上开始。

### 03 位姿

```text
合成图: tag 宽 ≈ 99px, 真值 t = [ 0.02 -0.01  0.6 ] m
估计 t = [ 0.0204 -0.0099  0.6042] m
平移误差: 4.17 mm (0.70%)
旋转误差（直接用）: 179.79°
旋转误差（乘 F=diag(1,-1,-1) 后）: 0.48°
```

### 04 基准（100 mm tag, f=600, 640×480）

| 家族 | 最远检出（cv2 4.10） | 该距离下 tag 宽 | 最远检出（cv2 5.1） |
| --- | --- | --- | --- |
| 16h5 | 4.2 m | 14 px | **5.9 m（10 px）** |
| 25h9 | 4.2 m | 14 px | 4.2 m（14 px） |
| 36h10 | 3.7 m | 16 px | 3.7 m（16 px） |
| 36h11 | 3.3 m | 18 px | **4.2 m（14 px）** |

距离误差（36h11，两版接近）：120 px → 0.47%，75 px → 0.38%，50 px → 0.95%，30 px → 1.45%，20 px → 1.1~1.5%，**15 px → 5.33%（只有 5.1 能检到）**。

速度（640×640、4 tag）：4.10 约 1.4–2.1 ms/帧，5.1 约 0.6–1.1 ms/帧。`out/` 里同时留了 `04_benchmark_4.10.0.json` 与 `04_benchmark_5.1.0.json` 两份原始结果。

### 05 跨库

| 库 | 4 tag 640×640 | 角点起点/方向 |
| --- | --- | --- |
| OpenCV 5.1 | 0.98–1.26 ms | 左上 / 顺时针 |
| OpenCV 4.10 | 1.55 ms | 左上 / 顺时针 |
| pupil-apriltags (qd=2) | 0.70–0.78 ms | 右上 / 逆时针 |
| pupil-apriltags (qd=1) | 1.29–1.35 ms | 同上 |

（耗时随机器负载有 ±20% 波动，行内是两次运行的范围）

### 06 融合

| 方案 | 板中心位置误差 | 抖动 | 姿态误差 |
| --- | --- | --- | --- |
| 单 tag（外推 0.198 m） | 7.37 mm | 5.83 mm | 5.36° |
| 9 tag 一次求解 | **1.62 mm** | 0.78 mm | **0.49°** |
