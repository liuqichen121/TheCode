# 使用 turtlesim, ros2, rqt

**目标**：安装并使用 `ros2` 命令行工具、`turtlesim` 包和 `rqt` 工具集，为后面的教程做准备。

**教程等级**：初级　**预计时长**：15 分钟

## 背景

**Turtlesim** 是一个用来学 ROS 2 的轻量仿真器。它用最朴素的方式展示 ROS 2 是怎么工作的，为后面操作真实机器人打基础。

**`ros2` 工具**用于管理、查看、并与 ROS 系统交互。它包含大量针对不同组件的命令（起节点、设参数、监听 topic…），随 ROS 2 核心一起安装。

**`rqt`** 是图形化的 ROS 2 工具集。rqt 能做的事命令行也能做，只是它把操作变成"点按钮"。

本教程会接触到 nodes、topics、services 等核心概念 —— 现在不用全懂，先跟着做、感受一下即可。

## 前提条件

先完成 [[配置环境|Tutorials/Beginner-CLI-Tools/Configuring-ROS2-Environment.html]]。

## 任务

### 1. 安装 turtlesim

```bash
sudo apt update
sudo apt install ros-humble-turtlesim
```

macOS / Windows：只要你的安装包自带 `ros_tutorials` 仓库，turtlesim 就已经装好了。

验证：

```bash
ros2 pkg executables turtlesim
```

```text
turtlesim draw_square
turtlesim mimic
turtlesim turtle_teleop_key
turtlesim turtlesim_node
```

### 2. 启动 turtlesim

```bash
ros2 run turtlesim turtlesim_node
```

![[turtlesim 窗口|turtlesim|turtlesim.png]]

仿真窗口弹出，中间一只随机皮肤的小乌龟。终端里会打印：

```text
[INFO] [turtlesim]: Starting turtlesim with node name /turtlesim
[INFO] [turtlesim]: Spawning turtle [turtle1] at x=[5.544445], y=[5.544445], theta=[0.000000]
```

### 3. 用键盘控制它

新开终端，`source` 之后：

```bash
ros2 run turtlesim turtle_teleop_key
```

现在有三个窗口：`turtlesim_node` 终端、`turtle_teleop_key` 终端、乌龟窗口。**把焦点放在 `turtle_teleop_key` 终端上**，用方向键控制乌龟，它会边走边画线。

:::note
按一下方向键，乌龟只走一小段就停。这是刻意设计的：**操作员与机器人失联时必须停下来**，而不是继续执行最后的指令。真实机器人上这是最基本的安全策略。
:::

顺手看看有哪些节点/topic/服务/action：

```bash
ros2 node list
ros2 topic list
ros2 service list
ros2 action list
```

:::tip
记忆方式：`ros2` 是主命令，`node`/`topic`/`service`/`action` 是组件，`list`/`info`/`echo` 是动作。这个"主-组件-动作"的语法贯穿整个 CLI。
:::

### 4. 安装 rqt

```bash
sudo apt update
sudo apt install '~nros-humble-rqt*'
```

运行：

```bash
rqt
```

### 5. 使用 rqt

![[rqt 主界面|rqt|rqt.png]]

第一次打开是空窗口，正常。菜单栏选 **Plugins → Services → Service Caller**。

:::note
rqt 加载插件需要时间。点 Plugins 看不到 Services 等选项时，关掉 rqt 再执行：

```bash
rqt --force-discover
```
:::

点 Service 下拉框左边的**刷新按钮**，确保能列出 turtlesim 的服务。

#### 5.1 调用 /spawn：再生成一只乌龟

在 Service 下拉框选 `/spawn`。

- 双击 **Expression** 列里 `name` 的 `''`，改成 `turtle2`；
- 填 `x = 1.0`、`y = 1.0`；
- 点右上角 **Call**。

![[调用 /spawn|spawn|spawn.png]]

新乌龟出现在 (1.0, 1.0)。

:::warning
生成已存在的名字会报错：

```text
[ERROR] [turtlesim]: A turtle named [turtle1] already exists
```
:::

刷新服务列表，除了 `/turtle1/...` 之外会多出 `/turtle2/...` 一组服务。

#### 5.2 调用 /set_pen：换笔

`/set_pen` 有四个参数：`r`、`g`、`b`（0–255）和 `width`。

给 turtle1 设一支红色、宽 5 的笔：`r=255`、`width=5`，然后 **Call**。

![[set_pen 调出红色笔|set_pen|set_pen.png]]

![[新的红色轨迹|new_pen|new_pen.png]]

回到 teleop 终端按方向键，轨迹就变红了。

你会发现 **turtle2 动不了** —— 因为它没有自己的遥控节点。

### 6. 重映射（remapping）

`turtle_teleop_key` 默认发布到 `cmd_vel`，所以再启动一个也会控制 turtle1。要让遥控节点去控 turtle2，就重映射 topic：

```bash
ros2 run turtlesim turtle_teleop_key --ros-args --remap turtle1/cmd_vel:=turtle2/cmd_vel
```

现在：焦点在这个新终端 → 控制 turtle2；焦点在旧终端 → 控制 turtle1。

### 7. 关闭

- `turtlesim_node` 终端：`Ctrl+C`
- `turtle_teleop_key` 终端：按 `q`

## 总结

- `ros2 run <包> <可执行文件>` 是启动一切的基础；
- turtlesim 把"节点 + topic + 服务 + 参数 + action"五件事都演示了一遍；
- `--ros-args --remap 旧:=新` 是让同一份程序控不同对象的通用手段。

## 下一步

[[理解节点|Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Nodes.html]]
