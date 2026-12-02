# 插件

你可以写自己的插件来处理高程图，并在输出的 `grid_map_msgs/msg/GridMap` 里**多发布一个派生图层**。

本页分两部分：**怎么写插件**、**已经有哪些插件**。

## 写一个插件

### 1. 建文件

在 `elevation_mapping_cupy/elevation_mapping_cupy/plugins/` 下新建 `example.py`：

```python
import cupy as cp
from typing import List
from .plugin_manager import PluginBase


class NameOfYourPlugin(PluginBase):
    def __init__(self, add_value: float = 1.0, **kwargs):
        super().__init__()
        self.add_value = float(add_value)

    def __call__(self,
                 elevation_map: cp.ndarray,
                 layer_names: List[str],
                 plugin_layers: cp.ndarray,
                 plugin_layer_names: List[str],
                 semantic_layers: cp.ndarray,
                 semantic_layer_names: List[str],
                 *args
                 ) -> cp.ndarray:
        # 在这里处理地图
        # 也可以通过 plugin_layers 使用其他插件的输出
        new_elevation = elevation_map[0] + self.add_value
        return new_elevation
```

要点：

- 必须**继承 `PluginBase`**；
- `__call__` 的签名要保持一致，返回一个 **2D `cupy.ndarray`**（就是新图层）；
- `elevation_map[0]` 是 elevation 图层（第 0 层固定是高程）；
- `plugin_layers` 让你能用**其他插件**已经算出来的图层（注意配置顺序）；
- 构造函数里的参数会从 YAML 的 `extra_params` 传进来。

### 2. 注册到 `plugin_config.yaml`

在 `elevation_mapping_cupy/config/core/plugin_config.yaml` 里加：

```yaml
example:                                      # 你自己的过滤器名字
  type: "example"                             # plugins/ 下的模块名
  enable: True                                # 是否加载
  fill_nan: True                              # 发布前是否填充无效单元
  is_height_layer: True                       # True=几何层，False=语义/评分层
  layer_name: "example_layer"                 # 输出的图层名
  extra_params:                               # 传给插件构造函数
    add_value: 2.0

example_large:                                # 同一个插件可以起多个实例
  type: "example"
  enable: True
  fill_nan: True
  is_height_layer: True
  layer_name: "example_layer_large"
  extra_params:
    add_value: 100.0
```

### 3. 让图层被发布出去

把图层名加到你配置的 `publishers` 里（可以新建 topic，也可以加到已有 topic）：

```yaml
plugin_example:                 # 话题名
  layers: ['elevation', 'example_layer', 'example_layer_large']
  basic_layers: ['example_layer']
  fps: 1.0                      # 这个 topic 的更新频率
```

### 4. 运行时到底发生了什么

插件管理器会 `import elevation_mapping_cupy.plugins.<type>`，然后**实例化第一个继承 `PluginBase` 的类**。

因此：**模块名（`type`）和文件名必须一致**；模块里只放一个插件类最省事。

:::warning
常见错误：

- `type` 写成了类名（应该是**文件名/模块名**）；
- 图层名在 `layers` 里拼错 → 该层不会出现在消息里（不报错，很隐蔽）；
- 插件依赖的上游图层没在它之前计算 → 拿到旧值或空值。
:::

## 已有插件

下面是随包安装、可直接使用的插件。

### 1. Min filter（最小值填充）

```text
class elevation_mapping_cupy.plugins.min_filter.MinFilter(
    cell_n: int = 100, dilation_size: int = 5, iteration_n: int = 5, **kwargs)
```

用**周围的最小值**填充无效单元。适合"已知地面连续、空缺处应该是低处"的场景（例如被机器人自身遮挡的脚下区域）。

| 参数 | 类型 | 说明 |
| --- | --- | --- |
| `cell_n` | int | 高程图宽度（单元数） |
| `dilation_size` | int | 每次迭代搜索最小值的patch 大小 |
| `iteration_n` | int | 重复迭代次数 |

### 2. Inpainting（空洞修补）

```text
class elevation_mapping_cupy.plugins.inpainting.Inpainting(
    cell_n: int = 100, method: str = 'telea', input_layer_name: str = 'elevation',
    max_hole_area: int = 64, fill_border_holes: bool = False,
    inpaint_radius: float = 1.0, **kwargs)
```

用 OpenCV 的 inpainting 重建"丢失或退化"的区域。

| 参数 | 类型 | 说明 |
| --- | --- | --- |
| `cell_n` | int | 单元数，默认 100 |
| `method` | str | `'telea'` 或 `'ns'`（Navier-Stokes），默认 `telea` |
| `input_layer_name` | str | 输入图层，默认 `elevation` |
| `max_hole_area` | int | 只补面积小于该值的洞（单元数） |
| `fill_border_holes` | bool | 是否补与边界连通的洞 |
| `inpaint_radius` | float | 修补半径 |

