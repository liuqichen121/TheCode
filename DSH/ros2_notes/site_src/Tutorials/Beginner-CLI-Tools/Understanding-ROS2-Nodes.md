# 理解节点

**目标**：理解节点（node）的作用，以及操作节点的命令行工具。

**教程等级**：初级　**预计时长**：10 分钟

![[节点与 topic/service 的关系|Nodes-TopicandService|Nodes-TopicandService.gif]]

## 背景

### 1. ROS 2 图（graph）

后面的几节教程会依次介绍构成 **ROS 2 图（ROS graph）** 的核心概念。

ROS 2 图是"一组同时处理数据、彼此连接的 ROS 2 元素"构成的一张网络。它包含所有可执行文件以及它们之间的连接 —— 如果你把它们画出来，就是一张图。

### 2. 节点

每个节点应当只负责**一个单一、独立、模块化**的目的，例如"控制轮子的电机"或"发布激光雷达数据"。

节点之间通过 **topic、服务（service）、action、参数（parameter）** 交换数据。

一个完整的机器人系统由许多协同工作的节点组成。在 ROS 2 中，**一个可执行文件（C++ 程序、Python 程序）可以包含一个或多个节点**。

## 前提条件

需要先安装 turtlesim（见 [[使用 turtlesim, ros2, rqt|Tutorials/Beginner-CLI-Tools/Introducing-Turtlesim.html]]）。每次打开新终端记得 `source`。

## 任务

### 1. ros2 run

从包里启动一个可执行文件：

```bash
ros2 run <package_name> <executable_name>
```

启动 turtlesim：

```bash
ros2 run turtlesim turtlesim_node
```

turtlesim 窗口会打开。这里包名是 `turtlesim`，可执行文件名是 `turtlesim_node`。

但此时我们还不知道**节点的名字** —— 用 `ros2 node list` 来看。

### 2. ros2 node list

列出所有正在运行的节点名。调试多节点系统时非常有用的第一条命令：

```bash
ros2 node list
```

输出：

```text
/turtlesim
```

再开一个终端，启动键盘遥控节点：

```bash
ros2 run turtlesim turtle_teleop_key
```

回到 `ros2 node list` 的终端再执行一次，会看到两个节点：

```text
/turtlesim
/teleop_turtle
```

#### 2.1 重映射（remapping）

重映射可以重新指定节点的默认属性：节点名、topic 名、服务名等。上一个教程里，我们用重映射把 `cmd_vel` 改成了 `turtle2` 的 topic。

现在改节点名：

```bash
ros2 run turtlesim turtlesim_node --ros-args --remap __node:=my_turtle
```

会再开一个 turtlesim 窗口。此时 `ros2 node list` 显示三个节点：

```text
/my_turtle
/turtlesim
/teleop_turtle
```

:::note
`__node` 是**节点名**的保留别名；`__ns` 是命名空间。普通名字（如 `cmd_vel:=turtle2/cmd_vel`）重映射的是 topic / 服务名。
:::

### 3. ros2 node info

知道名字之后，可以查看该节点在图中所有的连接：

```bash
ros2 node info <node_name>
```

```bash
ros2 node info /my_turtle
```

输出（订阅者、发布者、服务端/客户端、action 服务端/客户端）：

```text
/my_turtle
  Subscribers:
    /parameter_events: rcl_interfaces/msg/ParameterEvent
    /turtle1/cmd_vel: geometry_msgs/msg/Twist
  Publishers:
    /parameter_events: rcl_interfaces/msg/ParameterEvent
    /rosout: rcl_interfaces/msg/Log
    /turtle1/color_sensor: turtlesim/msg/Color
    /turtle1/pose: turtlesim/msg/Pose
  Service Servers:
    /clear: std_srvs/srv/Empty
    /kill: turtlesim/srv/Kill
    /my_turtle/describe_parameters: rcl_interfaces/srv/DescribeParameters
    /my_turtle/get_parameter_types: rcl_interfaces/srv/GetParameterTypes
    /my_turtle/get_parameters: rcl_interfaces/srv/GetParameters
    /my_turtle/list_parameters: rcl_interfaces/srv/ListParameters
    /my_turtle/set_parameters: rcl_interfaces/srv/SetParameters
    /my_turtle/set_parameters_atomically: rcl_interfaces/srv/SetParametersAtomically
    /reset: std_srvs/srv/Empty
    /spawn: turtlesim/srv/Spawn
    /turtle1/set_pen: turtlesim/srv/SetPen
    /turtle1/teleport_absolute: turtlesim/srv/TeleportAbsolute
    /turtle1/teleport_relative: turtlesim/srv/TeleportRelative
  Service Clients:

  Action Servers:
    /turtle1/rotate_absolute: turtlesim/action/RotateAbsolute
  Action Clients:
```

再对 `/teleop_turtle` 执行一次，对比两者连接的差异。

:::tip
看 `ros2 node info` 的输出，能立刻判断一个节点"吃什么、吐什么"。接手别人的工程时，这比读源码快得多。
:::

## 总结

- 节点 = 单一职责的运算单元；一个可执行文件可以含多个节点；
- `ros2 node list` 找节点，`ros2 node info` 看它的连接；
- `--ros-args --remap` 可以改名字/话题，`__node`、`__ns` 是保留项。

## 下一步

[[理解 topics|Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Topics.html]]
