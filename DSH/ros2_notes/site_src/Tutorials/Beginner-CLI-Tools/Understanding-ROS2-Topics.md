# 理解 topics

**目标**：用 `rqt_graph` 和命令行工具与 ROS 2 topics 交互。

**教程等级**：初级　**预计时长**：20 分钟

![[单发布者-单订阅者|Topic-Single|Topic-SinglePublisherandSingleSubscriber.gif]]

![[多发布者-多订阅者|Topic-Multiple|Topic-MultiplePublisherandMultipleSubscriber.gif]]

## 背景

ROS 2 把复杂系统拆成许多模块化节点。**Topics 像总线（bus）**，让节点之间交换数据，是 ROS 图里的核心元素。

- 一个节点可以**发布**到任意多个 topic，也可以同时**订阅**任意多个 topic；
- topic 是数据在节点之间、系统不同部分之间流动的主要方式；
- topic 是**单向、异步**的：发布者不知道谁在听，订阅者也不关心谁在发。

## 前提条件

需要 [[理解节点|Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Nodes.html]] 的背景知识。每次开新终端记得 `source`。

## 任务

### 1. 准备工作

```bash
# 终端 A
ros2 run turtlesim turtlesim_node
# 终端 B
ros2 run turtlesim turtle_teleop_key
```

两个节点的默认名字是 `/turtlesim` 和 `/teleop_turtle`。

### 2. rqt_graph：看拓扑

```bash
rqt_graph
```

也可以在 `rqt` 里选 **Plugins → Introspection → Node Graph**。

![[rqt_graph：teleop → cmd_vel → turtlesim|rqt_graph|rqt_graph.png]]

图中椭圆是节点，中间的方块是 topic。鼠标悬停会高亮相关连接。

`/teleop_turtle` 把按键消息发布到 `/turtle1/cmd_vel`，`/turtlesim` 订阅它。**这就是最典型的一对一 topic 通信。**

:::tip
调试"我的数据为什么不走"时，先开 `rqt_graph`：如果两个节点之间根本没有连线，问题在名字/命名空间/QoS，而不是算法。
:::

### 3. ros2 topic list

```bash
ros2 topic list
```

```text
/parameter_events
/rosout
/turtle1/cmd_vel
/turtle1/color_sensor
/turtle1/pose
```

加 `-t` 同时显示类型：

```bash
ros2 topic list -t
```

```text
/parameter_events [rcl_interfaces/msg/ParameterEvent]
/rosout [rcl_interfaces/msg/Log]
/turtle1/cmd_vel [geometry_msgs/msg/Twist]
/turtle1/color_sensor [turtlesim/msg/Color]
/turtle1/pose [turtlesim/msg/Pose]
```

**类型必须完全一致才能通信** —— 这就是 `-t` 最有用的地方。

### 4. ros2 topic echo

查看某个 topic 上流动的数据：

![[运行时可以用 rqt_graph 的 Debug 看隐藏节点|debug|debug.png]]

```bash
ros2 topic echo <topic_name>
```

```bash
ros2 topic echo /turtle1/cmd_vel
```

一开始没有输出，因为它在等 `/teleop_turtle` 发布。回到 `turtle_teleop_key` 终端按方向键，`echo` 终端会出现：

```yaml
linear:
  x: 2.0
  y: 0.0
  z: 0.0
angular:
  x: 0.0
  y: 0.0
  z: 0.0
  ---
```

![[echo 自己也是一个订阅节点|rqt_graph2|rqt_graph2.png]]

回到 `rqt_graph`，取消勾选 **Debug**，会看到 `/_ros2cli_xxxxx` —— 那就是 `echo` 自己创建的订阅节点。

### 5. ros2 topic info

topic 不必一对一，可以一对多、多对一、多对多：

```bash
ros2 topic info /turtle1/cmd_vel
```

```text
Type: geometry_msgs/msg/Twist
Publisher count: 1
Subscription count: 2
```

### 6. ros2 interface show

知道了类型，就能查消息的**字段结构**：

