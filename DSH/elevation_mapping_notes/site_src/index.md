# Elevation Mapping CuPy

面向 **ROS 2 Jazzy** 的实时、GPU 加速高程图（elevation mapping）建图栈。

本文档对应持续维护的 `ros2` 分支；传统的 ROS 1 版本留在 `main` 分支。

## 特性亮点

- 基于 **CuPy** 的 GPU 加速高程图更新；
- 支持**几何、RGB、语义图像、语义点云**四类融合；
- 提供 ROS 2 launch 文件、GridMap 服务、GPU 集成测试；
- 融合过程**确定性**（同样输入 → 同样输出），并有可复现的性能基准。

## 从这里开始

- [[Introduction|getting_started/introduction.html]] —— 分支范围、地图输入、支持的功能
- [[Installation|getting_started/installation.html]] —— ROS 2 Jazzy 下的安装与编译
- [[Tutorial|getting_started/tutorial.html]] —— 启动节点、TurtleBot3 示例、语义示例
- [[ROS 2 Jazzy v2.2.0 Release|release_notes/jazzy_release.html]] —— 发布状态与验证摘要

:::note
旧的**平面分割（plane-segmentation）**栈不属于当前 ROS 2 工作空间。本分支支持的范围是 **Python/CuPy 高程图管线 + 恢复的 `semantic_sensor` 包**。
:::

## 引用

如果你在论文/项目里用到 `elevation_mapping_cupy`，请引用：

:::tip
**Elevation Mapping for Locomotion and Navigation using GPU**（IROS 2022）

Takahiro Miki, Lorenz Wellhausen, Ruben Grandia, Fabian Jenelten, Timon Homberger, Marco Hutter
:::

```bibtex
@misc{mikielevation2022,
    doi = {10.48550/ARXIV.2204.12876},
    author = {Miki, Takahiro and Wellhausen, Lorenz and Grandia, Ruben and Jenelten, Fabian and Homberger, Timon and Hutter, Marco},
    keywords = {Robotics (cs.RO), FOS: Computer and information sciences},
    title = {Elevation Mapping for Locomotion and Navigation using GPU},
    publisher = {International Conference on Intelligent Robots and Systems (IROS)},
    year = {2022},
}
```

如果用到**颜色层或语义层**（多模态高程图），请额外引用：

:::tip
**MEM: Multi-Modal Elevation Mapping for Robotics and Learning**（IROS 2023）

Gian Erni, Jonas Frey, Takahiro Miki, Matias Mattamala, Marco Hutter
:::

```bibtex
@misc{Erni2023-bs,
    title = "{MEM}: {Multi-Modal} Elevation Mapping for Robotics and Learning",
    author = "Erni, Gian and Frey, Jonas and Miki, Takahiro and Mattamala, Matias and Hutter, Marco",
    publisher = {International Conference on Intelligent Robots and Systems (IROS)},
    year = {2023},
}
```
