# 示例脚本

> 全部在 **ultralytics 8.4.223 / torch 2.15.0+cu132 / RTX 5060 / Python 3.14** 上跑通过。
> 用 `/home/liuqichen121/.venvs/yolo/bin/python` 运行（系统 python 没装 ultralytics）。
> 输出都写 `out/`，可以随时删掉重跑（`out/` 里的东西都是可再生成的）。

## 一览

| 脚本 | 演示什么 | 需要 | 产出 |
| --- | --- | --- | --- |
| `01_predict_api.py` | `YOLO()` 推理、`Results` 全字段、转 JSON | 权重 | `out/01_annotated.jpg`、`out/01_boxes.json` |
| `02_train_min.py` | **最小训练闭环**：train → val → 读 `results.csv` | coco8 数据集 | `out/runs/train_min/` |
| `03_dataset_check.py` | 数据集体检（结构/标签/类别/长尾） | 任意 `data.yaml` | 终端报告 |
| `04_make_yolo_dataset.py` | 合成图片 → VOC XML → YOLO txt → `data.yaml` | 无 | `out/shapes_ds/` |
| `05_export_and_onnx_infer.py` | 导出 ONNX + **纯 onnxruntime** 手写前后处理 | onnx/onnxruntime | `out/yolo26n.onnx`、两张标注图 |
| `06_track_video.py` | 合成视频 + ByteTrack + ID/轨迹统计 | 权重 | `out/06_tracked.mp4`、`out/06_tracks.json` |
| `07_benchmark.py` | .pt(GPU/CPU) 与 .onnx(CPU) 延迟对比 | 权重 | 终端表格 |

## 快速开始

```bash
cd /home/liuqichen121/TheCode/DSH/yolo_notes/examples
PY=/home/liuqichen121/.venvs/yolo/bin/python

$PY 01_predict_api.py          # 5 秒
$PY 03_dataset_check.py        # 1 秒
$PY 04_make_yolo_dataset.py    # 2 秒
$PY 06_track_video.py          # 20 秒
$PY 07_benchmark.py --runs 60  # 1 分钟
$PY 05_export_and_onnx_infer.py# 2 分钟（含导出）
$PY 02_train_min.py            # 2 分钟（3 epoch）
```

## 实测输出摘要

```text
01: 检出 5 个（bus 0.88 + 4×person），preprocess 26.8ms / inference 3.1ms / postprocess 13.6ms
02: mAP50=0.8027  mAP50-95=0.5912  P=0.6512  R=0.6333（3 epoch，仅验证链路）
03: 错误 0 条，警告 1 条（val 类别不均衡 person=10 vs umbrella=1）
04: 生成 60 张 → train 45 / val 15，自检 OK；--train 5 epoch 后 mAP50=0.208
05: onnx 9.9 MB，输出 (1,84,8400)，ORT CPU 20–32 ms/张，检出 5 个（与 .pt 一致）
06: 60 帧、6 个唯一 ID；ID 5→7 是目标移出画面后重入（真实场景同样会发生）
07: pt(GPU) 5.9ms/170FPS · pt(CPU) 15.0ms · onnx(CPU) 16.2ms @ 640
```

## 约定

- 权重解析：优先用 `../weights/yolo26n.pt`，没有就写 `"yolo26n.pt"` 让 ultralytics 自动下载（5 MB）。
- 数据集解析（03/02）：优先 `/home/liuqichen121/TheCode/DSH/datasets/coco8*`，否则回退到 ultralytics 内置 `cfg/datasets/coco8.yaml`（`path` 会按 `datasets_dir` 解析）。
- 每个脚本都是 `main() -> int` + `raise SystemExit(main())`，失败时用 `assert` 直接报错。
- 没有 GUI 依赖：不调 `show()`，只写文件。

## 依赖

```bash
pip install ultralytics onnx onnxslim onnxruntime -i https://pypi.tuna.tsinghua.edu.cn/simple
```

- `05` 需要 `onnx` + `onnxslim`（导出）和 `onnxruntime`（推理）；
- `03` 用于读 yaml：有 PyYAML 就用，没有则用 ultralytics 自带的极简 `YAML`（8.4 起不再依赖 PyYAML）。

## 已知的小坑

- `04` 重复运行不会清理旧文件；改 `--n` 时先 `rm -rf out/shapes_ds`。
- `05` 里 ultralytics 直读 ONNX 时必须 `device="cpu"`，否则会尝试自动安装 `onnxruntime-gpu`（联网、很慢）。
- `06` 用的是合成平移视频，只验证"能跑通 + 能出 ID"，不代表真实跟踪效果。
