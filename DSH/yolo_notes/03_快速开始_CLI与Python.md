# 03 快速开始：CLI 与 Python

> 对应官方：[Predict 模式](https://docs.ultralytics.com/zh/modes/predict/) · [CLI 指南](https://docs.ultralytics.com/zh/usage/cli/) · [Python 指南](https://docs.ultralytics.com/zh/usage/python/) · [快速开始](https://docs.ultralytics.com/zh/quickstart)
> 这一章只干一件事：**让你 5 分钟内看到框**，并且知道框是怎么交到你手里的。

## 1. 一条命令就能跑

```bash
yolo predict model=yolo26n.pt source=https://ultralytics.com/images/bus.jpg
```

本机实际输出：

```text
Ultralytics 8.4.223 🚀 Python-3.14.4 torch-2.15.0+cu132 CUDA:0 (NVIDIA GeForce RTX 5060 Laptop GPU, 7705MiB)
YOLO26n summary (fused): 120 layers, 2,408,932 parameters, 0 gradients, 5.5 GFLOPs
image 1/1 bus.jpg: 640x480 4 persons, 1 bus, 3.2ms
Speed: 36.1ms preprocess, 3.2ms inference, 13.2ms postprocess per image at shape (1, 3, 640, 480)
Results saved to runs/detect/predict
```

三行信息各有用：

- `summary (fused)`：**融合后**的推理结构（Conv+BN 折叠），参数 2.4M / 5.5 GFLOPs，用来估算资源；
- `640x480 4 persons, 1 bus`：输入原图尺寸 + 检测结果，`3.2ms` 是纯推理；
- `preprocess / inference / postprocess`：**只有 inference 是模型耗时**，前后处理常常比它更贵（尤其 CPU）。

跑 `examples/01_predict_api.py` 的结果：

![单图检测结果](images/03_predict.jpg)

## 2. CLI 语法：只有一种

```text
yolo TASK MODE ARGS
```

| 位置 | 取值 | 说明 |
| --- | --- | --- |
| `TASK`（可省） | `detect` `segment` `semantic` `depth` `classify` `pose` `obb` | 模型能自己推断，通常不写 |
| `MODE`（必填） | `train` `val` `predict` `export` `track` `benchmark` | |
| `ARGS` | `key=value` | 覆盖 `cfg/default.yaml` 的默认值 |

```bash
yolo predict model=yolo26n.pt source=0 show=True       # 摄像头
yolo predict model=yolo26n.pt source=imgs/ save=True   # 整个目录
yolo predict model=yolo26n.pt source=video.mp4 stream=True
yolo detect train data=coco8.yaml model=yolo26n.pt epochs=100   # 显式写 TASK 也行
yolo export model=yolo26n.pt format=onnx
yolo track model=yolo26n.pt source=video.mp4
yolo benchmark model=yolo26n.pt
```

查所有默认值：`yolo cfg`（打印 `default.yaml`），或直接看 `ultralytics/cfg/default.yaml`。

## 3. `source` 支持什么

| 类型 | 写法 | 备注 |
| --- | --- | --- |
| 单图 | `source=a.jpg` | |
| 目录 / glob | `source=imgs/` `source="imgs/*.jpg"` | 批量 |
| 视频 | `source=a.mp4` | 加 `stream=True` 省内存 |
| 摄像头 | `source=0` | 设备索引 |
| 网络流 | `source=rtsp://...` | 监控最常见 |
| URL | `source=https://.../bus.jpg` | |
| YouTube | `source=https://youtu.be/xxx` | 需要网络与 `yt-dlp` |
| 屏幕截图 | `source=screen` | 一直抓直到停止 |
| numpy / PIL / torch | Python 专用 | BGR HWC uint8 / RGB / BCHW float32 |
| CSV / `.streams` 多流 | 文件路径 | 多路流按批处理 |

**输入格式铁律**（Python 传数组时）：

- `numpy`：`HWC`、**BGR**、`uint8 0–255`（和 `cv2.imread` 一致）
- `PIL`：`RGB`
- `torch`：`BCHW`、`RGB`、`float32 0.0–1.0`

传反了不会报错，只会"什么都检测不到"——这是最常见的静默错误。

## 4. Python API：三个对象就够了

```python
from ultralytics import YOLO

model = YOLO("yolo26n.pt")                       # 1) 模型
results = model("bus.jpg")                       # 2) 结果列表（每图一个 Results）
r = results[0]                                   # 3) 单图结果
print(len(r.boxes), r.names)                     # 5 个框；80 类名
```

### 4.1 `Results` 有什么

本机 8.4.223 实测 `dir(r)` 的公开成员：

```text
boxes, keypoints, masks, obb, probs, semantic_mask, depth,   # 各任务输出
names, path, orig_img, orig_shape, speed,                    # 元信息
plot, save, save_txt, save_crop, show, verbose,              # 可视化/导出
numpy, cpu, cuda, to, update, summary, to_df, to_csv, to_json # 转换
```

常用操作：

```python
r = model("bus.jpg", verbose=False)[0]

# 框：tensor，都在 GPU 上，取 numpy 要 .cpu().numpy()
xyxy = r.boxes.xyxy            # (N,4) 左上右下，像素（原图坐标！）
xywh = r.boxes.xywh            # (N,4) 中心+宽高
xywhn = r.boxes.xywhn          # (N,4) 归一化 0–1
conf = r.boxes.conf            # (N,)  置信度
cls = r.boxes.cls              # (N,)  类别 id（float tensor）
ids = r.boxes.id               # track 模式下才有

for box, score, c in zip(xyxy.tolist(), conf.tolist(), cls.tolist()):
    x1, y1, x2, y2 = box
    print(f"{r.names[int(c)]:10s} {score:.3f}  ({x1:.0f},{y1:.0f})-({x2:.0f},{y2:.0f})")

vis = r.plot()                  # BGR ndarray，可直接 cv2.imshow/imwrite
r.save("out.jpg")               # 存标注图
print(r.to_df())                # polars DataFrame：name / class / confidence / box
```

> `to_df()` 在 8.4 里返回的是 **polars** DataFrame（不是 pandas）。要 pandas 就 `r.to_df().to_pandas()`。

本机实测 `r.to_df()`：

```text
shape: (5, 4)
┌────────┬───────┬────────────┬─────────────────┐
│ name   ┆ class ┆ confidence ┆ box             │
│ bus    ┆ 5     ┆ 0.88059    ┆ {0.0,230.46,...}│
│ person ┆ 0     ┆ 0.87198    ┆ {48.6,397.5,...}│
└────────┴───────┴────────────┴─────────────────┘
```

### 4.2 常用参数（predict）

| 参数 | 默认 | 作用 |
| --- | --- | --- |
| `conf` | 0.25 | 置信度阈值，调高→少误检 |
| `iou` | 0.5（val 是 0.7） | NMS 的 IoU 阈值 |
| `imgsz` | 640 | 推理尺寸；小目标调大（1280） |
| `classes` | `None` | 只要某些类：`[0, 2]` |
| `max_det` | 300 | 每图最多多少个框 |
| `agnostic_nms` | False | True：跨类别也算重叠 |
| `augment` | False | TTA，慢 2–3 倍，精度略升 |
| `half` / `quantize` | — | FP16（`quantize=16` 或 `half=True`） |
| `stream` | False | 生成器，长视频必开 |
| `vid_stride` | 1 | 每 N 帧取一帧 |
| `save`, `save_txt`, `save_crop`, `save_conf` | False | 存图/存标签/存裁剪/存 conf |
| `show` | False | 弹窗（无显示器别开） |
| `verbose` | True | 关掉每张图的日志：`verbose=False` |
| `device` | auto | `0` / `cpu` / `0,1` |

### 4.3 批量、流式、内存

```python
# 批量（一次前向多张，GPU 利用率更高）
results = model(["a.jpg", "b.jpg", "c.jpg"], batch=3)

# 流式：逐帧产出，长视频不爆内存
for r in model("long.mp4", stream=True):
    n = len(r.boxes)

# 目录 + 只存 txt（做数据集伪标注很常用）
model("imgs/", save_txt=True, save_conf=True, project="runs", name="pseudo")
```

**为什么要 `stream=True`**：`stream=False` 会把所有帧的 `Results` 都留在内存里；1080p 视频几千帧时会 OOM。文档也是这么说的。

### 4.4 输入直接是 OpenCV 帧

```python
import cv2
from ultralytics import YOLO

model = YOLO("yolo26n.pt")
cap = cv2.VideoCapture(0)

while True:
    ok, frame = cap.read()
    if not ok:
        break
    r = model(frame, verbose=False)[0]        # frame 是 BGR uint8，正好对上
    cv2.imshow("yolo", r.plot())
    if cv2.waitKey(1) & 0xFF == 27:
        break
cap.release()
cv2.destroyAllWindows()
```

和 [opencv_notes](../opencv_notes/) 那套东西天然衔接：**OpenCV 负责取流与画图，YOLO 只吃一帧、吐一批框**。

## 5. 三个典型工作流

**① 只想看效果**

```bash
yolo predict model=yolo26n.pt source=imgs/ save=True
```

**② 只要数据，不要图**（接下游系统）

```python
import json
from ultralytics import YOLO

model = YOLO("yolo26n.pt")
rows = []
for r in model("imgs/", stream=True, verbose=False):
    for b, s, c in zip(r.boxes.xyxy.tolist(), r.boxes.conf.tolist(), r.boxes.cls.tolist()):
        rows.append({
            "image": r.path,
            "class": r.names[int(c)],
            "conf": round(s, 3),
            "bbox": [round(v, 1) for v in b],
        })
print(json.dumps(rows[:3], ensure_ascii=False, indent=2))
```

**③ 定时抽帧巡检**（视频每 30 帧处理一次）

```bash
yolo predict model=yolo26n.pt source=camera.mp4 vid_stride=30 save=True
```

## 6. 别踩这几个坑

| 现象 | 原因 | 修法 |
| --- | --- | --- |
| 一张图检出 0 个框 | 传了 RGB 的 numpy / float 0–1 | BGR + uint8；或改传 PIL |
| 框位置整体偏移 | 自己 resize 后忘了坐标映射 | 用 `r.orig_shape` 做逆映射，或直接把原图喂进去 |
| 显存越跑越高 | `stream=False` 处理长视频 | `stream=True` |
| 第一次跑卡几十秒 | 在下载权重 / `Arial.ttf` | 联网预下，见 [11](11_排错速查.md) |
| 弹窗报错 `cannot connect to X server` | 无显示器却 `show=True` | 去掉 `show`，用 `save=True` |
| 打印巨慢 | 每张图都 `verbose=True` | `verbose=False` |
| 同一个模型第二次加载更慢 | 没复用 `YOLO` 实例 | 模型只 `YOLO()` 一次，循环里复用 |

## 7. 和 CLI 的取舍

| 场景 | 用 CLI | 用 Python |
| --- | --- | --- |
| 一次性验证、批量跑目录 | ✅ | |
| 接进 Web 服务 / 已有流水线 | | ✅ |
| 需要读框做业务判断 | | ✅ |
| 服务器定时任务（shell 脚本） | ✅ | |
| 要改模型结构、自定义 trainer | | ✅ |

两者底层是同一个 `YOLO` 类，CLI 只是把 `key=value` 转成 kwargs。**先 CLI 验证跑得通，再挪进 Python**，排错成本最低。
