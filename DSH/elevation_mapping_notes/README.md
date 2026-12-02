# elevation_mapping_cupy 学习笔记

> 学习来源：<https://leggedrobotics.github.io/elevation_mapping_cupy/getting_started/introduction.html>（ETH Zurich Robotic Systems Lab 官方文档）
> 中文站点（同款式，可离线打开）：**[site/index.html](site/index.html)**
>
> 已完整翻译 9 个页面（Introduction / Installation / Tutorial / Plugins / Parameters / Semantics / Python API / Release Notes / 首页）。

---

## 目录

| 文件 | 内容 |
| --- | --- |
| [site/index.html](site/index.html) | **中文镜像站**（Sphinx Read the Docs 同款主题） |
| 本文件 | 学习笔记：它解决什么问题、算法怎么跑、参数怎么调、坑在哪 |

```bash
xdg-open /home/liuqichen121/TheCode/DSH/elevation_mapping_notes/site/index.html
```

---

## 1. 它在解决什么问题

腿足机器人要在**碎石、台阶、斜坡、植被**上走，必须知道"脚下和前方三米的地形长什么样"。

- 激光雷达/深度相机给的是**稀疏点云**（一帧几万点，还可能带噪声、外点）；
- 规划器要的是**稠密的、有置信度的 2.5D 高度图**（每 5–10 cm 一个格子，每格有高度 + 方差）；
- 两者之间缺的就是**高程图（elevation map）**。

`elevation_mapping_cupy` 就是做这一步的：**把点云/图像融合成一张带不确定度的栅格高度图**，并发布成 `grid_map_msgs/GridMap`。

## 2. 核心思想（比 API 重要）

### 2.1 每个格子是一个高斯分布

每个栅格单元存 `(h, σ²)`：高度估计和它的方差。融合新观测时：

```text
新观测 (h_new, σ_new²)
        │
        ├─ 马氏距离检验：|h_new - h| / sqrt(σ² + σ_new²) > mahalanobis_thresh → 外点
        │
        └─ 内点 → 卡尔曼式加权融合：
              w = σ² / (σ² + σ_new²)
              h ← h + w (h_new - h)
              σ² ← (1 - w) σ²
```

这就是为什么参数里有 `mahalanobis_thresh`、`sensor_noise_factor`、`max_variance`、`time_variance`：**它们全在控制这个高斯**。

`sensor_noise_factor × range²` 描述"点越远越不准"（深度相机/激光的物理特性），所以远处点的 `σ_new` 大，融合时权重小。

### 2.2 为什么要方差图层

- 规划器可以**绕开不确定区域**（σ 大 = 没看清，别踩）；
- `time` 图层 + `observation_age` 让规划知道"这块地形多久没更新了"（动态障碍）。
- 可通行性滤波器把 `(高度, 方差, 法向量)` 喂进网络 → `traversability` 图层。

### 2.3 漂移补偿（这是它能上真机的关键）

状态估计（里程计/IMU/leg odometry）一定会漂。漂了以后新帧点云会和旧地图**错位**，地图上出现"重影"和假台阶。

做法：

1. 用当前地图和新的点云估计一个**小位移**（`get_additive_mean_error`）；
2. 若 `|drift| < max_drift`（默认 0.1 m，安全阀），按 `drift_compensation_alpha` 平滑地修正整个地图；
3. 只在**足够多有效单元**（`min_height_drift_cnt`）且**机器人确实动了**（`position_noise_thresh`）时才做。

> 这就是为什么参数里有一堆 `*_noise_thresh` / `*_lowpass_alpha`：它们用来判断"是机器人动了，还是估计漂了"。

### 2.4 可见性清理（Visibility Cleanup）

地图是"叠加"出来的，旧观测永远留在那里。一个动态障碍走开后，地图上仍然有个凸起 —— 这是"伪影"。

解决：**从传感器位置向每个格子射线投射**（ray casting）。如果射线穿过了某个格子到达更远处，说明那一格当时是空的 → 把它标为无效。

参数：`max_ray_length`、`cleanup_step`、`cleanup_cos_thresh`、`enable_visibility_cleanup`。

### 2.5 多模态（MEM）：不止高度

同一套栅格可以挂很多图层：

| 图层 | 来源 | 融合模式 |
| --- | --- | --- |
| `elevation` | 点云 z | 高斯融合 |
| `variance` | 融合过程 | 自动 |
| `traversability` | 插件/网络 | — |
| `rgb` | 相机图像 | `color` |
| `grass_prob` 等 | 语义模型 | `class_bayesian` / `class_average` |
| `roughness` 等 | 特征 | `average` / `bayesian_inference` |

## 3. 数据流（跑起来之后发生了什么）

```text
点云 (PointCloud2)                图像 (Image) + CameraInfo
      │                                  │
      │  TF: sensor → map                │  TF + 内参投影
      ▼                                  ▼
┌─────────────────────────────────────────────────┐
│  ElevationMap.input_pointcloud / input_image    │
│    · 坐标变换到 map 系                          │
│    · 距离/高度过滤 (min_valid_distance,         │
│      max_height_range, ramped_height_range_*)   │
│    · 关联到栅格 + 高斯融合                       │
└───────────────────┬─────────────────────────────┘
                    │
        ┌───────────┴────────────┐
        ▼                        ▼
  漂移补偿 / 可见性清理      插件链（可选）
  重叠区清理                 min_filter → smooth → despike
                              → inpaint → erosion …
        └───────────┬────────────┘
                    ▼
        GridMap 发布（raw / recordable / filter）
                    │
                    ▼
              RViz / 规划器
```

