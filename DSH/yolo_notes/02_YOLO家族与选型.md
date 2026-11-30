# 02 YOLO 家族与选型

> 对应官方：[模型总览](https://docs.ultralytics.com/zh/models/) · [YOLO26](https://docs.ultralytics.com/zh/models/yolo26/) · [YOLO11](https://docs.ultralytics.com/zh/models/yolo11/) · [YOLO12](https://docs.ultralytics.com/zh/models/yolo12/)
> 对应 datawhale：[鸟瞰 YOLO 系列](https://sxwqtaijh4.feishu.cn/docx/Yc40ddMGIo7nOyxSXVZc6KztnYd)（v1–v11 汇总与时间线）、第一卷各版本详解

## 1. 一句话版本史

| 版本 | 年份 | 谁做的 | 关键变化 | 今天还用它吗 |
| --- | --- | --- | --- | --- |
| YOLOv1 | 2015 | Redmon | 把检测变成**单次回归**：7×7 格子直接出框+类别 | 只用于理解思想（datawhale 有从零实现） |
| YOLOv2 / YOLO9000 | 2016 | Redmon | anchor、BN、多尺度训练、能检 9000 类 | 不用 |
| YOLOv3 | 2018 | Redmon | 多尺度 FPN 式三头、Darknet-53、logistic 分类 | 教学/嵌入式老项目 |
| YOLOv4 | 2020 | AlexeyAB | CSPDarknet、PANet、Mosaic、CIoU…"技巧大礼包" | 老 C 部署项目 |
| **YOLOv5** | 2020 | **Ultralytics** | 首个 PyTorch 工程化版本：`train.py`/`detect.py`、导出全家桶 | 大量存量项目；ultralytics 保留其结构定义，v5u 系列权重可直接 `YOLO()` 加载 |
| YOLOv6 | 2022 | 美团 | 工业部署导向（RepVGG 重参数化、量化友好） | 少 |
| YOLOv7 | 2022 | 学界（Wang 等，YOLOR 团队） | E-ELAN、辅助头、重参数化 | 竞赛/论文对比基线 |
| **YOLOv8** | 2023 | Ultralytics | **统一 API**（detect/seg/cls/pose）、anchor-free、C2f | 教程最多的一代，仍广泛使用 |
| YOLOv9 | 2024 | 学界（Wang 等，与 v7 同团队） | PGI + GELAN（可编程梯度信息） | 论文对比 |
| YOLOv10 | 2024 | 清华 | **NMS-free** 双标签分配、端到端 | 低延迟部署 |
| **YOLO11** | 2024-09 | Ultralytics | C3k2/SPPF 改进、参数更少精度更高 | **生产稳妥选择之一** |
| YOLO12 | 2025 | 社区 | 以**注意力**为核心（R-ELAN、区域注意力、FlashAttention） | 研究/基准；官方明说训练不稳、内存高、CPU 慢 |
| **YOLO26** | 2025→ | Ultralytics | **原生无 NMS**、去掉 DFL、MuSGD 优化器、渐进损失 + STAL、姿态用 RLE、新增**语义分割/深度**任务（论文 arXiv 2606.03748） | **当前默认，新项目首选** |

要点：

- **Ultralytics 只对自家系列（v5/v8/11/26）提供长期工程维护**，中间那些"v"多数是第三方工作。
- 8.4.x 的 `ultralytics/cfg/models/` 里同时带了 `v3 v5 v6 v8 v9 v10 11 12 26 rt-detr` 的**结构定义**，所以想复现老结构也能从 yaml 建（但预训练权重只有官方发布的那些）。
- 官方明确建议：**生产用 YOLO11 或 YOLO26**；YOLO12 只做研究。

## 2. 命名规则（记住这套就够）

```text
yolo <版本号> <尺寸字母> [-任务后缀].pt
   |            |             |
  26           n/s/m/l/x     -seg / -pose / -cls / -obb / -sem / -depth
```

- 尺寸：`n`(nano) < `s`(small) < `m`(medium) < `l`(large) < `x`(xlarge)。
- 后缀缺省 = **检测（detect）**。
- 任务可以从权重名推断，所以 CLI 里 `TASK` 常常可以省略。
- 特殊结构：`yolo26n-p2.yaml`（加 P2 小目标头）、`yolo26n-p6.yaml`（加 P6 大输入头）——**只有结构没有权重**，需要自己训。

## 3. 性能数字（COCO val，640 输入，官方表）

### 3.1 检测（`yolo26*.pt`）

| 模型 | mAP50-95 | mAP50-95 (e2e/无NMS) | CPU ONNX (ms) | T4 TensorRT (ms) | 参数 (M) | FLOPs (B) |
| --- | --- | --- | --- | --- | --- | --- |
| YOLO26n | 40.9 | 40.1 | **38.9** | **1.7** | **2.4** | **5.5** |
| YOLO26s | 48.6 | 47.8 | 87.2 | 2.5 | 9.5 | 20.9 |
| YOLO26m | 53.1 | 52.5 | 220.0 | 4.7 | 20.4 | 68.4 |
| YOLO26l | 55.0 | 54.4 | 286.2 | 6.2 | 24.8 | 86.8 |
| YOLO26x | **57.5** | **56.9** | 525.8 | 11.8 | 55.7 | 194.4 |

对比 YOLO11（同尺寸）：`n` 39.5→40.9，`s` 47.0→48.6，`m` 51.5→53.1，`l` 53.4→55.0，`x` 54.7→57.5；参数几乎不变，**CPU 推理快约 30–40%**（26n 38.9ms vs 11n 56.1ms）。

### 3.2 YOLO11 检测（要跟老项目对齐时用）

| 模型 | mAP50-95 | CPU ONNX (ms) | T4 TRT (ms) | 参数 (M) | FLOPs (B) |
| --- | --- | --- | --- | --- | --- |
| YOLO11n | 39.5 | 56.1 | 1.5 | 2.6 | 6.5 |
| YOLO11s | 47.0 | 90.0 | 2.5 | 9.4 | 21.6 |
| YOLO11m | 51.5 | 183.2 | 4.7 | 20.1 | 68.1 |
| YOLO11l | 53.4 | 238.6 | 6.2 | 25.3 | 87.2 |
| YOLO11x | 54.7 | 462.8 | 11.3 | 56.9 | 195.3 |

> 注意这些是**同尺寸对比**。跨尺寸比（比如 11s 打 26n）没有意义。

## 4. 指标怎么读（别只看 mAP）

| 指标 | 含义 | 什么时候看 |
| --- | --- | --- |
| **P**（Precision） | 报出来的框里有多少是对的 | 误检代价高（安防、质检） |
| **R**（Recall） | 真实目标里抓到了多少 | 漏检代价高（医疗、缺陷） |
| **F1** | P、R 的调和平均 | 单一平衡指标 |
| **mAP50** | IoU=0.5 时各类 AP 平均 | 只看"有没有框住"，偏松 |
| **mAP50-95** | IoU 0.5:0.05:0.95 十个阈值平均 | **主指标**，反映定位精度 |
| 参数量 / FLOPs | 模型大小与计算量 | 选边缘设备模型 |
| CPU/T4 延迟 | 真实速度 | 部署前必看 |

关键：**mAP50 高但 mAP50-95 低** = 框得"大概对但不够紧"；这时候加 `imgsz`、改 anchor-free 头、提高标注质量比换大模型有效。

## 5. 选型决策表

| 场景 | 建议 | 理由 |
| --- | --- | --- |
| 第一次学 / 跑通流程 | `yolo26n.pt` | 权重 5 MB，CPU 也能跑 |
| 想抄教程、跟视频 | `yolov8n/s.pt` 或 `yolo11n.pt` | 网上 90% 教程是 v8 |
| 服务器 GPU，追求精度 | `yolo26l.pt` / `yolo26x.pt` | mAP 最高 |
| 边缘盒子 / Jetson / 树莓派 | `yolo26n/s`，导出 ONNX/TensorRT/OpenVINO | CPU 优化明显 |
| 需要"端到端、不要 NMS" | YOLO26 + `nms=False` 导出 → `(1,300,6)` | 少一次后处理，部署简单 |
| 密集小目标（航拍、面板缺陷） | `yolo26*-p2.yaml`（P2 头）+ 大 imgsz + 切片推理（[09](09_实战复盘_自定义数据集.md)） | P2 多一层高分辨率特征 |
| 旋转框（遥感、文档、货架） | `yolo26*-obb.pt` | 见 [08](08_跟踪与多任务.md) |
| 只要类别不要框 | `yolo26*-cls.pt` | 更快更准 |
| 要每像素类别 | `yolo26*-seg.pt`（实例）/ `yolo26*-sem.pt`（语义） | |
| 要人体关键点 | `yolo26*-pose.pt` | YOLO26 用 RLE，AP 提升明显 |
| 需要单目深度 | `yolo26*-depth.pt` | 新增任务 |
| 研究注意力架构 | `yolo12*.pt` 或 `YOLO("yolo12n.yaml")` | 官方不推荐生产 |

## 6. 许可证（很容易忽略，但会出事）

| 组件 | 许可 | 意味着 |
| --- | --- | --- |
| Ultralytics 代码/权重（v8、11、26 等） | **AGPL-3.0**（另有企业许可） | 提供网络服务或分发产品通常要开源你的整个项目，否则买商业授权 |
| YOLOv5（Ultralytics） | 同样 AGPL-3.0 | 同上 |
| 部分第三方实现（如某些 YOLOX/PP-YOLOE） | Apache-2.0 | 商用更宽松 |
| 数据集（COCO 图像部分） | 各自许可（常见 CC BY 4.0 / 研究限用） | 商用前单独核对 |

> 一句话：**公司项目先看 `LICENSE`，AGPL 不是"随便用"**。需要闭源商用就买 Ultralytics Enterprise License，或换 Apache 系实现。

## 7. YOLO26 到底新在哪（一眼版）

| 特性 | 以往 | YOLO26 |
| --- | --- | --- |
| 后处理 | 必须 NMS | 一对一头**可选无 NMS**（`nms=False`） |
| 框回归 | DFL（分布焦点损失，输出复杂） | **去掉 DFL**，直接回归，导出更简单 |
| 优化器 | SGD / AdamW | **MuSGD**（Muon + SGD 混合） |
| 标签分配 | TAL | TAL + **STAL**（小目标感知） |
| 损失调度 | 固定权重 | **Progressive Loss**（逐步把监督压到推理用的头上） |
| 姿态 | 直接回归关键点 | **RLE**（残差对数似然估计） |
| 任务面 | detect/seg/cls/pose/obb | 再加 **semantic 语义分割** 与 **depth 深度** |

对应到代码，你几乎什么都不用改——`YOLO("yolo26n.pt")` 用法与 v8/11 完全一致；差别体现在**导出产物**和**精度/速度**上。