```bash
ros2 interface show geometry_msgs/msg/Twist
```

```text
# This expresses velocity in free space broken into its linear and angular parts.

    Vector3  linear
            float64 x
            float64 y
            float64 z
    Vector3  angular
            float64 x
            float64 y
            float64 z
```

即：一条 `Twist` = 两个 `Vector3`（线速度 + 角速度），每个 `Vector3` 三个 `float64`。和上面 `echo` 看到的结构完全对应。

### 7. ros2 topic pub：从命令行发数据

```bash
ros2 topic pub <topic_name> <msg_type> '<args>'
```

`'<args>'` 用 **YAML 语法**写。让乌龟一边前进一边转：

```bash
ros2 topic pub /turtle1/cmd_vel geometry_msgs/msg/Twist \
  "{linear: {x: 2.0, y: 0.0, z: 0.0}, angular: {x: 0.0, y: 0.0, z: 1.8}}"
```

不加参数时默认 **1 Hz 持续发布**（按 `Ctrl+C` 停止）。

只发一次：

![[持续发布（1 Hz）|pub_stream|pub_stream.png]]

```bash
ros2 topic pub --once -w 2 /turtle1/cmd_vel geometry_msgs/msg/Twist \
  "{linear: {x: 2.0, y: 0.0, z: 0.0}, angular: {x: 0.0, y: 0.0, z: 1.8}}"
```

![[只发一次|pub_once|pub_once.png]]

- `--once`：发一条就退出；
- `-w 2`：等到**至少 2 个**订阅者连上再发（这里 `turtlesim` 和 `echo` 各一个）。

输出：

```text
Waiting for at least 2 matching subscription(s)...
publisher: beginning loop
publishing #1: geometry_msgs.msg.Twist(linear=geometry_msgs.msg.Vector3(x=2.0, y=0.0, z=0.0), angular=geometry_msgs.msg.Vector3(x=0.0, y=0.0, z=1.8))
```

**自动填时间戳**：

- 消息里有 `std_msgs/msg/Header` → `header: auto`

```bash
ros2 topic pub /pose geometry_msgs/msg/PoseStamped \
  '{header: "auto", pose: {position: {x: 1.0, y: 2.0, z: 3.0}}}'
```

- 只有 `builtin_interfaces/msg/Time` 字段 → `now`

```bash
ros2 topic pub /reference sensor_msgs/msg/TimeReference \
  '{header: "auto", time_ref: "now", source: "dummy"}'
```

### 8. ros2 topic hz

看发布频率：

```bash
ros2 topic hz /turtle1/pose
```

```text
average rate: 59.354
  min: 0.005s max: 0.027s std dev: 0.00284s window: 58
```

:::note
`hz` 测的是 `ros2 topic hz` **自己这条订阅**的接收速率，受平台负载与 QoS 配置影响，不一定等于发布端的真实频率。用 `ros2 topic pub ... --rate 1` 时它会显示接近 1 Hz。
:::

### 9. ros2 topic bw

看带宽：

```bash
ros2 topic bw /turtle1/pose
```

```text
Subscribed to [/turtle1/pose]
1.51 KB/s from 62 messages
    Message size mean: 0.02 KB min: 0.02 KB max: 0.02 KB
```

同样受订阅端 QoS 与资源影响。

### 10. ros2 topic find

已知类型，反查有哪些 topic 在用：

```bash
ros2 topic find geometry_msgs/msg/Twist
```

![[topic 排查时可以临时取消隐藏|unhide|unhide.png]]

```text
/turtle1/cmd_vel
```

### 11. 收尾

每个终端 `Ctrl+C` 停掉。

## 总结

- topic = 异步的发布/订阅总线，类型必须匹配；
- 一图（`rqt_graph`）+ 六命令（`list` / `echo` / `info` / `interface show` / `pub` / `hz`）几乎覆盖所有调试场景；
- `pub --once -w N` 是"等订阅者就绪再发"的标准写法。

## 下一步

[[理解服务|Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Services.html]]