## 4. 安装要点（Humble 之外，这是 Jazzy）

| 项 | 要求 | 说明 |
| --- | --- | --- |
| OS | **Ubuntu 24.04** | 对应 Jazzy |
| ROS | **Jazzy** | `main` 分支才是 ROS 1，别混 |
| GPU | NVIDIA + 正常驱动 | `nvidia-smi` 要能跑 |
| CUDA | **12.x 用户态** | 给 CuPy 用 |
| numpy | **< 2.0** | 必须，否则 CuPy/ABI 出问题 |

```bash
mkdir -p ~/ros2_ws/src && cd ~/ros2_ws/src
git clone -b ros2 https://github.com/leggedrobotics/elevation_mapping_cupy.git
source /opt/ros/jazzy/setup.bash
cd ~/ros2_ws
rosdep install --from-paths src --ignore-src --rosdistro jazzy -r -y \
  --skip-keys "cupy-cuda12x numpy_lessthan_2 simple-parsing"
python3 -m pip install "numpy<2.0.0" simple-parsing cupy-cuda12x
colcon build --symlink-install --packages-up-to semantic_sensor elevation_mapping_cupy \
  --cmake-args -DBUILD_TESTING=ON
source install/setup.bash
python3 -c "import cupy as cp; print(cp.cuda.runtime.getDeviceCount())"   # 应 > 0
```

## 5. 参数速查（按"症状"索引）

| 症状 | 参数 |
| --- | --- |
| 地图太小 / 走出边界 | `map_length` ↑、`overlap_clear_range_xy` |
| 地形锯齿、抖动 | `resolution` ↓、`sensor_noise_factor`、`mahalanobis_thresh` |
| 地面有漂浮散点 | `sensor_noise_factor` ↑、`mahalanobis_thresh` ↓、`min_valid_distance` ↑ |
| 天花板/横梁混进来 | `max_height_range`、`ramped_height_range_a/b/c` |
| 上下楼错层 | `enable_overlap_clearance`、`overlap_clear_range_z` |
| 地图整体漂移 | `enable_drift_compensation`、`max_drift`、`min_height_drift_cnt` |
| 障碍边缘被磨平 | `dilation_size` ↓、`enable_edge_sharpen` |
| 可通行区太保守 | `erosion.iteration_n` ↓、`safe_thresh` ↓ |
| 可通行区太激进（撞墙） | `erosion.iteration_n` ↑、`safe_min_thresh` ↑ |
| CPU 占用高 | `update_pose_fps`、`map_acquire_fps`、`publish_statistics_fps` ↓ |

**四个坐标必须一次搞对**：`map_frame`、`base_frame`、`corrected_map_frame`、以及订阅者的 `topic_name`。90% 的"地图不更新"是这四个错了。

## 6. 插件链设计（最值得学的工程经验）

Menzi 挖掘机器人的链：

```text
elevation
  → min_filter            填小洞（周围最小值）
  → smooth_filter         平滑
  → near_base_height_filter   剔除机器人附近凭空出现的悬浮点
  → positive_spike_filter     去掉孤立凸起（粗）
  → positive_spike_filter_cleanup  去掉孤立凸起（细）
  → inpainting            修补（只补内部小洞）
  → erosion               可通行性收边（等效机器人半径膨胀）
```

两条原则：

1. **顺序不能乱**：先修补会把尖刺一起抹平 → 必须"先去尖刺，后修补"。
2. **非对称**：只削向上的凸起，保留向下的沟（沟是地形，不是噪声）。

## 7. 性能：v2.2.0 优化给我们的启发

| 优化 | 效果 | 通用启示 |
| --- | --- | --- |
| 不可变快照 + 确定性收尾 | 消除竞争 | **确定性优先于锁** |
| 减少主机↔设备同步 | 回调 p95 ↓ 55–64% | 每次 `cp.asnumpy` 都是几十 µs |
| 直接编码连续 float32 字节构造消息 | 600×600 单层 10.8 ms → 0.9 ms | **序列化常比算法更贵** |
| 没有订阅者的发布者跳过构造 | 白拿 | 懒计算 |

## 8. 和其它笔记的关系

- 位姿从哪来 → [../kalman_study/](../kalman_study/)（状态估计/滤波）
- 语义图层从哪来 → [../yolo_notes/](../yolo_notes/)（检测/分割）、[../opencv_notes/](../opencv_notes/)（图像处理）
- 怎么在 ROS 2 里接起来 → [../ros2_notes/](../ros2_notes/)（topic/service/launch/参数）

## 9. 怎么改这个站

```
elevation_mapping_notes/
├── site/           ← 生成好的静态站（直接浏览器打开）
├── site_src/       ← 中文源稿（Markdown）
└── tools/build.py  ← 重新生成 site/*.html
```

```bash
cd /home/liuqichen121/TheCode/DSH/elevation_mapping_notes
python3 tools/build.py
```

## 10. 关于本站

- 主题、代码高亮、侧边栏沿用官方站的 `sphinx_rtd_theme` 资源，**离线可用**；
- 内容基于官方文档整理翻译；原文链接见每页顶部"查看原文"；
- Python API 页按"类 → 方法 → 用途"重排并加了中文说明，便于查阅。
