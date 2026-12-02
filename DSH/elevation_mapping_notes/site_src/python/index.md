# Python 接口

> 模块：`elevation_mapping_cupy.elevation_mapping`（核心）与 `elevation_mapping_cupy.plugins.plugin_manager`（插件框架）。

理解这套 API，最关键的是先分清三个对象：

| 对象 | 职责 | 一句话 |
| --- | --- | --- |
| `GridGeometry` | **几何元信息** | 地图多大、多细、中心在哪、朝向如何 |
| `ElevationMap` | **地图本体 + 全部运算** | 持有 `cupy` 数组，负责融合、移位、清理、取值 |
| `PluginManager` / `PluginBase` | **派生图层框架** | 按 YAML 加载插件，按需计算并缓存图层 |

## GridGeometry

```text
class GridGeometry(length_x: float, length_y: float, resolution: float,
                   center: ndarray, orientation: ndarray)
```

描述 GridMap 几何的轻量容器。

| 成员 | 类型 | 含义 |
| --- | --- | --- |
| `length_x` / `length_y` | float | 地图在 x/y 方向的长度（米） |
| `resolution` | float | 米/单元 |
| `center` | ndarray | 地图中心位置 |
| `orientation` | ndarray | 地图朝向 |
| `bounds_x` / `bounds_y` | `Tuple[float, float]` | x/y 方向边界（property） |
| `shape` | `Tuple[int, int]` | 栅格形状 `(行, 列)`（property） |

:::note
`shape` 是**属性**（property）而不是方法，直接用 `geom.shape`，不要加括号。
:::

## ElevationMap

```text
class ElevationMap(param: Parameter)
```

核心高程图类。构造时传入一个 `Parameter`（参数对象，通常由 ROS 参数服务器填充）。

### 生命周期与内存

| 方法 | 说明 |
| --- | --- |
| `__init__(param)` | 用参数对象初始化所有图层 |
| `initialize_map(points, method='cubic')` | 用一批点初始化地图；`method` 可选 `nearest` / `linear` / `cubic` |
| `compile_kernels()` | 编译所有属于该地图的 CUDA kernel（首次调用较慢，之后复用） |
| `clear()` | 清空高程图与语义图的**所有图层** |
| `trim_memory_pool()` | 释放 CuPy 分配器里当前未使用的缓存块 |

:::tip
`compile_kernels()` 一般在地图创建后调用一次。**不要每帧调用** —— 编译本身很贵；它的意义是把 kernel 编译开销从"第一帧"挪到"启动时"。
:::

### 地图移位（跟随机器人）

地图是**有限大小**的，机器人走动时必须"搬地图"：

| 方法 | 说明 |
| --- | --- |
| `get_center_position(position)` | 返回地图中心位置 |
| `move(delta_position)` | 按输入在三个轴上整体平移地图 |
| `move_to(position, R)` | 直接把地图移到绝对位置，并更新机器人旋转 |
| `shift_map_xy(delta_pixel)` | 按**像素（单元）**平移水平面 |
| `shift_map_z(delta_z)` | 沿竖直方向平移相关图层 |
| `pad_value(x, shift_value, idx=None, value=0.0)` | 按已移动量在 x/y 方向补边 |
| `shift_translation_to_map_center(t)` | 扣掉地图中心，得到点相对地图中心的平移 |

:::warning
移位会**丢弃移出边界的部分**。所以 `map_length` 要留足余量，且不要在机器人静止时频繁 `move_to`（会不断重采样，累积误差）。
:::

### 输入与融合

| 方法 | 说明 |
| --- | --- |
| `input_pointcloud(raw_points, channels, R, t, position_noise, orientation_noise, ...)` | 输入点云，把新观测融合进高程图 |
| `input_image(image, channels, R, t, K, ...)` | 用相机标定与位姿，把图像通道投影进地图 |
| `update_map_with_kernel(points_all, channels, R, t, position_noise, orientation_noise, source_stamp_ns=None)` | 用新观测更新地图（kernel 实现，内部主入口） |
| `update_variance()` | 给有效单元累加时间方差 |
| `update_time()` | 给 time 图层累加时间间隔 |
| `update_normal(dilated_map)` | 清空法向量图层，然后用膨胀后的地图做正态计算 |

`position_noise` / `orientation_noise` 就是"这次位姿有多不靠谱"，由里程计/状态估计给出，直接决定融合权重。

### 清理与几何

| 方法 | 说明 |
| --- | --- |
| `clear_overlap_map(t)` | 清理地图中心附近的重叠区域（多层楼场景） |
| `update_upper_bound_with_valid_elevation()` | 用有效高程过滤 `upper_bound` 与 `is_upper_bound` 图层 |
| `get_additive_mean_error()` | 返回加性平均误差（用于漂移补偿） |
| `get_polygon_traversability(polygon, result)` | 判断输入多边形是否可通行 |
| `get_untraversable_polygon(untraversable_polygon)` | 把不可通行多边形拷到输入参数里 |

