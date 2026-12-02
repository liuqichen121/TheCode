# 语义

高程图里也可以带**语义信息**。在 ROS2 分支上，这个工作流由两部分组成：

1. `elevation_mapping_cupy` 内部的**语义融合**；
2. **语义输入的生产者** —— 仓库内的 `semantic_sensor` 包，或外部视觉模型。

## 高程图里的语义融合

语义输入在机器人传感器 YAML 的 `subscribers` 段配置。每个订阅者可以定义**通道名**和**每通道的融合模式**。

- **通道列表（channel list）** 把进来的语义通道映射到地图图层；
- **融合列表（fusion list）** 定义每个通道如何融合进持久地图。

### 支持的融合模式

| 模式 | 做什么 | 适用 |
| --- | --- | --- |
| `average` | 当前单元值与新观测值做加权平均 | 稠密语义特征 |
| `bayesian_inference` | 高斯贝叶斯融合，把上一次的后验当作这一次的先验 | 连续语义特征 |
| `class_average` | 逐单元平均类别得分，忽略未初始化单元 | 类别概率 |
| `class_bayesian` | 在类别分布上做贝叶斯融合（Dirichlet 先验） | 类别概率 |
| `color` | 融合打包的 RGB 通道 | RGB 外观图层 |

:::tip
怎么选？

- 值域是**连续实数**（如粗糙度、摩擦系数）→ `average` 或 `bayesian_inference`；
- 值域是**类别概率**（softmax 输出，和为 1）→ `class_average` 或 `class_bayesian`；
- 只是想在地图上"看到颜色" → `color`。

`bayesian_*` 比 `*_average` 更适合**多次观测累积**：平均会被单次离群值永久拖偏，贝叶斯会随着观测增多逐渐收敛。
:::

## 语义输入的生产者

传感器并不总是直接输出语义通道。仓库内的 `semantic_sensor` 包提供两个可 launch 的生产者：

| launch | 产物 |
| --- | --- |
| `semantic_pointcloud.launch.py` | 多通道点云 |
| `semantic_image.launch.py` | 语义图像通道 + `ChannelInfo` 元数据 |

支持的端到端 ROS 2 示例：

```bash
ros2 launch elevation_mapping_cupy turtlesim_semantic_pointcloud_example.launch.py
```

```bash
ros2 launch elevation_mapping_cupy turtlesim_semantic_image_example.launch.py
```

## 数据流全貌

```text
  图像 ──► 视觉模型 ──► 语义图像 + ChannelInfo ─┐
                                                ├─► 按 fusion 模式融合 ──► 地图图层
  点云 ──► semantic_sensor ──► 多通道点云 ──────┘
                                                │
                                                └─► 插件派生层（可通行性、可视化）
```

:::note
融合模式是**逐通道**配置的，所以同一张地图里可以同时有：`elevation`（几何）、`rgb`（颜色）、`grass_prob`（类概率，`class_bayesian`）、`roughness`（连续值，`bayesian_inference`）。这也是它叫"多模态高程图（MEM）"的原因。
:::
