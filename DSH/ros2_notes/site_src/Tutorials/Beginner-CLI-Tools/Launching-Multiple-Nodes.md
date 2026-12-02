# 启动多个节点

**目标**：用一条命令同时启动多个节点。

**教程等级**：初级　**预计时长**：5 分钟

## 背景

前面每个教程都要给每个节点开一个终端。系统一旦复杂，终端会开到手软，而且每次都要重复输入一堆参数。

**launch 文件**就是"节点启动脚本"：一条命令启动整个系统，包括所有节点及其配置（命名空间、参数、重映射、依赖顺序）。

```bash
ros2 launch <package> <launch_file>
```

## 前提条件

ROS 2 已安装（二进制安装）。每次开新终端记得 `source`。

## 任务

### 运行一个 launch 文件

```bash
ros2 launch turtlesim multisim.launch.py
```

它执行的 `turtlesim/launch/multisim.launch.py`：

```python
# turtlesim/launch/multisim.launch.py

from launch import LaunchDescription
import launch_ros.actions


def generate_launch_description():
    return LaunchDescription([
        launch_ros.actions.Node(
            namespace="turtlesim1", package='turtlesim', executable='turtlesim_node', output='screen'),
        launch_ros.actions.Node(
            namespace="turtlesim2", package='turtlesim', executable='turtlesim_node', output='screen'),
    ])
```

读法：

- 入口固定是 `generate_launch_description()`，返回一个 `LaunchDescription`；
- 列表里每个 `Node(...)` 就是"启动一个可执行文件"；
- `namespace="turtlesim1"` 把该节点下所有 topic 都套上一层前缀 → `/turtlesim1/turtle1/cmd_vel`。

**同一份代码起两份、靠命名空间隔离**，这就是 launch 最常用的模式。

:::note
launch 文件有三种写法：Python、XML、YAML。Python 最灵活（能写循环和条件），XML/YAML 更"声明式"。本教程用 Python。
:::

![[两个命名空间下的 turtlesim|turtlesim_multisim|turtlesim_multisim.png]]

两个 turtlesim 窗口会同时出现。

### （可选）控制这两个节点

既然都带命名空间，就能分别控制：

```bash
# 终端 2：左转
ros2 topic pub /turtlesim1/turtle1/cmd_vel geometry_msgs/msg/Twist \
  "{linear: {x: 2.0, y: 0.0, z: 0.0}, angular: {x: 0.0, y: 0.0, z: 1.8}}"
```

```bash
# 终端 3：右转
ros2 topic pub /turtlesim2/turtle1/cmd_vel geometry_msgs/msg/Twist \
  "{linear: {x: 2.0, y: 0.0, z: 0.0}, angular: {x: 0.0, y: 0.0, z: -1.8}}"
```

![[一正一反绕圈|turtlesim_multisim_spin|turtlesim_multisim_spin.png]]

两只乌龟会朝相反方向绕圈。

## 总结

- `ros2 launch` 一条命令起整个系统；
- 命名空间是"多实例"的关键手段；
- 会写 launch 文件之后，就把"开机要敲的十条命令"变成一行；
- 深入写法（参数、`substitutions`、事件处理器）见官方的 **Launch** 章节。

## 下一步

[[记录和回放数据|Tutorials/Beginner-CLI-Tools/Recording-And-Playing-Back-Data.html]]
