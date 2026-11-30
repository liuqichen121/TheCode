# AprilTag 使用笔记

> 从"打一张纸"到"算出 6DoF 位姿"的完整手册：**原理 → 生成打印 → 检测 → 位姿 → 嵌入式 → 工程坑**。
> 内容来源：官方 [AprilRobotics/apriltag](https://github.com/AprilRobotics/apriltag)（README 与 C 库）、[OpenCV aruco 文档](https://docs.opencv.org/4.x/d5/dae/tutorial_aruco_detection.html)、[01studio CanMV K210 教程](https://wiki.01studio.cc/en/docs/canmv_k210/machine_vision/apriltag/)、pupil-apriltags，以及**在本机 OpenCV 4.10 / 5.1 + pupil-apriltags 上实测**的结果。
>
> 实测环境：OpenCV **4.10.0**（系统）与 **5.1.0**（`/home/liuqichen121/.venvs/yolo`）、Python 3.14、pupil-apriltags 1.0.4

---

## 目录

| 文件 | 内容 | 什么时候翻 |
| --- | --- | --- |
| [01 原理与家族](01_原理与家族.md) | 什么是视觉基准、编码与汉明距离、6 大常用家族对比、与二维码/ArUco 的区别 | 选家族、搞懂为什么"36h11 最常用" |
| [02 生成与打印](02_生成与打印.md) | 代码生成、官方图库、打印尺寸/DPI/静区/材料、贴装注意事项 | 要打一批 tag 贴到设备上 |
| [03 OpenCV 检测](03_OpenCV检测.md) | `cv2.aruco` 4.7+ 新 API、参数全表、角点精化、多 tag、版本差异 | 写检测代码 |
| [04 位姿估计](04_位姿估计.md) | `solvePnP` + IPPE_SQUARE、**坐标约定与 180° 现象**、精度经验公式、实测误差表 | 要 3D 位姿（机器人/AR） |
| [05 其他实现与嵌入式](05_其他实现与嵌入式.md) | AprilTag C 库、pupil-apriltags、K210/OpenMV、树莓派/ROS、WebAssembly | 换平台、要更快/更准 |
| [06 工程实践](06_工程实践.md) | 相机与镜头、曝光与快门、tag 布置、多 tag 融合、典型应用、性能 | 真机部署 |
| [07 排错速查](07_排错速查.md) | 检不到/误检/位姿跳变/距离不准/ID 错位… | 出问题 |
| [examples/](examples/) | 6 个可运行脚本（生成、检测、位姿、基准、双库对比、多 tag 融合） | 想直接抄 |

---

## 30 秒心智模型

1. **AprilTag = 自带纠错的"黑白方格编号牌"**。有 `family`（家族）和 `id` 两个概念：家族决定格子数与校验能力，id 是家族内的编号。
2. **家族命名 = 位数 + 最小汉明距**：`36h11` = 6×6 数据位、码间最小汉明距 11 → **最多纠正 ⌊(11-1)/2⌋ = 5 位错误**（OpenCV 里直接给成 `maxCorrectionBits=5`）。
3. **格数越少看得越远，但越容易认错**：`16h5`（4×4）实测比 `36h11`（6×6）远 20–40%，代价是只有 30 个 id 且误检率高。**默认就用 `36h11`**；官方 C 库新版推荐 `tagStandard41h12`。
4. **必须留白边（quiet zone）**：`generateImageMarker` 画出来的图**不含静区**，没有白边时实测**一个都检不出来**。
5. **检测只是"4 个角点 + id"**；位姿要靠 `solvePnP`，且**必须知道相机内参和 tag 的真实边长（米）**。
6. **OpenCV 的 tag 坐标系是 x 右、y 上、z 朝相机**：正常解出来时正对的 tag 是 rvec ≈ `(180°, 0, 0)`（如果差 180°，就是坐标约定问题）。⚠️ 但**完全正对 + tag 在光轴上**这个退化位置，`SOLVEPNP_IPPE_SQUARE` 会返回一个重投影误差 74–120 px 的错解——**每帧都要检查重投影误差**（[04](04_位姿估计.md) §3.3）。
7. **测距精度 ≈ 1 像素 / tag 像素宽度**：tag 只有 30 px 宽时误差约 1.4%，15 px 时已经 5% 甚至直接检不到。
8. **两个库的角点顺序、位姿约定都不同**：OpenCV 顺时针从左上，pupil-apriltags 逆时针从右上；位姿差一个 180° 旋转。**一个项目只用一个库**。

---

## 3 分钟跑通

```bash
cd /home/liuqichen121/TheCode/DSH/apriltag_notes/examples
PY=/home/liuqichen121/.venvs/yolo/bin/python

$PY 01_generate_tags.py          # 生成 10 张 36h11 + 一张 A4 拼版
$PY 02_detect_scene.py           # 合成场景里检出 4 个 tag
$PY 03_pose_estimate.py          # 解位姿 + 画坐标轴
```

最小代码（OpenCV ≥ 4.7）：

```python
import cv2

dictionary = cv2.aruco.getPredefinedDictionary(cv2.aruco.DICT_APRILTAG_36h11)
detector = cv2.aruco.ArucoDetector(dictionary, cv2.aruco.DetectorParameters())
corners, ids, rejected = detector.detectMarkers(gray)      # gray: uint8 单通道
print(ids)          # 4.x: (N,1)   5.x: (N,)
```

---

## 本机实测基准

| 项目 | 结果（合成图 + 100 mm tag + f=600） |
| --- | --- |
| 最远可检距离（cv2 4.10） | 16h5 ≈ 4.2 m（14 px）；25h9 ≈ 4.2 m（14 px）；36h11 ≈ **3.3 m（18 px）** |
| 最远可检距离（cv2 5.1） | 16h5 ≈ **5.9 m（10 px）**；25h9 ≈ 4.2 m（14 px）；36h11 ≈ **4.2 m（14 px）** |
| 距离误差（36h11，噪声 σ=10，亚像素） | 75 px → **0.38%**；50 px → 0.95%；30 px → 1.45%；**15 px → 5.33%（仅 5.1 能检到）** |
| 位姿旋转误差（`CORNER_REFINE_NONE`，128 px） | 乘 `diag(1,-1,-1)` 修正后 **0.48°**；不修正 179.8° |
| 检测速度（640×640，4 个 tag，CPU） | OpenCV 4.10 **1.4–2.1 ms/帧**、5.1 **0.6–1.1 ms/帧**；pupil-apriltags qd=2 **0.78 ms**、qd=1 **1.35 ms**；官方 C 库 640×480 单 tag **0.32 ms** |
| 单 tag vs 9-tag 板（0.75 m，σ=8） | 板中心位置误差 **7.37 mm / 抖动 5.83 mm / 姿态 5.36°** → **1.62 mm / 0.78 mm / 0.49°** |
| 生成→自检 | 10 张 36h11 全部可检出 |

![检测结果](images/02_detected.jpg)

---

## 最容易踩的 5 个坑（都实测过）

1. **生成的 tag 检不到** —— `generateImageMarker` 不含静区，要自己加白边（[02](02_生成与打印.md)）。
2. **`ids[0][0]` 报 `IndexError`** —— OpenCV 4.x 的 `ids` 是 `(N,1)`，5.x 变成 `(N,)`；用 `np.asarray(ids).ravel()`（[03](03_OpenCV检测.md)）。
3. **`estimatePoseSingleMarkers` 找不到** —— 5.x 已删除，改 `solvePnP(..., SOLVEPNP_IPPE_SQUARE)`（[04](04_位姿估计.md)）。
4. **画出来的 Z 轴朝相机、姿态差 180°** —— OpenCV 的 tag 系是 y 向上、z 朝相机；要"z 指向标签外"就右乘 `diag(1,-1,-1)`（[04](04_位姿估计.md) §3）。
5. **`ids is not None` 判空失效** —— 有时返回**空数组**而不是 `None`，要用 `len()` 判断（[07](07_排错速查.md)）。

---

## 与其它笔记的关系

- 相机内参/标定：见 [opencv_notes/07](../opencv_notes/07_标定_机器学习_计算摄影.md) 的 `calibrateCamera`（AprilTag 位姿的 `K`、`dist` 就来自这里）。
- 角点/轮廓基础：见 [opencv_notes/06](../opencv_notes/06_特征匹配与视频分析.md)。
- 鼠标取点、画轴：见 [opencv_notes/03](../opencv_notes/03_绘图与交互.md)。

## 参考

- 官方：<https://github.com/AprilRobotics/apriltag> · 标签图库：<https://github.com/AprilRobotics/apriltag-imgs> · 官网：<https://april.eecs.umich.edu/software/apriltag>
- 论文：Olson 2011（原始）、Wang & Olson 2016（AprilTag 2）、Krogius 2019（Flexible Layouts / AprilTag 3）
- OpenCV：<https://docs.opencv.org/4.x/d5/dae/tutorial_aruco_detection.html>
- K210/CanMV：<https://wiki.01studio.cc/en/docs/canmv_k210/machine_vision/apriltag/>
- Python 绑定：<https://github.com/swatbotics/apriltag>（`apriltag`）、<https://github.com/pupil-labs/pupil-apriltags>（`pupil-apriltags`）
