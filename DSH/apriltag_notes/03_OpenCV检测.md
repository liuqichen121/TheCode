# 03 OpenCV 检测

> 对应官方：[OpenCV ArUco 检测教程](https://docs.opencv.org/4.x/d5/dae/tutorial_aruco_detection.html)（≥4.7 起用 `ArucoDetector`）
> 目标：**一行能检出，二十行能调参**。这一章的每个参数默认值都在本机 5.1.0 上打印核对过。

## 1. 最小可运行代码

```python
import cv2

gray = cv2.imread("photo.jpg", cv2.IMREAD_GRAYSCALE)
dictionary = cv2.aruco.getPredefinedDictionary(cv2.aruco.DICT_APRILTAG_36h11)
detector = cv2.aruco.ArucoDetector(dictionary, cv2.aruco.DetectorParameters())

corners, ids, rejected = detector.detectMarkers(gray)
print(ids)                     # 4.x: shape (N,1)   5.x: shape (N,)
vis = cv2.cvtColor(gray, cv2.COLOR_GRAY2BGR)
cv2.aruco.drawDetectedMarkers(vis, corners, ids)
cv2.imwrite("detected.jpg", vis)
```

`drawDetectedMarkers` 会画绿框 + 红色角点序号（0 起）+ 蓝色 id。

![多 tag 检测](images/02_detected.jpg)

## 2. 返回值结构（版本差异是坑）

| 项 | OpenCV 4.10（实测） | OpenCV 5.1（实测） |
| --- | --- | --- |
| `ids` shape | `(N, 1)` int32 | **`(N,)` int32** |
| `ids[0]` | `array([3])` | `3`（标量） |
| 空结果 | `None` 或**空数组** | 同（要 `len()` 判断） |
| `corners[i]` | `(1, 4, 2)` float32 | `(1, 4, 2)` float32 |
| `estimatePoseSingleMarkers` | 存在（已弃用） | **已删除** |
| `DetectorParameters_create()` | 已删除 | 已删除 |

所以**永远这样取 id**：

```python
import numpy as np
ids_flat = [] if ids is None else np.asarray(ids).ravel().tolist()
n = len(ids_flat)                     # 不要用 `if ids is not None`
```

`corners[i]` 是 `(1,4,2)`，四个角点**顺时针，从 tag 自身的左上角开始**（实测 tag 0 在画面右下时返回 `[[351,351],[490,351],[490,490],[351,490]]`）。取点：

```python
pts = corners[i].reshape(-1, 2)        # (4,2)
```

## 3. `DetectorParameters` 全表（默认值实测于 5.1）

| 参数 | 默认 | 作用 | 调它的场景 |
| --- | --- | --- | --- |
| `adaptiveThreshWinSizeMin/Max/Step` | 3 / 23 / 10 | 自适应阈值窗口范围与步长 | **tag 尺寸跨度大**时把 Max 加大；远处小 tag 检不到就减小 Min |
| `adaptiveThreshConstant` | 7.0 | 阈值偏置 | 低对比度（灰底黑码）时调小 |
| `minMarkerPerimeterRate` | 0.03 | 最小周长（相对图像对角线） | **小 tag 检不到 → 调小**（如 0.01）；想滤噪点 → 调大 |
| `maxMarkerPerimeterRate` | 4.0 | 最大周长 | tag 占满画面时调大 |
| `polygonalApproxAccuracyRate` | 0.03 | 多边形逼近精度 | 边缘弯曲/模糊时调大 |
| `minCornerDistanceRate` | 0.05 | 角点最小间距 | 防止退化四边形 |
| `minDistanceToBorder` | 3 | 距图像边界像素 | 贴边 tag 被丢时调小 |
| `minMarkerDistanceRate` | 0.125 | 两个 tag 中心最小间距 | 密集小 tag 时调小 |
| `cornerRefinementMethod` | `NONE`(0) | 角点精化：`SUBPIX`/`CONTOUR`/`APRILTAG` | **要位姿精度就开 SUBPIX 或 APRILTAG** |
| `cornerRefinementWinSize` | 5 | 精化窗口 | |
| `cornerRefinementMaxIterations` | 30 | 精化迭代 | |
| `cornerRefinementMinAccuracy` | 0.1 | 精化停止阈值（像素） | 要 0.01 级精度可调小 |
| `markerBorderBits` | 1 | 黑框宽度（数据位为单位） | 生成时改过边框才需要改 |
| `perspectiveRemovePixelPerCell` | 4 | 每格采样像素 | 采样不准（模糊）时调大 |
| `perspectiveRemoveIgnoredMarginPerCell` | 0.13 | 每格忽略边缘比例 | 同上 |
| `maxErroneousBitsInBorderRate` | 0.35 | 黑框允许的错误比例 | 噪点多可调大 |
| `minOtsuStdDev` | 5.0 | Otsu 最小标准差 | 低对比度图被跳过时调小 |
| `errorCorrectionRate` | 0.6 | 纠错强度（占可纠位比例） | **误检多 → 调小**（0.4~0.5）；检不到 → 调大 |

> 记住两条最常用的：**小 tag 检不到 → `minMarkerPerimeterRate`↓、`adaptiveThreshWinSizeMax`↑**；**误检多 → `errorCorrectionRate`↓、`adaptiveThreshConstant`↑**。

## 4. 角点精化：位姿精度的第一开关

```python
params = cv2.aruco.DetectorParameters()
params.cornerRefinementMethod = cv2.aruco.CORNER_REFINE_SUBPIX   # 亚像素
# 可选：CORNER_REFINE_NONE / CORNER_REFINE_CONTOUR / CORNER_REFINE_APRILTAG
detector = cv2.aruco.ArucoDetector(dictionary, params)
```

| 方法 | 特点 | 用在哪 |
| --- | --- | --- |
| `NONE` | 最快，角点在像素级（±0.5 px） | 只要 id、不定位 |
| `SUBPIX` | `cornerSubPix` 迭代，最常用 | 一般位姿估计 |
| `CONTOUR` | 用轮廓拟合，抗模糊 | 运动模糊、低分辨率 |
| `APRILTAG` | 复刻 AprilTag 的分段边缘拟合 | 追求最接近官方 C 库的结果 |

实测注意：**在完全理想的合成图上，开 `SUBPIX` 反而会让结果偏一点点**（因为硬边缘没有真正的亚像素信息）；真实照片上它明显更好。别用合成图的结论否定精化。

## 5. 多 tag、过滤与跟踪

```python
corners, ids, rejected = detector.detectMarkers(gray)
ids_flat = [] if ids is None else np.asarray(ids).ravel().tolist()

# 只关心某些 id
WANTED = {0, 1, 2}
keep = [i for i, t in enumerate(ids_flat) if t in WANTED]
corners = [corners[i] for i in keep]
ids_flat = [ids_flat[i] for i in keep]

# 先验位置过滤（比如只要画面中间那块板）
h, w = gray.shape
def near_center(c, tol=0.35):
    cx, cy = c.reshape(-1, 2).mean(axis=0)
    return abs(cx - w/2) < tol*w and abs(cy - h/2) < tol*h
```

- **每帧全图扫描**，tag 数量对耗时影响很小。实测 640×640、同样大小的 tag：1 个 **1.34 ms**、2 个 1.38 ms、4 个 **1.58 ms**（差 0.24 ms）。真正的开销是"图里有多少四边形候选"，不是 tag 个数。
- 想要"只在上次位置附近找"，OpenCV 没有内置 ROI 跟踪，自己裁 ROI 再检测即可。
- **`refineDetectedMarkers`**：给了相机内参后，可以用已知的 Board 布局把漏检的角点补回来（做标定板时有用）：

```python
board = cv2.aruco.GridBoard((3, 3), 0.05, 0.01, dictionary)   # 3x3, 边长5cm, 间隔1cm
detector.refineDetectedMarkers(gray, board, corners, ids, rejected, K, dist)
```

## 6. 用哪套 API（历史包袱）

| 版本 | 写法 | 状态 |
| --- | --- | --- |
| < 4.6 | `cv2.aruco.detectMarkers(gray, dict, params)` | 老写法，函数式 |
| **4.7 – 4.x** | `cv2.aruco.ArucoDetector(dict, params).detectMarkers(gray)` | **推荐** |
| 5.x | 同上；但删了 `estimatePoseSingleMarkers` / `drawFrameAxes`(aruco 内) | 位姿改用 `solvePnP`（[04](04_位姿估计.md)） |

`drawFrameAxes` 现在在**主命名空间**：`cv2.drawFrameAxes(img, K, dist, rvec, tvec, length)`（实测 5.1 有）。

### 6.1 实测：5.1 比 4.10 强不少

同一台机器、同一个脚本（`examples/04_benchmark.py`，100 mm tag、f=600、480×640、3×3 模糊、从近到远扫到检不出为止）：

| 家族 | cv2 **4.10.0** 最远可检 | cv2 **5.1.0** 最远可检 |
| --- | --- | --- |
| 16h5 | 4.2 m（tag 14 px） | **5.9 m（tag 10 px）** |
| 25h9 | 4.2 m（14 px） | 4.2 m（14 px） |
| 36h10 | 3.7 m（16 px） | 3.7 m（16 px） |
| 36h11 | 3.3 m（18 px） | **4.2 m（14 px）** |

速度（640×640、4 个 tag、CPU）：4.10 约 **1.4–2.1 ms/帧**，5.1 约 **0.6–1.1 ms/帧**。

> 现场"就差一点检不到"的时候，**换版本可能比调参数更有效**。另外注意：4.10 在 36h11 上 4 m 处**完全检不到**，所以 15 px 那一档的误差数据只有 5.1 才有。

## 7. 检测质量控制

```python
def quality_ok(corner, min_side_px=20.0, max_ratio=3.0) -> bool:
    pts = corner.reshape(-1, 2)
    sides = [np.linalg.norm(pts[(i+1) % 4] - pts[i]) for i in range(4)]
    if min(sides) < min_side_px:
        return False                       # 太小 → 位姿不可信
    if max(sides) / min(sides) > max_ratio:
        return False                       # 畸形四边形（透视极端或被遮挡）
    return True
```

实测依据：tag 宽 < 15 px 时距离误差已达 5%（[02](02_生成与打印.md) §2），**小于 20 px 的检测结果基本只能用来"知道有这个东西"**，别拿去做位姿。

## 8. 一张图看懂参数怎么调

```text
检不到？
 ├─ tag 太小      → minMarkerPerimeterRate ↓ (0.03→0.01), adaptiveThreshWinSizeMax ↑
 ├─ 对比度低      → adaptiveThreshConstant ↓, minOtsuStdDev ↓
 ├─ 运动模糊      → cornerRefinementMethod = CONTOUR
 └─ 倾斜太大      → polygonalApproxAccuracyRate ↑ (0.03→0.05)

误检/认错 id？
 ├─ errorCorrectionRate ↓ (0.6→0.4)
 ├─ 换成 36h11（别用 16h5）
 └─ minMarkerPerimeterRate ↑ 滤掉小噪声

位姿抖？
 ├─ cornerRefinementMethod = SUBPIX 或 APRILTAG
 ├─ tag 贴大一点 / 靠近一点
 └─ 多 tag 融合（06 章）
```
