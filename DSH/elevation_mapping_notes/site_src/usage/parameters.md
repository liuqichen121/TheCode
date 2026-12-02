# 参数

受支持的启动方式使用**两个 YAML 文件**：

1. **核心参数**（地图分辨率/尺寸、kernel、服务、开关）；
2. **机器人/场景文件**（`subscribers` + `publishers`）。

## 核心参数

```yaml
/elevation_mapping_node:
  ros__parameters:
    #### 基础参数 ########
    drift_compensation_variance_inlier: 0.1
    checker_layer: 'elevation'                # 用于检查单元有效性的图层名
    initialized_variance: 10.0                # 每个单元的初始方差
    resolution: 0.1                           # 分辨率（米/单元）
    map_length: 20.0                          # 地图尺寸（米）
    sensor_noise_factor: 0.05                 # 点噪声 ≈ 系数 × range^2（range^2 = x²+y²+z²）
    mahalanobis_thresh: 2.0                   # 超过该距离的点视为外点
    outlier_variance: 0.01                    # 外点时给该单元加上的方差
    max_drift: 0.1                            # 只有漂移小于该值才做漂移补偿（安全阀）
    drift_compensation_alpha: 0.1             # 漂移补偿的平滑系数
    time_variance: 0.0001                     # 每次 update_variance 时累加
    max_variance: 100.0                       # 单元方差上限
    initial_variance: 1000.0                  # 单元初始方差
    traversability_inlier: 0.9                # 可通行性高于该值的单元参与漂移补偿
    dilation_size: 3                          # 可通行性滤波前的膨胀核
    wall_num_thresh: 20                       # 点数超过该值时，只用更高的点来做墙（让墙更锐利）
    min_height_drift_cnt: 100                 # 有效单元数超过该值才做漂移补偿
    position_noise_thresh: 0.01               # 位置变化超过该值触发漂移补偿
    orientation_noise_thresh: 0.01            # 姿态变化超过该值触发漂移补偿
    position_lowpass_alpha: 0.2               # 检测运动用的低通系数
    orientation_lowpass_alpha: 0.2
    min_valid_distance: 0.1                   # 距离短于该值的点被过滤
    max_height_range: 10.5                    # 高于传感器该值的点被过滤（屏蔽天花板）
    ramped_height_range_a: 0.3                # 若 z > max(d-b,0)*a + c 则丢弃
    ramped_height_range_b: 1.0
    ramped_height_range_c: 0.2
    update_variance_fps: 5.0                  # 方差更新频率
    update_pose_fps: 10.0                     # 位姿更新与地图中心平移频率
    time_interval: 0.1                        # time 图层的更新间隔
    map_acquire_fps: 5.0                      # 从 GPU 显存取回原始地图的频率
    publish_statistics_fps: 1.0               # 统计话题发布频率
    recordable_fps: 3.0                       # 点云记录频率
    enable_normal_arrow_publishing: false

    masked_replace_service_mask_layer_name: 'mask'
    save_map_default_topic: 'elevation_map'
    save_map_storage_id: 'mcap'
    service_namespace: '/elevation_mapping_cupy'

    max_ray_length: 10.0                      # 射线追踪最大长度
    cleanup_step: 0.1                         # 可见性清理时从有效性图层扣除的步长
    cleanup_cos_thresh: 0.1                   # 可见性清理的余弦阈值

    safe_thresh: 0.7                          # 可通行性低于该值记为不安全单元
    safe_min_thresh: 0.4                      # 多边形内出现更低值则判为不安全
    max_unsafe_n: 10                          # 不安全单元超过该数量则多边形不安全

    overlap_clear_range_xy: 4.0               # 重叠区域清理的 xy 范围 [m]（多层楼场景）
    overlap_clear_range_z: 2.0                # 重叠区域清理的 z 范围 [m]，超出即清空

    # 默认坐标系（可被机器人专属配置覆盖）
    map_frame: 'odom'                         # 里程计所在的坐标系
    base_frame: 'base_link'                   # 机器人基座坐标系（地图中心）
    corrected_map_frame: 'odom'

    #### 功能开关 ########
    enable_edge_sharpen: true
    enable_visibility_cleanup: true
    enable_drift_compensation: true
    enable_overlap_clearance: true
    enable_pointcloud_publishing: false
    enable_drift_corrected_TF_publishing: false

    #### 可通行性滤波 ########
    use_chainer: false                        # false → 使用 PyTorch（GPU）后端

    #### Upper bound ########
    use_only_above_for_upper_bound: false

    #### 初始化器 ########
    initialize_method: 'linear'               # 'nearest' / 'linear' / 'cubic'
    initialize_frame_id: ['base_link']        # 用哪个 TF 初始化，会在其周围生成方形区域
    initialize_tf_offset: [0.0]               # 可选 z 偏移（与上一项等长）
    dilation_size_initialize: 2               # 初始化后的膨胀尺寸
    initialize_tf_grid_size: 1.0              # TF 数量 > 3 时不生效
    use_initializer_at_start: true            # 节点启动时是否执行初始化
```

:::tip
**先只改这四个**：`resolution`、`map_length`、`map_frame`/`base_frame`、`max_height_range`。其余参数用默认值通常就能跑起来；出问题再针对性调（见下方"参数速查"）。
:::

## Golden-Path 配置（合成数据演示）

最小可跑配置：

