# 理解 actions

**目标**：学习 ROS 2 中的 action。

**教程等级**：初级　**预计时长**：15 分钟

![[action 客户端-服务端|Action-Single|Action-SingleActionClient.gif]]

## 背景

Action 是 ROS 2 的通信类型之一，用于**长时间运行的任务**。它由三部分组成：

1. **目标（goal）** —— 客户端提出的任务；
2. **反馈（feedback）** —— 任务执行过程中的周期性中间状态；
3. **结果（result）** —— 任务结束时的一次性结论。

Action 建立在 topic 和 service 之上：

| | service | action |
| --- | --- | --- |
| 返回 | 一次性响应 | 结果 + **持续反馈** |
| 取消 | 不能 | **可以中途取消** |
| 适用 | 短操作 | 长任务（导航、旋转、抓取） |

采用客户端-服务器模型：action client 发目标，action server 确认目标，然后持续发反馈，最后给结果。

## 前提条件

需要节点与 topic 的基础，已安装 turtlesim。每次开新终端记得 `source`。

## 任务

### 1. 准备

```bash
ros2 run turtlesim turtlesim_node     # 终端 A
ros2 run turtlesim turtle_teleop_key  # 终端 B
```

`turtle_teleop_key` 启动时会打印：

```text
Use arrow keys to move the turtle.
Use G|B|V|C|D|E|R|T keys to rotate to absolute orientations. 'F' to cancel a rotation.
```

- 方向键 → 走 `/turtle1/cmd_vel`（**topic**）；
- `G|B|V|C|D|E|R|T` → 走的 `/turtle1/rotate_absolute`（**action**），这 8 个键围绕 `F` 排成一个方块，对应 8 个绝对朝向；`F` 取消。

### 2. 观察 action 的行为

按 `E`，乌龟转向左上；到达后服务器打印：

```text
[INFO] [turtlesim]: Rotation goal completed successfully
```

按 `C`，在转完之前按 `F`：

```text
[INFO] [turtlesim]: Rotation goal canceled
```

这是**客户端取消**。再试：按 `D`，没转完就按 `G`：

```text
[WARN] [turtlesim]: Rotation goal received before a previous goal finished. Aborting previous goal
```

这是**服务器端终止（abort）**前一个目标 —— 收到新目标时怎么处理（终止旧的 / 拒绝新的 / 排队）由服务器自己决定，**别假设所有服务器都这样**。

### 3. ros2 node info

```bash
ros2 node info /turtlesim
```

```text
/turtlesim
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
    ...
  Action Servers:
    /turtle1/rotate_absolute: turtlesim/action/RotateAbsolute
  Action Clients:
```

`/turtle1/rotate_absolute` 出现在 **Action Servers** 下 → `/turtlesim` 提供服务。

再看遥控端：

```bash
ros2 node info /teleop_turtle
```

```text
/teleop_turtle
  ...
  Action Servers:

  Action Clients:
    /turtle1/rotate_absolute: turtlesim/action/RotateAbsolute
```

同一个 action 名，一个在 server 侧、一个在 client 侧 —— 这就是一对 action 连接。

### 4. ros2 action list

```bash
ros2 action list
```

```text
/turtle1/rotate_absolute
```

#### 4.1 带类型

```bash
ros2 action list -t
```

```text
/turtle1/rotate_absolute [turtlesim/action/RotateAbsolute]
```

### 5. ros2 action info

```bash
ros2 action info /turtle1/rotate_absolute
```

```text
Action: /turtle1/rotate_absolute
Action clients: 1
    /teleop_turtle
Action servers: 1
    /turtlesim
```

### 6. ros2 interface show

Action 类型由**三段**组成，用两个 `---` 分开：

```bash
ros2 interface show turtlesim/action/RotateAbsolute
```

```text
# The desired heading in radians
float32 theta
---
# The angular displacement in radians to the starting position
float32 delta
---
# The remaining rotation in radians
float32 remaining
```

| 段 | 含义 |
| --- | --- |
| 第 1 段（第一个 `---` 之上） | **goal**：目标朝向 `theta` |
| 第 2 段 | **result**：相对起始位置转过的角度 `delta` |
| 第 3 段 | **feedback**：还剩多少弧度 `remaining` |

### 7. ros2 action send_goal

```bash
ros2 action send_goal <action_name> <action_type> <values>
```

`<values>` 用 **YAML**。

```bash
ros2 action send_goal /turtle1/rotate_absolute turtlesim/action/RotateAbsolute "{theta: 1.57}"
```

```text
Waiting for an action server to become available...
Sending goal:
   theta: 1.57

Goal accepted with ID: f8db8f44410849eaa93d3feb747dd444

Result:
  delta: -1.568000316619873

Goal finished with status: SUCCEEDED
```

每个目标都有唯一 ID；`delta` 是实际转过的角度。

加上 `--feedback` 就能看到过程：

```bash
ros2 action send_goal /turtle1/rotate_absolute turtlesim/action/RotateAbsolute "{theta: -1.57}" --feedback
```

```text
Sending goal:
   theta: -1.57

Goal accepted with ID: e6092c831f994afda92f0086f220da27

Feedback:
  remaining: -3.1268222332000732

Feedback:
  remaining: -3.1108222007751465

…

Result:
  delta: 3.1200008392333984

Goal finished with status: SUCCEEDED
```

## 总结

- action = goal + feedback + result，可取消、有进度；
- 典型用途：**导航到点**（发目标"去哪"，中途反馈剩余距离，到达给结果）、机械臂抓取、旋转对齐；
- `ros2 action list/info/interface show/send_goal --feedback` 是四件套；
- 状态机：`ACCEPTED → EXECUTING → (SUCCEEDED | ABORTED | CANCELED)`。

## 下一步

[[使用 rqt_console 查看日志|Tutorials/Beginner-CLI-Tools/Using-Rqt-Console.html]]
