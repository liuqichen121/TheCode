# 简介

`elevation_mapping_cupy` 是一个面向 ROS 2 的 **GPU 加速高程图建图栈**。它把几何输入（以及可选的语义输入）融合成一张栅格地图（grid map），再发布给规划器、可视化工具和下游感知模块。

本文档描述面向 **ROS 2 Jazzy** 的官方 `ros2` 分支；`main` 分支仍是传统 ROS 1 线。

## 本分支覆盖什么

- 用 Python 实现的核心高程图，地图更新由 **CuPy** 在 GPU 上完成；
- **点云融合**、**图像融合**、**基于插件的后处理**；
- 通过仓库内的 `semantic_sensor` 包做**语义融合**；
- **TurtleBot3 示例 launch** 与集成测试（已在 ROS 2 Jazzy 上验证）。

**不在**本 ROS 2 发行版支持范围内的：

- 历史上的 ROS 1 / catkin 工作流；
- 旧的平面分割栈；
- 实验性的 `ros2_cpp` 分支。

## 真实应用

这个包被用在多种高难度运动与探索场景中，从地下环境导航到多模态地形感知：

- **DARPA Subterranean Challenge**：Team CERBERUS 使用了本包；
- **ESA / ESRIC Space Resources Challenge**：用于行星模拟环境下的科学探索（多足机器人团队）。

## 核心特性

| 特性 | 解决什么问题 |
| --- | --- |
| **高度漂移补偿**（Height Drift Compensation） | 状态估计的漂移会让地图产生"重影/错层"，补偿后地形表达更准 |
| **可见性清理与伪影剔除**（Visibility Cleanup / Artifact Removal） | 用射线投射 + 排除区，去掉"虚影"并正确处理悬空障碍 |
| **基于学习的可通行性滤波** | 用局部几何评估地形可通行性，服务路径规划与导航 |
| **多模态高程图（MEM）框架** | 几何、语义、RGB 等信息可以无缝接入同一张地图的不同图层 |
| **GPU 加速** | 大数据结构的实时处理（这是能上机器人的前提） |

## 总览

多模态高程图的结构可以概括为一条流水线：

```text
多模态图像 / 点云
        │  按传感器位姿（TF）投影
        ▼
   与栅格单元关联（cell association）
        │
        ▼
   每个通道 → 融合进对应的地图图层（layer）
        │
        ▼
   插件处理（可选）→ 派生图层（可通行性、语义可视化……）
        │
        ▼
   GridMap 消息发布
```

## 订阅的话题

订阅者在 **robot setup YAML 的 `subscribers` 段**里配置。参考配置见 `elevation_mapping_cupy/config/core/example_setup.yaml`。

| 话题 | 类型 | 说明 |
| --- | --- | --- |
| `/<point_cloud_topic>` | `sensor_msgs/msg/PointCloud2` | 点云。可以带 RGB、intensity、语义等额外通道 |
| `/<image_topic>` | `sensor_msgs/msg/Image` | 图像。可以是 RGB、语义概率图或特征图 |
| `/<camera_info>` | `sensor_msgs/msg/CameraInfo` | 相机内参，用于把图像空间的更新投影到地图上 |
| `/<channel_info>` | `elevation_map_msgs/msg/ChannelInfo` | **可选**的通道元数据，用于把图像通道与地图图层对应起来 |
| `/tf`、`/tf_static` | ROS 2 TF | 变换树，用来把传感器观测放到地图坐标系 |

## 发布的话题

发布者在 **robot setup YAML 的 `publishers` 段**里配置。每个发布者要指定：话题名、图层列表（`layers`）、用于有效单元处理的 `basic_layers` 子集、输出频率 `fps`。

```yaml
publishers:
  your_topic_name:
    layers: ['list_of_layer_names', 'layer1', 'layer2']
    basic_layers: ['list of basic layers', 'layer1']
    fps: 5.0
```

| 话题 | 类型 | 说明 |
| --- | --- | --- |
| `elevation_map_raw` | `grid_map_msgs/msg/GridMap` | 完整高程图 |
| `elevation_map_recordable` | `grid_map_msgs/msg/GridMap` | 完整高程图，更新频率更低，用于可视化与记录 |
| `elevation_map_filter` | `grid_map_msgs/msg/GridMap` | 经过插件过滤后的地图 |

:::note
`layers` 决定"这个 topic 里装哪些图层"，`basic_layers` 决定"哪些图层参与有效单元（valid cell）的判定"。分开发布可以显著降低带宽：可视化只要低帧率的 `recordable`，规划器只要它关心的几层。
:::

## 语义支持

语义工作流分两步：

1. 视觉模型或语义传感器节点产出**语义通道 / 特征通道**；
2. `elevation_mapping_cupy` 按配置的**融合模式**把这些通道融合进地图图层。

本分支支持两个语义入口：

- **语义图像融合**：图像 topic + `ChannelInfo` 元数据；
- **语义点云融合**：由 `semantic_sensor` 生成的多通道点云。

详见 [[Semantics|usage/semantics.html]]。
