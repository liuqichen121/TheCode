# OpenCV 使用笔记

> 写给我自己看的 OpenCV "开工手册"：不追求把教程抄一遍，只留下**下次写代码时真正会查的东西**——心智模型、任务 → API 的映射、能直接复制的骨架、以及踩过的坑。
>
> 脉络参考 [woshicver.com](https://woshicver.com/)（OpenCV-Python 官方教程中文版，对应 OpenCV 4.1.2），代码按 **OpenCV 4.x + Python 3** 重写并实际跑通。
>
> 本机环境：`OpenCV 4.10.0` + `numpy 2.3.5`
> 自查命令：`python3 -c "import cv2 as cv; print(cv.__version__)"`

---

## 目录

| 文件 | 内容 | 什么时候翻 |
| --- | --- | --- |
| [01 图像与视频 IO](01_图像与视频IO.md) | `imread/imshow/imwrite`、摄像头、`VideoWriter`、Unicode 路径 | 读不进图、存不出视频、窗口不响应 |
| [02 核心操作与 Numpy](02_核心操作与Numpy.md) | 像素、ROI、通道、边框、算术/位运算 | 想改某个区域、叠加 logo、掩码不生效 |
| [03 绘图与交互](03_绘图与交互.md) | 线/矩形/圆/文字、鼠标回调、轨迹栏 | 标注结果、做调参工具 |
| [04 图像处理](04_图像处理.md) | 色彩空间、几何变换、阈值、平滑、形态学、梯度、直方图 | 预处理流水线的 90% |
| [05 轮廓与图像分割](05_轮廓与图像分割.md) | 轮廓/属性/拟合、霍夫变换、模板匹配、分水岭、GrabCut | 找形状、定位目标、抠图 |
| [06 特征匹配与视频分析](06_特征匹配与视频分析.md) | 角点、SIFT/ORB、匹配、单应性、背景建模、光流、跟踪 | 目标跟踪、图像拼接、稳像 |
| [07 标定·机器学习·计算摄影](07_标定_机器学习_计算摄影.md) | 相机标定、立体视觉、KNN/SVM、去噪、修复、人脸检测 | 测距、去畸变、传统 ML |
| [08 速查表与排错](08_速查表与排错.md) | 函数/常量速查、错误信息对照、调试清单 | 忘了参数名、报错看不懂 |
| [09 与官方 4.1.2 教程对照](09_与官方4.1.2教程对照.md) | 63 页官方教程 → 本手册映射、版本差异、官方文档里的 bug | 想确认"官方怎么写的/我改了什么" |
| [examples/](examples/) | 5 个可运行的完整脚本（无 GUI 依赖，直接出图） | 想抄一个能跑的完整流程 |

对应教程站点的章节入口（原文链接）：

- GUI 特性：[图像入门](https://woshicver.com/ThirdSection/2_1_图像入门/) · [视频入门](https://woshicver.com/ThirdSection/2_2_视频入门/) · [绘图功能](https://woshicver.com/ThirdSection/2_3_OpenCV中的绘图功能/) · [鼠标](https://woshicver.com/ThirdSection/2_4_鼠标作为画笔/) · [轨迹栏](https://woshicver.com/ThirdSection/2_5_轨迹栏作为调色板/)
- 核心操作：[图像基本操作](https://woshicver.com/FourthSection/3_1_图像的基本操作/) · [算术运算](https://woshicver.com/FourthSection/3_2_图像上的算法运算/) · [性能衡量](https://woshicver.com/FourthSection/3_3_性能衡量和提升技术/)
- 图像处理：[色彩空间](https://woshicver.com/FifthSection/4_1_改变颜色空间/) · [几何变换](https://woshicver.com/FifthSection/4_2_图像几何变换/) · [阈值](https://woshicver.com/FifthSection/4_3_图像阈值/) · [平滑](https://woshicver.com/FifthSection/4_4_图像平滑/) · [形态学](https://woshicver.com/FifthSection/4_5_形态转换/) · [梯度](https://woshicver.com/FifthSection/4_6_图像梯度/) · [Canny](https://woshicver.com/FifthSection/4_7_Canny边缘检测/) · [金字塔](https://woshicver.com/FifthSection/4_8_图像金字塔/) · [轮廓](https://woshicver.com/FifthSection/4_9_1_OpenCV中的轮廓/) · [直方图](https://woshicver.com/FifthSection/4_10_1_直方图-1：查找，绘制，分析/) · [傅里叶变换](https://woshicver.com/FifthSection/4_11_傅里叶变换/) · [模板匹配](https://woshicver.com/FifthSection/4_12_模板匹配/) · [霍夫线](https://woshicver.com/FifthSection/4_13_霍夫线变换/) · [霍夫圆](https://woshicver.com/FifthSection/4_14_霍夫圈变换/) · [分水岭](https://woshicver.com/FifthSection/4_15_图像分割与分水岭算法/) · [GrabCut](https://woshicver.com/FifthSection/4_16_交互式前景提取使用GrabCut算法/)
- 特征：[理解特征](https://woshicver.com/Sixth/5_1_理解特征/) · [Harris](https://woshicver.com/Sixth/5_2_哈里斯角检测/) · [Shi-Tomasi](https://woshicver.com/Sixth/5_3_Shi-Tomasi拐角探测器和良好的跟踪功能/) · [SIFT](https://woshicver.com/Sixth/5_4_SIFT（尺度不变特征变换）简介/) · [ORB](https://woshicver.com/Sixth/5_8_ORB（定向快速和旋转简要）/) · [特征匹配](https://woshicver.com/Sixth/5_9_特征匹配/) · [单应性](https://woshicver.com/Sixth/5_10_特征匹配+单应性查找对象/)
- 视频分析：[背景分离](https://woshicver.com/Seventh/6_1_如何使用背景分离方法/) · [Meanshift/Camshift](https://woshicver.com/Seventh/6_2_Meanshift和Camshift/) · [光流](https://woshicver.com/Seventh/6_3_光流/)
- 标定与 3D：[相机校准](https://woshicver.com/Eighth/7_1_相机校准/) · [姿态估计](https://woshicver.com/Eighth/7_2_姿态估计/) · [对极几何](https://woshicver.com/Eighth/7_3_对极几何/) · [深度图](https://woshicver.com/Eighth/7_4_立体图像的深度图/)
- 机器学习：[KNN](https://woshicver.com/Ninth/8_1_理解KNN/) · [SVM](https://woshicver.com/Ninth/8_3_理解SVM/) · [K均值](https://woshicver.com/Ninth/8_5_理解K均值聚类/)
- 计算摄影：[去噪](https://woshicver.com/Tenth/9_1_图像去噪/) · [修补](https://woshicver.com/Tenth/9_2_图像修补/) · [HDR](https://woshicver.com/Tenth/9_3_高动态范围/)

---

## 30 秒心智模型

写任何 OpenCV 代码前，先把这 8 条过一遍，能避开八成的调试时间。

1. **图像就是 `numpy.ndarray`。**
   彩色 `(H, W, 3)`、灰度 `(H, W)`、带 alpha `(H, W, 4)`，类型几乎总是 `uint8`（0–255）。
2. **通道顺序是 BGR，不是 RGB。**
   `img[:, :, 0]` 是蓝，`img[:, :, 2]` 是红。用 matplotlib 显示会偏色，先 `cv.cvtColor(img, cv.COLOR_BGR2RGB)`。
3. **坐标 `(x, y)` 与索引 `[y, x]` 是反的。**
   绘图函数统一收 `(x, y)`；numpy 切片统一 `img[y0:y1, x0:x1]`。
4. **改数组用切片，不要逐像素循环。**
   `img[y0:y1, x0:x1] = 0` 比 `for` 快两个数量级。切片是**视图**，`roi = img[...]` 改它等于改原图，要独立副本用 `.copy()`。
5. **大多数处理函数返回新图，不修改入参。**
   例外：`line / rectangle / circle / putText / drawContours / cv.watershed` 等原地操作，返回的往往就是入参本身。
6. **算术有两种：`cv.add` 饱和（255 封顶），`+` 回绕（256 取模）。**
   图像相加/相减一律用 `cv.*`。
7. **掩码（mask）永远是单通道 `uint8`，取值 0 或 255**，形状 `(H, W)`，不能是 `bool`、不能是 1.0/0.0 浮点。
8. **有窗口就必须有 `cv.waitKey()`。**
   没有它 `imshow` 不刷新、窗口假死；无显示环境（服务器/CI）根本不要调 `imshow`，直接 `imwrite`。

---

## 任务 → API 速查

| 我要做的事 | 首选方案 | 备注 |
| --- | --- | --- |
| 读图/存图 | `cv.imread` / `cv.imwrite` | 失败返回 `None` / `False`，一定检查 |
| 显示图像 | `cv.imshow` + `cv.waitKey(0)` | 无 GUI 用 `imwrite` 或 matplotlib |
| 缩放/旋转/透视 | `cv.resize` / `cv.warpAffine` / `cv.warpPerspective` | 见 [04](04_图像处理.md) |
| 灰度、HSV | `cv.cvtColor` | HSV 的 H ∈ [0,180] |
| 二值化 | `cv.threshold` / `cv.adaptiveThreshold` | Otsu 适合双峰直方图 |
| 去噪 | `cv.GaussianBlur` / `cv.medianBlur` / `cv.bilateralFilter` | 椒盐噪声用中值 |
| 找边缘 | `cv.Canny` | 先高斯模糊 |
| 分割连通区域 | `cv.threshold` + `cv.findContours` | 轮廓是"点集"，不是图 |
| 找面积/外接框/中心 | `cv.contourArea` / `cv.boundingRect` / `cv.moments` | 见 [05](05_轮廓与图像分割.md) |
| 找直线/圆 | `cv.HoughLinesP` / `cv.HoughCircles` | 输入必须是边缘图/灰度图 |
| 在图中找小图 | `cv.matchTemplate` + `cv.minMaxLoc` | 尺度变化要先做多尺度 |
| 找"同一个物体"（旋转/缩放） | ORB/SIFT + `BFMatcher` + `findHomography` | 见 [06](06_特征匹配与视频分析.md) |
| 摄像头/视频逐帧处理 | `cv.VideoCapture` + 循环 | 见 [01](01_图像与视频IO.md) |
| 背景里找运动物体 | `cv.createBackgroundSubtractorMOG2` | 结果再形态学清理 |
| 跟踪一个框 | `cv.CamShift` / 光流 / 相关滤波 | 简单场景够用 |
| 去畸变、测距 | `cv.calibrateCamera` / `cv.stereoRectify` | 见 [07](07_标定_机器学习_计算摄影.md) |
| 传统分类/OCR | `cv.ml.KNearest` / `cv.ml.SVM` | 特征工程比模型重要 |
| 人脸检测 | `cv.CascadeClassifier` | xml 在 `cv.data.haarcascades` 或 `/usr/share/opencv4/haarcascades`（见 [07](07_标定_机器学习_计算摄影.md)） |

---

## 两个万能骨架

**单图处理**

```python
import cv2 as cv
import numpy as np


def process(img: np.ndarray) -> np.ndarray:
    gray = cv.cvtColor(img, cv.COLOR_BGR2GRAY)
    blur = cv.GaussianBlur(gray, (5, 5), 0)
    edges = cv.Canny(blur, 50, 150)
    return edges


def main() -> None:
    img = cv.imread("input.jpg")
    if img is None:
        raise FileNotFoundError("input.jpg 读取失败：路径、权限或格式问题")

    out = process(img)
    ok = cv.imwrite("output.png", out)
    print("saved:", ok, "shape:", out.shape, "dtype:", out.dtype)


if __name__ == "__main__":
    main()
```

**视频 / 摄像头**

```python
import cv2 as cv


def main() -> None:
    cap = cv.VideoCapture(0)  # 文件则传路径
    if not cap.isOpened():
        raise RuntimeError("打不开视频源")

    fps = cap.get(cv.CAP_PROP_FPS) or 25.0
    w = int(cap.get(cv.CAP_PROP_FRAME_WIDTH))
    h = int(cap.get(cv.CAP_PROP_FRAME_HEIGHT))
    writer = cv.VideoWriter("out.mp4", cv.VideoWriter_fourcc(*"mp4v"), fps, (w, h))

    while True:
        ok, frame = cap.read()
        if not ok:  # 读完了，或者摄像头掉线
            break
        writer.write(frame)
        cv.imshow("frame", frame)
        if cv.waitKey(1) & 0xFF == 27:  # ESC
            break

    cap.release()
    writer.release()
    cv.destroyAllWindows()


if __name__ == "__main__":
    main()
```

---

## 最常见的 10 个坑（详情见 [08](08_速查表与排错.md)）

1. `imread` 返回 `None` —— 路径含中文、相对路径按**当前工作目录**解析、后缀大小写。
2. 中文路径读写失败 —— 用 `np.fromfile` + `cv.imdecode` / `cv.imencode`。
3. 颜色不对 —— BGR/RGB 混了，或者 `imshow` 收到 0–1 的浮点图。
4. 窗口卡死 —— 忘了 `waitKey`，或者 `waitKey(0)` 在循环里阻塞。
5. 掩码无效 —— mask 是 `bool`/浮点/三通道；必须是 `uint8` 单通道 0/255。
6. `findContours` 解包报错 —— OpenCV 4 返回 2 个值（3.x 是 3 个）。
7. 阈值输入不是灰度 —— `OTSU`/`adaptiveThreshold` 只收单通道；简单 `THRESH_BINARY` 虽能跑三通道，也别依赖。
8. 视频写出来 0 字节 —— `VideoWriter` 尺寸与帧不一致，或 fourcc/后端不支持。
9. 类型溢出/异常 —— `uint8` 相减回绕，`cv.Sobel` 输出要 `cv.CV_64F` 再 `convertScaleAbs`。
10. 坐标写反 —— `img[y, x]` vs `(x, y)`，宽高 `(w, h)` vs 形状 `(h, w)`。

---

## 本地已有的 OpenCV 代码

- Python 练习：[py/opencv_py/](../../py/opencv_py/)（灰度通道、裁剪、绘图、阈值、形态学、梯度、模板匹配、摄像头）
- C++ 练习：[cpp/opencv_cpp/](../../cpp/opencv_cpp/)（CMake 工程，含 BGR 灰度、视频读取/播放、车辆检测）
- 本手册示例：[examples/](examples/)

## 相关手册（同一系列）

- [apriltag_notes/](../apriltag_notes/) —— AprilTag 生成、检测、位姿（`aruco` 模块的实战进阶），其中相机内参/畸变标定直接复用本手册 07 章的 `calibrateCamera`
- [yolo_notes/](../yolo_notes/) —— YOLO 目标检测
- [ros2_notes/](../ros2_notes/) —— ROS 2 Humble 教程（含中文镜像站），把算法接进机器人系统
- [elevation_mapping_notes/](../elevation_mapping_notes/) —— GPU 高程图建图（地形感知），含中文镜像站

## 示例怎么跑

```bash
cd /home/liuqichen121/TheCode/DSH/opencv_notes/examples
python3 01_image_io_demo.py       # 生成 out/01_*.png
python3 03_processing_pipeline.py # 生成 out/03_*.png
python3 05_video_pipeline.py      # 生成 out/05_*.mp4 和跟踪结果图
```

所有示例**不依赖摄像头和显示器**，图像全部用 numpy 合成，适合在任何机器上验证 API 是否可用。
