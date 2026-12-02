# ROS 2 Jazzy v2.2.0 发布说明

## 发布目标

本页描述 `ros2` 分支的 **v2.2.0** 版本。

- ROS 发行版：**Jazzy**
- 涉及包：
  - `elevation_map_msgs` 2.2.0
  - `elevation_mapping_cupy` 2.2.0
  - `semantic_sensor` 2.2.0

## 亮点

### 正确性

- 用**精确的欧氏距离**实现替换了原先错误的膨胀距离与跨行环绕（row-wrapping）行为；
- 恢复 **float32** 点几何，并加入 NaN/Inf 的早期剔除；
- 用**不可变快照 + 提案缓冲 + 逐单元确定性收尾**，消除了"融合结果依赖点顺序"和可见性竞争（race）；
- 用**精确的 2D 栅格 DDA 遍历**替换固定步长的可见性采样；
- 修复了 min-filter 的缓冲区别名（aliasing）问题，以及 `PointCloud2` 的行填充（row padding）处理。

### 吞吐

- 复用建图缓冲，去掉多余的归约、地图读取和主机同步；
- 按"地图代号（generation）"缓存插件结果，min-filter 使用 ping-pong 缓冲；
- 直接编码连续的 float32 字节，降低 GridMap 消息构造开销；
- **没有订阅者的发布者跳过地图构造**；
- 切换到 CuPy 的设备内存池，并把周期性裁剪改成按需（opt-in）；
- 把 GridMap 2.2.2 固定为 CI 源码依赖，使 GPU 测试镜像针对其自身的 ROS 2 中间件 ABI 构建消息支持。

## 实测结果

测量条件：**NVIDIA RTX 4090**，30 次预热，200 次测量迭代，3 个独立进程。表中数值是**每次运行 p95 的中位数**。

| 项目 | 改进 |
| --- | --- |
| 核心建图回调 p95（确定性 10k–100k 点的点云） | **提升 55.3%–64.2%** |
| 进程内 ROS 回调 + 六层 filtered GridMap 准备 | **提升 26.3%–65.8%** |
| 大半径 602×602 膨胀 | 8.704 ms → **0.590 ms**（p95） |
| 600×600 单层 GridMap 消息 | 10.80 ms → **0.90 ms**（p95） |

:::note
等价的确定性收尾器也在 **CuPy RawKernel** 与 **NVIDIA Warp** 上做了基准。Warp 没有带来可复现的 p95 收益，所以本次发布**没有**把 Warp 加为依赖。

完整方法与机器可读结果见 `docs/development/elevation_mapping_gpu_optimization.md` 和 `benchmarks/results/rtx4090_20260720_summary.json`。
:::

## 验证

在隔离的 ROS 2 Jazzy GPU 工作空间中完成验证：

- **126** 个 GPU 单元测试通过；
- **77** 个 colcon 测试通过，无 error / failure / skip；
- TF/GridMap 集成、save/load 服务、合成数据 demo launch 全部通过。

## 读这份发布说明能学到什么

这份 changelog 其实是很好的"**GPU 建图性能优化案例**"，四个手法值得记住：

1. **确定性优先**：靠"不可变快照 + 固定收尾顺序"消灭并行竞争，比加锁更可扩展；
2. **少一次主机↔设备同步 = 少几十微秒**：把能留在 GPU 上的计算都留在 GPU 上；
3. **消息构造是真开销**：600×600 单层消息从 10.8 ms 降到 0.9 ms —— 序列化往往比算法本身更贵；
4. **没有订阅者就别干活**：跳过无人订阅的发布者，白拿的优化。
