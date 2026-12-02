# 理解服务

**目标**：用命令行工具学习 ROS 2 的服务（service）。

**教程等级**：初级　**预计时长**：10 分钟

![[单服务-单客户端|Service-Single|Service-SingleServiceClient.gif]]

![[单服务-多客户端|Service-Multiple|Service-MultipleServiceClient.gif]]

## 背景

服务是 ROS 图中另一种通信方式，基于**请求-响应（request/response）**模型，而不是 topic 的发布-订阅模型。

- **topic**：订阅一条数据流，持续获取更新，"只要变化就通知我"；
- **service**：只在被调用的那一刻给一次数据，"我问一句、你答一句"。

因此服务适合"偶发、需要立即返回结果"的操作（清屏、生成物体、查询状态），不适合高频连续控制。

## 前提条件

需要前面讲的节点与 topic 知识，以及已安装 turtlesim。每次开新终端记得 `source`。

## 任务

### 1. 准备

```bash
# 终端 A
ros2 run turtlesim turtlesim_node
# 终端 B
ros2 run turtlesim turtle_teleop_key
```

### 2. ros2 service list

```bash
ros2 service list
```

```text
/clear
/kill
/reset
/spawn
/teleop_turtle/describe_parameters
/teleop_turtle/get_parameter_types
/teleop_turtle/get_parameters
/teleop_turtle/list_parameters
/teleop_turtle/set_parameters
/teleop_turtle/set_parameters_atomically
/turtle1/set_pen
/turtle1/teleport_absolute
/turtle1/teleport_relative
/turtlesim/describe_parameters
/turtlesim/get_parameter_types
/turtlesim/get_parameters
/turtlesim/list_parameters
/turtlesim/set_parameters
/turtlesim/set_parameters_atomically
```

两个节点都各有 **6 个名字里带 `parameters` 的服务** —— 这是 ROS 2 里几乎每个节点都自动具备的"参数操作"服务（下一个教程讲参数）。本教程先忽略它们。

真正属于 turtlesim 的是：`/clear`、`/kill`、`/reset`、`/spawn`、`/turtle1/set_pen`、`/turtle1/teleport_absolute`、`/turtle1/teleport_relative`。

### 3. ros2 service type

服务同样有类型。与消息不同的是，**服务类型 = 请求结构 + 响应结构**两部分。

```bash
ros2 service type /clear
```

```text
std_srvs/srv/Empty
```

![[一次服务调用：清屏|clear|clear.png]]

`Empty` 表示请求不带数据、响应也不带数据。

#### 3.1 ros2 service list -t

```bash
ros2 service list -t
```

```text
/clear [std_srvs/srv/Empty]
/kill [turtlesim/srv/Kill]
/reset [std_srvs/srv/Empty]
/spawn [turtlesim/srv/Spawn]
...
/turtle1/set_pen [turtlesim/srv/SetPen]
/turtle1/teleport_absolute [turtlesim/srv/TeleportAbsolute]
/turtle1/teleport_relative [turtlesim/srv/TeleportRelative]
...
```

### 4. ros2 service find

已知类型，反查有哪些服务： 

```bash
ros2 service find std_srvs/srv/Empty
```

```text
/clear
/reset
```

### 5. ros2 interface show

调用服务前，先搞清参数结构：

```bash
ros2 interface show <type_name>
```

```bash
ros2 interface show std_srvs/srv/Empty
```

```text
---
```

`---` 把**请求（上）**和**响应（下）**隔开。`Empty` 两边都是空的。

看一个真正传数据的类型：

```bash
ros2 interface show turtlesim/srv/Spawn
```

```text
float32 x
float32 y
float32 theta
string name # Optional.  A unique name will be created and returned if this is empty
---
string name
```

- `---` 上面：调用时需要给的参数（`x, y, theta` 决定 2D 位姿，`name` 可选）；
- `---` 下面：响应的结构（返回最终使用的名字）。

### 6. ros2 service call

```bash
ros2 service call <service_name> <service_type> <arguments>
```

`<arguments>` 可省略（无参数时）。清除轨迹：

```bash
ros2 service call /clear std_srvs/srv/Empty
```

生成一只新乌龟（参数用 **YAML** 语法）：

```bash
ros2 service call /spawn turtlesim/srv/Spawn "{x: 2, y: 2, theta: 0.2, name: ''}"
```

```text
requester: making request: turtlesim.srv.Spawn_Request(x=2.0, y=2.0, theta=0.2, name='')

response:
turtlesim.srv.Spawn_Response(name='turtle2')
```

![[调用 spawn 生成 turtle2|spawn1|spawn1.png]]

窗口里会立刻出现新乌龟。

## 总结

| | topic | service | action |
| --- | --- | --- | --- |
| 模型 | 发布/订阅 | 请求/响应 | 目标/反馈/结果 |
| 时序 | 持续流 | 一问一答，**阻塞等待** | 长任务，可中途反馈/取消 |
| 典型用途 | 传感器数据、控制指令 | 开关、查询、一次性操作 | 导航到点、抓取 |

:::warning
**不要用服务做高频连续调用**。服务是同步阻塞的，调用频率高会拖垮双方；连续控制请用 topic，长时任务请用 action。
:::

## 下一步

[[理解参数|Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Parameters.html]]