:::note
**默认只补"内部封闭的洞"**。大面积缺口或与地图边界连通的无效区域仍然是 unknown —— 这是刻意的：边界外没有信息，硬补会造出不存在的地面。
:::

### 3. Smooth Filter（平滑）

```text
class elevation_mapping_cupy.plugins.smooth_filter.SmoothFilter(
    cell_n: int = 100, input_layer_name: str = 'elevation', **kwargs)
```

对指定图层做平滑。若 `input_layer_name` 指定的图层不存在，则退回到 `elevation` 图层。

| 参数 | 类型 | 说明 |
| --- | --- | --- |
| `cell_n` | int | 地图宽高（单元数），默认 100 |
| `input_layer_name` | str | 要平滑的图层，默认 `elevation` |

### 4. Robot centric elevation（机器人坐标系高程）

```text
class elevation_mapping_cupy.plugins.robot_centric_elevation.RobotCentricElevation(
    cell_n: int = 100, resolution: float = 0.05, threshold: float = 0.4,
    use_threshold: int = 0, **kwargs)
```

生成**以机器人为中心**的高程图（而不是以地图原点为中心）。

| 参数 | 类型 | 说明 |
| --- | --- | --- |
| `cell_n` | int | 单元数 |
| `resolution` | float | 分辨率（米/单元） |
| `threshold` | float | 阈值 |
| `use_threshold` | bool | 是否启用阈值裁剪 |

### 5. Erosion（腐蚀）

```text
class elevation_mapping_cupy.plugins.erosion.Erosion(
    input_layer_name='traversability', kernel_size: int = 3, iterations: int = 1,
    reverse: bool = False, default_layer_name: str = 'traversability', **kwargs)
```

对高程图（或指定图层）做**形态学腐蚀**。

用途：把可通行区域"收一圈"。因为机器人有体积，贴着墙边算出来的可通行格子实际走不了 —— 腐蚀掉边缘就相当于把机器人半径"膨胀"进障碍物里。

| 参数 | 类型 | 说明 |
| --- | --- | --- |
| `kernel_size` | int | 腐蚀核大小，默认 3（3×3） |
| `iterations` | int | 迭代次数，默认 1 |
| `reverse` | bool | 反向（相当于膨胀） |
| `input_layer_name` | str | 输入图层 |
| `default_layer_name` | str | 找不到输入图层时的回退 |

### 6. Max Filter（最大值填充）

```text
class elevation_mapping_cupy.plugins.max_filter.MaxFilter(
    cell_n: int = 100, dilation_size: int = 5, iteration_n: int = 5, **kwargs)
```

用**周围的最大值**填充无效单元。适合"空缺处应该是障碍/高处"的保守估计（宁可信其有，不可信其无）。

| 参数 | 类型 | 说明 |
| --- | --- | --- |
| `cell_n` / `width` | int | 地图宽度（单元数） |
| `height` | int | 地图高度（单元数） |
| `dilation_size` | int | 每次迭代搜索最大值的 patch 大小 |
| `iteration_n` | int | 迭代次数 |

### 7. Max Layer Filter（多层取最大）

```text
class elevation_mapping_cupy.plugins.max_layer_filter.MaxLayerFilter(
    cell_n: int = 100, layers: list = ['traversability'], reverse: list = [True],
    min_or_max: str = 'max', thresholds: list = [False], scales: list = [1.0],
    default_value: float = 0.0, **kwargs)
```

对多个输入图层做最大（或最小）滤波，并更新可通行性地图。用于把多种"危险来源"合并成一张保守的可通行性图。

| 参数 | 类型 | 说明 |
| --- | --- | --- |
| `cell_n` | int | 地图宽高（单元数） |
| `layers` | list | 参与语义可通行性的图层列表，默认 `['traversability']` |
| `reverse` | list | 每层是否反向操作，默认 `[True]` |
| `min_or_max` | str | `'min'` 或 `'max'`，默认 `'max'` |
| `thresholds` | list | 每层的阈值：值大于阈值 → 1.0，否则 0.0；`False` 表示该层不设阈值 |
| `scales` | list | 每层的缩放系数，默认 `[1.0]` |
| `default_value` | float | 默认填充值 |

## 一个典型的插件链

Menzi 机器人的配置（`usage/parameters.html` 里的例子）是一条完整的"清洗链"：

```text
elevation
   └─ min_filter         填小洞
      └─ smooth_filter   平滑
         └─ near_base_height_filter   剔除机器人附近凭空出现的悬空点
            └─ positive_spike_filter  去掉孤立凸起（粗）
               └─ positive_spike_filter_cleanup  去掉孤立凸起（细）
                  └─ inpainting   修补
                     └─ erosion  可通行性收边
```

:::tip
**顺序很重要**：先修补会把尖刺一起抹平，后面就再也检测不到；所以"去尖刺"必须排在"修补"之前。这也是为什么配置里会强调 asymmetric（非对称）：只削向上的凸起，保留向下的沟。
:::
