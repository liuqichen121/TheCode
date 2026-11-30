# YOLO 使用笔记

> 写给我自己看的 YOLO 落地手册：**装得上、跑得通、改得动**。
> 内容来源：官方文档 [docs.ultralytics.com](https://docs.ultralytics.com)（中/英）、[datawhalechina/yolo-master](https://github.com/datawhalechina/yolo-master) 系列教程，以及**在本机 RTX 5060 上实测**的结果。知乎内容无法稳定抓取（403），只在 [12](12_学习资源与路线.md) 里给检索关键词与替代入口。
>
> 实测环境（2026-11-30）：
>
> | 项 | 值 |
> | --- | --- |
> | ultralytics | **8.4.223**（当前稳定版） |
> | torch | **2.15.0+cu132**（CUDA 13.2） |
> | Python | **3.14.4**（venv: `/home/liuqichen121/.venvs/yolo`） |
> | GPU | RTX 5060 Laptop，8 GB，compute capability **(12, 0)** / Blackwell |
> | 默认模型 | **YOLO26**（`yolo26n.pt` 等），8.4.x 已把 YOLO26 设为默认 |

---

## 目录

| 文件 | 内容 | 什么时候翻 |
| --- | --- | --- |
| [01 环境搭建与安装](01_环境搭建与安装.md) | pip/conda/docker/源码、镜像加速、CUDA 匹配、验收脚本、报错 | 第一次装、换机器、GPU 不可用 |
| [02 YOLO 家族与选型](02_YOLO家族与选型.md) | v1→v26 演进、任务×尺寸命名、mAP/P/R 含义、选型与许可证 | 决定用哪个模型 |
| [03 快速开始：CLI 与 Python](03_快速开始_CLI与Python.md) | `yolo TASK MODE ARGS`、Results API、各种 source、保存与可视化 | 只想先跑通 |
| [04 数据集制作与格式](04_数据集制作与格式.md) | 目录结构、`data.yaml` 全字段、归一化 xywh、VOC/COCO 转换、检查脚本 | 用自己数据训练 |
| [05 训练与调参](05_训练与调参.md) | `train` 参数全景、AutoBatch、cache/amp/resume/freeze、结果解读 | 训练跑起来/效果不好 |
| [06 验证、指标与曲线](06_验证_指标与曲线.md) | `val`、mAP 定义、PR/F1/混淆矩阵、逐类指标、benchmark | 判断模型好不好 |
| [07 导出与部署](07_导出与部署.md) | ONNX/TensorRT/OpenVINO/TFLite、(1,84,8400) vs (1,300,6)、int8 | 上线、提速 |
| [08 跟踪、分割、姿态、OBB、分类](08_跟踪与多任务.md) | `track`（ByteTrack/BoT-SORT/TrackTrack）、seg/pose/cls/obb 的数据与推理 | 不只是画框 |
| [09 实战复盘：自定义数据集全流程](09_实战复盘_自定义数据集.md) | datawhale 两个案例（狗品种 / DOTA-OBB）+ 切片推理 + 报告 | 做完整项目 |
| [10 魔改与源码阅读](10_魔改与源码阅读.md) | 包结构、模型 yaml、换 backbone/加注意力、注册模块、改 loss | 想改网络 |
| [11 排错速查](11_排错速查.md) | 报错 → 原因 → 修法（CUDA、dataloader、字体、路径…） | 卡住了 |
| [12 学习资源与路线](12_学习资源与路线.md) | datawhale 章节映射、官方入口、检索关键词、4 周路线 | 想系统学 |
| [examples/](examples/) | 7 个可运行脚本 + 实测输出 | 想抄代码 |

---

## 30 秒心智模型

1. **一个包管全部**：`pip install ultralytics`，`yolo` 命令 + `from ultralytics import YOLO` 两种入口，能力完全一致。
2. **语法只有一个**：`yolo TASK MODE ARGS`。`TASK ∈ {detect, segment, semantic, depth, classify, pose, obb}`，`MODE ∈ {train, val, predict, export, track, benchmark}`。任务通常能从权重名推出来（`*-seg.pt` 就是分割），所以一般只写 `MODE`。
3. **模型名即规格**：`yolo26n/s/m/l/x` = nano→xlarge；后缀 `-seg/-pose/-cls/-obb/-sem/-depth` 表示任务。
4. **预训练权重自动下载**：写 `yolo26n.pt` 就会去 GitHub Releases 拉，落到当前目录（或用 `YOLO("路径")` 指定）。
5. **数据只要一个 yaml**：`path + train + val + names`，标签是同名 `.txt`，每行 `cls cx cy w h`（全部归一化到 0–1）。
6. **训练默认就很强**：`model.train(data="my.yaml", epochs=100, imgsz=640)`，默认带 mosaic/HSV/翻转增强、AMP、余弦关 mosaic（`close_mosaic=10`）。
7. **产物在 `runs/<task>/<name>/`**：`weights/best.pt`（拿这个去推理）、`last.pt`（续训）、`results.csv`、各种曲线图、`args.yaml`。
8. **部署就一条**：`model.export(format="onnx")`，得到 `.onnx`，再用 `YOLO("x.onnx")` 或 onnxruntime 推理。

---

## 最短路径（复制就能跑）

```bash
# 0) 建环境（国内务必换镜像，否则 pypi.org 基本连不上）
python3 -m venv ~/.venvs/yolo
~/.venvs/yolo/bin/pip install -U pip -i https://pypi.tuna.tsinghua.edu.cn/simple
~/.venvs/yolo/bin/pip install ultralytics -i https://pypi.tuna.tsinghua.edu.cn/simple

# 1) 验收：GPU 能用吗
~/.venvs/yolo/bin/python -c "import torch;print(torch.__version__, torch.cuda.is_available(), torch.cuda.get_device_name(0))"

# 2) 推理一张图（首次自动下载 5 MB 权重）
~/.venvs/yolo/bin/yolo predict model=yolo26n.pt source=https://ultralytics.com/images/bus.jpg save=True

# 3) 用 8 张图的小数据集跑通训练闭环（3 epoch 约 30 秒）
~/.venvs/yolo/bin/yolo detect train model=yolo26n.pt data=coco8.yaml epochs=3 imgsz=640

# 4) 验证 + 导出
~/.venvs/yolo/bin/yolo detect val model=runs/detect/train/weights/best.pt
~/.venvs/yolo/bin/yolo export model=runs/detect/train/weights/best.pt format=onnx
```

---

## 任务 → API 速查

| 我要做的事 | CLI | Python |
| --- | --- | --- |
| 图片/目录/视频/摄像头/RTSP 推理 | `yolo predict model=X.pt source=...` | `model.predict(source, ...)` 或 `model(source)` |
| 只看某几类 | `classes=0,2` | `model(source, classes=[0,2])` |
| 调置信度/IOU | `conf=0.4 iou=0.6` | `model(source, conf=0.4, iou=0.6)` |
| 存标注图/txt | `save=True save_txt=True` | `result.save("out.jpg")` |
| 大视频不爆内存 | — | `model(source, stream=True)` |
| 训练 | `yolo train data=my.yaml model=yolo26n.pt epochs=100` | `model.train(data="my.yaml", epochs=100)` |
| 续训 | `resume=True` | `YOLO("runs/.../last.pt").train(resume=True)` |
| 验证 | `yolo val model=best.pt data=my.yaml` | `model.val(data="my.yaml")` |
| 多目标跟踪 | `yolo track model=X.pt source=v.mp4 tracker=bytetrack.yaml` | `model.track(source, persist=True)` |
| 导出 | `yolo export model=X.pt format=onnx` | `model.export(format="onnx")` |
| 测速 | `yolo benchmark model=X.pt` | — |
| 查看设置 | `yolo settings` / `yolo checks` | — |

---

## 本地实测基准（RTX 5060 Laptop 8 GB，`yolo26n.pt`）

| 场景 | 结果 |
| --- | --- |
| 单图推理（640×480） | 纯推理 **2.5–3.2 ms**；端到端（含前后处理）**5.9 ms/张 ≈ 170 FPS** |
| 纯 CPU 推理 | ≈15 ms/张（torch）/ ≈14–30 ms/张（ONNX Runtime） |
| 视频跟踪（60 帧 810×1080） | 2.8 ms/帧推理；6 个唯一 ID（含一次 ID 跳号） |
| coco8 训练 3 epoch（imgsz=320） | 每 epoch ≈ 2 s，总 <30 s，显存 0.2 GB |
| coco8 验证（best.pt） | mAP50 **0.803**，mAP50-95 **0.591**（只训 3 epoch，仅作跑通验证） |
| 导出 ONNX | 0.6–0.8 s，9.9 MB；`nms=False` → `(1, 84, 8400)`；`nms=True` → `(1, 300, 6)` |

一条命令复现这张表：

```bash
/home/liuqichen121/.venvs/yolo/bin/python examples/07_benchmark.py --runs 60
```

---

## 三个最容易踩的坑（本地亲测）

1. **`pip install ultralytics` 卡死** —— 默认 PyPI 在这台机器上直接超时；换成清华镜像 30 MB/s 秒装。见 [01](01_环境搭建与安装.md)。
2. **`coco8.yaml` 自动下载卡住** —— 训练会停在 `WARNING Dataset 'coco8.yaml' images not found`；手动 `curl` 官方 zip 解压到 `datasets/coco8` 即可。见 [11](11_排错速查.md)。
3. **首次验证卡 1 分钟在下载 `Arial.ttf`** —— GitHub 连接超时后自动回退到 ultralytics.com。想彻底避免就预放字体或设 `plots=False`。见 [11](11_排错速查.md)。

---

## 本目录结构

```text
DSH/
├── yolo_notes/                  ← 本文档
│   ├── README.md                ← 你在这里
│   ├── 01 … 12 *.md             ← 12 章正文
│   ├── images/                  ← 文中引用的实测截图（预测/训练曲线/混淆矩阵/跟踪）
│   ├── weights/yolo26n.pt       ← 预置权重，让 examples 能离线跑
│   └── examples/                ← 7 个可运行脚本 + assets/bus.jpg
└── datasets/coco8/              ← 8 张图的玩具数据集（训练/验证流程用）
    ├── images/{train,val}/
    └── labels/{train,val}/
```

运行环境（已装好，直接用）：

```bash
/home/liuqichen121/.venvs/yolo/bin/python      # ultralytics 8.4.223 + torch 2.15.0+cu132
/home/liuqichen121/.venvs/yolo/bin/yolo        # CLI
```

`yolo settings` 里的路径也已经改到 DSH 下：

```text
datasets_dir = /home/liuqichen121/TheCode/DSH/datasets
```

---

## 参考与出处

- 官方文档（英）：<https://docs.ultralytics.com>
- 官方文档（中）：<https://docs.ultralytics.com/zh>
- 快速开始：<https://docs.ultralytics.com/zh/quickstart>
- 配置全表：<https://docs.ultralytics.com/zh/usage/cfg>
- 源码：<https://github.com/ultralytics/ultralytics>
- 中文课程：<https://github.com/datawhalechina/yolo-master>（模型详解、实战、魔改、从零实现）