```yaml
/elevation_mapping_node:
  ros__parameters:
    # 坐标系（必须与合成数据发布端一致）
    map_frame: "map"
    base_frame: "base_link"
    corrected_map_frame: "map"

    # 一路确定性点云输入（受支持范围内不做图像/语义融合）
    subscribers:
      depth:
        topic_name: "/camera/depth/points"
        data_type: "pointcloud"

    # 一路输出，给 RViz 和测试用
    publishers:
      elevation_map:
        layers: ["elevation", "variance", "traversability"]
        basic_layers: ["elevation"]
        fps: 10.0
```

## 机器人配置示例（Menzi）

```yaml
/elevation_mapping_node:
  ros__parameters:
    subscribers:
      front_cam:
        topic_name: '/ouster_points_self_filtered'
        data_type: pointcloud

    publishers:
      elevation_map_raw:
        layers: ['elevation', 'traversability', 'variance']
        basic_layers: ['elevation']
        fps: 5.0
      elevation_map_filter:
        layers: ['min_filter', 'smooth', 'near_base_filtered', 'despiked', 'inpaint', 'elevation']
        basic_layers: ['min_filter', 'smooth', 'near_base_filtered', 'despiked', 'inpaint']
        fps: 3.0
```

## 插件配置

下面是 Menzi 的完整清洗链（逐段注释说明为什么这么排）：

```yaml
# min_filter 用小值填充无效单元的邻域
min_filter:
  enable: True
  fill_nan: False
  is_height_layer: True
  layer_name: "min_filter"
  extra_params:
    dilation_size: 1
    iteration_n: 30

# 平滑
smooth_filter:
  enable: True
  fill_nan: False
  is_height_layer: True
  layer_name: "smooth"
  extra_params:
    input_layer_name: "min_filter"

# 在去尖刺之前，先剔除机器人附近的"高于基座"的回波。
# 这是给以 BASE 为中心的挖掘场景准备的：天气/粉尘会产生悬浮点，
# 这些点会挡住后续对地面的观测。
near_base_height_filter:
  enable: True
  fill_nan: False
  is_height_layer: True
  layer_name: "near_base_filtered"
  extra_params:
    input_layer_name: "elevation"
    radius_m: 4.0
    max_allowed_height_m: 0.5

# 在修补之前去掉孤立的向上尖刺。刻意做成非对称：
# 只削向上的 1~数个单元的小塔，保留向下的沟。
positive_spike_filter:
  enable: True
  fill_nan: False
  is_height_layer: True
  layer_name: "despiked_coarse"
  extra_params:
    input_layer_name: "near_base_filtered"
    median_filter_size: 5
    spike_height_diff_m: 0.35
    support_height_tolerance_m: 0.12
    max_support_neighbor_count: 1
    max_component_cells: 4

# 第二遍更窄的清理，抓粗滤之后残留的、铲斗局部的小凸起，
# 同时保留有支撑的墙面。
positive_spike_filter_cleanup:
  type: "positive_spike_filter"
  enable: True
  fill_nan: False
  is_height_layer: True
  layer_name: "despiked"
  extra_params:
    input_layer_name: "despiked_coarse"
    median_filter_size: 3
    spike_height_diff_m: 0.08
    support_height_tolerance_m: 0.02
    max_support_neighbor_count: 1
    max_component_cells: 2
    edge_invalid_neighbor_count_min: 3
    edge_peak_diff_m: 0.12
    edge_similarity_tolerance_m: 0.05
    edge_max_similar_neighbor_count: 1

# 修补清洗后的表面，让下游挖掘仍能填洞，但不会把刚剔除的尖刺重新引回来。
inpainting:
  enable: True
  fill_nan: False
  is_height_layer: True
  layer_name: "inpaint"
  extra_params:
    method: "telea"                 # telea 或 ns
    input_layer_name: "despiked"
    max_hole_area: 25               # 0.1 m 分辨率下约 5x5 个单元
    fill_border_holes: False        # 与边界连通的无效区保持 unknown

erosion:
  enable: True
  fill_nan: False
  is_height_layer: False
  layer_name: "erosion"
  extra_params:
    input_layer_name: "traversability"
    dilation_size: 3
    iteration_n: 20
    reverse: True
```

## 参数速查：症状 → 该调哪个

| 症状 | 先看这些参数 |
| --- | --- |
| 地图太小/机器人走出地图 | `map_length`、`overlap_clear_range_xy` |
| 地形太粗糙、锯齿明显 | `resolution`（减小）、`sensor_noise_factor`、`mahalanobis_thresh` |
| 地面"漂浮"着散点 | `sensor_noise_factor` ↑、`mahalanobis_thresh` ↓、`min_valid_distance` ↑ |
| 天花板/横梁混进地图 | `max_height_range`、`ramped_height_range_*` |
| 上下楼梯时地图错层 | `enable_overlap_clearance`、`overlap_clear_range_z` |
| 地图随里程计漂移 | `enable_drift_compensation`、`max_drift`、`min_height_drift_cnt` |
| 障碍物边缘被"磨平" | `dilation_size` ↓、`enable_edge_sharpen` |
| 可通行区域太保守（路走不过去） | `erosion` 的 `iteration_n` ↓、`safe_thresh` ↓ |
| 可通行区域太激进（撞墙） | `erosion` 的 `iteration_n` ↑、`safe_min_thresh` ↑ |
| CPU 占用高、帧率低 | `update_pose_fps`、`map_acquire_fps`、`publish_statistics_fps` ↓、`resolution` ↑ |
