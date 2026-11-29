# 02 核心操作与 Numpy

> 对应教程：[图像的基本操作](https://woshicver.com/FourthSection/3_1_图像的基本操作/) · [图像上的算术运算](https://woshicver.com/FourthSection/3_2_图像上的算法运算/) · [性能衡量](https://woshicver.com/FourthSection/3_3_性能衡量和提升技术/)
> 结论先行：**OpenCV 的图像操作 90% 是 numpy 操作。** 把 numpy 用熟，比背 OpenCV API 更值钱。

## 1. 像素级访问

```python
import cv2 as cv
import numpy as np

img = cv.imread("messi5.jpg")     # (H, W, 3), BGR

px = img[100, 100]                # [B, G, R]
blue = img[100, 100, 0]
img[100, 100] = [255, 255, 255]   # 写成白色
```

单像素读写用 `item/itemset` 更快，但只返回标量：

```python
red = img.item(10, 10, 2)
img.itemset((10, 10, 2), 100)     # 注意：numpy>=2 中 ndarray.itemset 已移除
```

> 兼容写法：`img[10, 10, 2] = 100`。逐像素循环在任何情况下都不推荐，用切片/掩码/向量化。

### 1.1 批量改像素（三种正确方式）

```python
# 1) 切片：矩形区域
img[100:200, 50:150] = (0, 0, 0)

# 2) 布尔掩码：满足条件的像素
gray = cv.cvtColor(img, cv.COLOR_BGR2GRAY)
mask = gray > 200                       # (H, W) bool，仅用于 numpy 索引
img[mask] = (255, 255, 255)             # 所有亮像素涂白

# 3) OpenCV mask：必须是 uint8 单通道 0/255
mask8 = np.zeros(gray.shape, np.uint8)
cv.circle(mask8, (200, 150), 60, 255, -1)
img[mask8 == 255] = (0, 0, 255)         # numpy 写法
# 或者交给 OpenCV：cv.bitwise_and / cv.copyTo
```

区别要记牢：

- **numpy 布尔索引**吃 `bool` 数组；
- **OpenCV 函数的 `mask=` 参数**吃 `uint8` 的 `(H, W)`，0 表示不处理、255 表示处理（中间值≈按比例）。

把 `mask.astype(np.uint8) * 255` 是常见的一行转换。

---

## 2. 图像属性与形状变换

```python
h, w = img.shape[:2]
channels = img.shape[2] if img.ndim == 3 else 1
print(img.shape, img.size, img.dtype, img.ndim)
```

- `shape` 的顺序永远是 `(H, W, C)`；OpenCV 的参数（`dsize`、`VideoWriter`）是 `(W, H)`。
- `img.dtype` 不是 `uint8` 时，多数函数会报错或得到意外结果，**调试先打印 dtype**。

改变形状的三种手段：

```python
resized = cv.resize(img, (w // 2, h // 2))          # dsize=(宽, 高)
resized2 = cv.resize(img, None, fx=0.5, fy=0.5)     # 按比例
reshaped = img.reshape(h, w * 3)                    # 只改视图，不插值
```

---

## 3. ROI（感兴趣区域）

```python
ball = img[280:340, 330:390]        # 注意 [y0:y1, x0:x1]
img[273:333, 100:160] = ball        # 粘贴到别处
```

**切片是视图**：

```python
roi = img[0:100, 0:100]
roi[:] = 0            # 原图对应区域也变黑
roi = roi.copy()      # 想要独立副本
```

ROI 是"零拷贝"的，所以它既快又危险。做缩放/滤波这类返回新数组的操作不会影响原图，但原地画图会。

---

## 4. 通道拆分与合并

```python
b, g, r = cv.split(img)
merged = cv.merge((b, g, r))

# 更快的写法（避免 split 的拷贝）
b = img[:, :, 0]
img[:, :, 2] = 0          # 红色通道清零
```

- `cv.split` 是耗时操作，只在真需要三个独立数组时用。
- 只改一个通道，直接索引赋值即可。
- 灰度转三通道：`cv.cvtColor(gray, cv.COLOR_GRAY2BGR)`；三通道转灰度：`COLOR_BGR2GRAY`。
- 带 alpha 的图与三通道图运算会维度不匹配，先 `cv.cvtColor(bgra, cv.COLOR_BGRA2BGR)`。

---

## 5. 图像边框 `cv.copyMakeBorder`

```python
dst = cv.copyMakeBorder(
    img, top=10, bottom=10, left=10, right=10,
    borderType=cv.BORDER_CONSTANT,
    value=(255, 0, 0),
)
```

| 类型 | 效果 |
| --- | --- |
| `BORDER_CONSTANT` | 用 `value` 填充 |
| `BORDER_REPLICATE` | 复制边缘像素 `aaaaaa\|abcdefgh\|hhhhhhh` |
| `BORDER_REFLECT` | 镜像含边缘 `fedcba\|abcdefgh\|hgfedcb` |
| `BORDER_REFLECT_101` / `BORDER_DEFAULT` | 镜像不含边缘 `gfedcb\|abcdefgh\|gfedcba` |
| `BORDER_WRAP` | 环绕 `cdefgh\|abcdefgh\|abcdefg` |

用途：卷积/滤波前补边（避免边界效应）、给标注留白、做拼图间隔。

---

## 6. 算术运算：饱和 vs 回绕

```python
x = np.uint8([250])
y = np.uint8([10])

print(cv.add(x, y))   # [[255]]  饱和：260 -> 255
print(x + y)          # [4]      回绕：260 % 256 = 4
```

图像运算一律用 `cv.add / cv.subtract / cv.multiply / cv.divide`：

```python
added = cv.add(img1, img2)            # 两图同尺寸同类型
added_scalar = cv.add(img, 50)        # 整体提亮
diff = cv.absdiff(img1, img2)         # 绝对差，做帧差法
```

### 6.1 图像融合 `cv.addWeighted`

    dst = α·img1 + β·img2 + γ

```python
blend = cv.addWeighted(img1, 0.7, img2, 0.3, 0)
```

用途：透明度叠加、幻灯片过渡、把增强结果与原图叠看。

### 6.2 位运算：掩码叠加的标准流程

目标：把带透明背景的 logo 不透明地贴到照片上（矩形 ROI 不够用时）。

```python
img = cv.imread("messi5.jpg")
logo = cv.imread("opencv-logo-white.png")

rows, cols = logo.shape[:2]
roi = img[0:rows, 0:cols]

logo_gray = cv.cvtColor(logo, cv.COLOR_BGR2GRAY)
_, mask = cv.threshold(logo_gray, 10, 255, cv.THRESH_BINARY)  # logo 区域 255
mask_inv = cv.bitwise_not(mask)

img_bg = cv.bitwise_and(roi, roi, mask=mask_inv)   # 挖掉 logo 位置
logo_fg = cv.bitwise_and(logo, logo, mask=mask)    # 只留 logo

dst = cv.add(img_bg, logo_fg)
img[0:rows, 0:cols] = dst
```

四个位运算的语义：

| 运算 | 用途 |
| --- | --- |
| `bitwise_and(a, b, mask=m)` | 取交集、按掩码保留区域 |
| `bitwise_or(a, b, mask=m)` | 取并集、合并掩码 |
| `bitwise_xor(a, b, mask=m)` | 取差异、找两图不同处 |
| `bitwise_not(a, mask=m)` | 取反，掩码求补 |

要点：`mask` 必须是单通道 `uint8`，与 `a/b` 前两维同尺寸；`a/b` 可以是单通道，也可以让标量参与。

### 6.3 数据类型转换

```python
# float [0,1] -> uint8 [0,255]
u8 = np.clip(img_f * 255, 0, 255).astype(np.uint8)

# 有符号结果取绝对值并映射到 uint8（Sobel/Laplacian 之后必做）
abs_u8 = cv.convertScaleAbs(sobel_f)

# 线性拉伸到 0-255
norm = cv.normalize(x, None, 0, 255, cv.NORM_MINMAX).astype(np.uint8)

# uint8 -> float
f = img.astype(np.float32) / 255.0
```

`cv.convertScaleAbs(x, alpha, beta)` 计算 `|x * alpha + beta|` 再饱和转 `uint8`，是梯度图可视化的标准操作。

---

## 7. 掩码（mask）完全指南

这是 OpenCV 里最容易写错的东西。

**规则：**

1. 形状 `(H, W)`，**单通道**。
2. 类型 `uint8`。
3. 0 = 不处理，255 = 处理；中间值语义因函数而异（透明度/权重）。
4. 大多数函数只检查 `mask != 0`，但不要依赖，统一用 0/255。

**常见生成方式：**

```python
mask = np.zeros((h, w), np.uint8)

cv.rectangle(mask, (x1, y1), (x2, y2), 255, -1)     # 填充矩形
cv.circle(mask, (cx, cy), r, 255, -1)              # 填充圆
cv.fillPoly(mask, [pts], 255)                      # 填充多边形，pts: (N,1,2) int32

_, mask = cv.threshold(gray, 127, 255, cv.THRESH_BINARY)
mask = cv.inRange(hsv, lower, upper)                # 颜色范围
mask = cv.Canny(gray, 50, 150)                      # 边缘也是 0/255 掩码
```

**常见用法：**

```python
# 只处理指定区域
result = cv.bitwise_and(img, img, mask=mask)

# 取掩码内像素的统计量
mean = cv.mean(img, mask=mask)
hist = cv.calcHist([gray], [0], mask, [256], [0, 256])

# 直方图反向投影
dst = cv.calcBackProject([hsv], [0, 1], hist, [0, 180, 0, 256], 1)
```

**三个典型错误：**

```python
mask_bool = gray > 100
cv.bitwise_and(img, img, mask=mask_bool)    # ✗ 类型错/可能崩溃

mask_f = (gray > 100).astype(np.float32)
cv.bitwise_and(img, img, mask=mask_f)       # ✗ 浮点掩码

mask3 = cv.cvtColor(mask, cv.COLOR_GRAY2BGR)
cv.bitwise_and(img, img, mask=mask3)        # ✗ 三通道掩码
```

统一改成 `(gray > 100).astype(np.uint8) * 255`。

---

## 8. 逐元素运算 vs 矩阵运算

| 需求 | 函数 | 说明 |
| --- | --- | --- |
| 逐元素加 | `cv.add` | 饱和 |
| 加权和 | `cv.addWeighted` | α、β、γ |
| 逐元素乘 | `cv.multiply` | 常用 `scale` 参数 |
| 矩阵乘 | `a @ b` / `np.dot` | 不是 `cv.multiply` |
| 转置 | `img.transpose()` / `a.T` | 图像转置会交换 H/W |
| 翻转 | `cv.flip(img, 1)` | 1 水平、0 垂直、-1 双向 |
| 拼接 | `np.hstack/vstack` | 尺寸需匹配；通道数要一致 |
| 重复 | `np.tile` | 平铺小图 |

翻转与旋转的区别：`cv.flip` 是镜像，`cv.rotate` 是 90° 整数倍旋转：

```python
rot90 = cv.rotate(img, cv.ROTATE_90_CLOCKWISE)
flipped = cv.flip(img, 1)
```

---

## 9. 性能习惯

```python
# ✗ 逐像素
for y in range(h):
    for x in range(w):
        img[y, x] = img[y, x] // 2

# ✓ 向量化
img = (img // 2).astype(np.uint8)
```

- 能用切片就别用循环；能用 `cv.*` 就别用 Python 循环。
- 连续内存更快：`np.ascontiguousarray(img)`。
- 反复用的中间结果先算好，别在循环里重复 `cvtColor`。
- 大数组的 `copy()` 很贵，确认需要再复制。
- 调试时用 `img.flags["C_CONTIGUOUS"]` 检查是否连续。

---

## 10. 一张图总结

```
读入 (H,W,3) uint8 BGR
   │
   ├─ 切片 img[y0:y1, x0:x1] ── 视图，改动回写原图
   ├─ 掩码 mask (H,W) uint8 0/255 ── 交给 bitwise_* / 函数 mask= 参数
   ├─ 算术 cv.add / addWeighted ── 饱和，不溢出
   └─ 位运算 bitwise_* ── 抠图、叠加、求差
```