### 读图层

| 方法 | 返回 |
| --- | --- |
| `get_elevation()` | elevation 图层 |
| `get_variance()` | variance 图层 |
| `get_traversability()` | traversability 图层 |
| `get_time()` | time 图层 |
| `get_observation_age()` | 距最近一次接受原始点云观测的秒数（向上取整） |
| `get_upper_bound()` / `get_is_upper_bound()` | 上界相关图层 |
| `get_normal_maps()` | 每个单元的三个法向分量 |
| `get_normal_ref(normal_x_data, normal_y_data, normal_z_data)` | 以引用方式取法向图 |
| `get_layer(name)` | 按名字取任意图层 |
| `get_map_with_name_ref(name, data)` | 按名字把图层加载到 `data` 里（零拷贝） |
| `exists_layer(name)` | 图层是否存在于高程图或语义图 |
| `list_layers()` | 返回所有图层名 |
| `export_layers(layer_names)` | 导出为 `Dict[str, ndarray]` |
| `set_full_map(fused_layers, raw_layers, geometry)` | 整体设置地图内容 |
| `apply_masked_replace(layer_data, mask, geometry)` | 按掩膜替换图层内容 |

### 发布前处理

| 方法 | 说明 |
| --- | --- |
| `process_map_for_publish(input_map, fill_nan=False, add_z=False, xp=cupy)` | 按 `fill_nan` / `add_z` 处理待发布的地图 |
| `copy_to_cpu(array, data, stream=None)` | 转 float32，若在 GPU 上则拷回 CPU |

:::tip
`add_z=True` 表示把"相对高度"加上地图中心的 z，变成**绝对高度**再发布。规划器通常要绝对高度，可视化则两者皆可。
:::

## PluginParams

```text
class PluginParams(name: str, layer_name: str, fill_nan: bool = False, is_height_layer: bool = False)
```

一个插件实例的配置。

| 字段 | 含义 |
| --- | --- |
| `name` | 插件配置里的名字（YAML 的 key） |
| `layer_name` | 输出图层名 |
| `fill_nan` | 发布前是否填充无效单元 |
| `is_height_layer` | 是否几何层（`False` 表示语义/评分层） |

## PluginBase

```text
class PluginBase(*args, **kwargs)     # ABC
```

所有插件的基类。子类实现 `__call__`，签名见 [[Plugins|usage/plugins.html]]。

| 方法 | 说明 |
| --- | --- |
| `get_layer_data(elevation_map, layer_names, plugin_layers, plugin_layer_names, semantic_layers, semantic_layer_names, name)` | 按名字从高程图/插件层/语义层里**取一份图层数据副本** |

## PluginManager

```text
class PluginManager(cell_n: int, resolution: float | None = None, ...)
```

插件的管理者。

| 方法 | 说明 |
| --- | --- |
| `init(plugin_params, extra_params)` | 按配置实例化插件 |
| `load_plugin_settings(file_path)` | 读插件 YAML |
| `get_layer_names()` | 所有（含派生）图层名 |
| `get_plugin_names()` | 所有插件名 |
| `reset_layers()` | 让缓存的插件图层失效，下次按需重算 |
| `get_plugin_index_with_name(name)` | 插件名 → 索引 |
| `get_layer_index_with_name(name)` | 图层名 → 索引 |
| `update_with_name(name, elevation_map, layer_names, semantic_map=None, ...)` | 计算指定插件的输出 |
| `get_map_with_name(name)` | 取出指定图层（`cupy.ndarray`） |
| `get_param_with_name(name)` | 取出插件的 `PluginParams` |

:::note
`reset_layers()` 配合"按地图代号缓存"使用：地图一旦更新，缓存作废，下次访问某个图层时才真正计算（**惰性求值**）。这也是为什么"没订阅者就不算"能省下大量时间。
:::

## 最小使用示例（不接 ROS）

```python
import cupy as cp
import numpy as np
from elevation_mapping_cupy.elevation_mapping import ElevationMap
from elevation_mapping_cupy.parameter import Parameter

param = Parameter()                 # 用默认参数（也可从 YAML 载入）
param.resolution = 0.1
param.map_length = 20.0

emap = ElevationMap(param)
emap.compile_kernels()

# 假设已有点云（N,3）与位姿
points = cp.asarray(np.random.rand(10000, 3).astype(np.float32))
R = cp.asarray(np.eye(3, dtype=np.float32))
t = cp.asarray(np.zeros(3, dtype=np.float32))

emap.input_pointcloud(points, channels=[], R=R, t=t,
                      position_noise=1e-3, orientation_noise=1e-3)

elevation = emap.get_elevation()      # cupy 数组
print(float(cp.nanmean(elevation)))
```
