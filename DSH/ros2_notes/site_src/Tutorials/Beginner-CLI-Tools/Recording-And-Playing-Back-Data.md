# 记录和回放数据

**目标**：把 topic 上的数据录下来，之后回放或离线分析。

**教程等级**：初级　**预计时长**：10 分钟

## 背景

`ros2 bag` 把 topic 上流动的数据写进数据库文件。之后可以：

- **回放**：重现一次实验，不用重新搭场景；
- **分析**：离线看数据、跑算法；
- **分享**：把"一次真实运行"打包发给别人复现问题。

这是机器人工程里最值钱的习惯之一：**出了问题先录 bag**。

## 前提条件

`ros2 bag` 随 ROS 2 一起安装。需要 turtlesim。每次开新终端记得 `source`。

## 任务

### 1. 准备

```bash
ros2 run turtlesim turtlesim_node     # 终端 A
ros2 run turtlesim turtle_teleop_key  # 终端 B
```

建一个目录存 bag（好习惯）：

```bash
mkdir -p bag_files
cd bag_files
```

### 2. 选一个 topic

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

`ros2 bag` **只能录 topic**（不是 service/action）。

先确认数据在流：

```bash
ros2 topic echo /turtle1/cmd_vel
```

回到 teleop 终端按方向键，`echo` 里会出现：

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

### 3. ros2 bag record

#### 3.1 录单个 topic

```bash
ros2 bag record <topic_name>
```

在 `bag_files` 目录里执行：

```bash
ros2 bag record /turtle1/cmd_vel
```

```text
[INFO] [rosbag2_storage]: Opened database 'rosbag2_2019_10_11-05_18_45'.
[INFO] [rosbag2_transport]: Listening for topics...
[INFO] [rosbag2_transport]: Subscribed to topic '/turtle1/cmd_vel'
[INFO] [rosbag2_transport]: All requested topics are subscribed. Stopping discovery...
```

![[ros2 bag record 运行中|record|record.png]]

现在开始录。回到 teleop 终端，按一组**有辨识度**的按键（比如画个方框），方便回放时肉眼确认。

`Ctrl+C` 停止。目录名格式 `rosbag2_<年>_<月>_<日>-<时>_<分>_<秒>`，里面是 `metadata.yaml` + 数据文件（Humble 默认 `sqlite3` → `.db3`）。

#### 3.2 录多个 topic + 自定义名字

```bash
ros2 bag record -o subset /turtle1/cmd_vel /turtle1/pose
```

- `-o subset`：输出目录名；
- 多个 topic 用空格分隔；
- `-a`：录**所有** topic。

```text
[INFO] [rosbag2_storage]: Opened database 'subset'.
[INFO] [rosbag2_transport]: Subscribed to topic '/turtle1/cmd_vel'
[INFO] [rosbag2_transport]: Subscribed to topic '/turtle1/pose'
```

动一动乌龟，然后 `Ctrl+C`。

### 4. ros2 bag info

```bash
ros2 bag info subset
```

```text
Files:             subset.db3
Bag size:          228.5 KiB
Storage id:        sqlite3
Duration:          48.47s
Start:             Oct 11 2019 06:09:09.12 (1570799349.12)
End                Oct 11 2019 06:09:57.60 (1570799397.60)
Messages:          3013
Topic information: Topic: /turtle1/cmd_vel | Type: geometry_msgs/msg/Twist | Count: 9 | Serialization Format: cdr
                 Topic: /turtle1/pose | Type: turtlesim/msg/Pose | Count: 3004 | Serialization Format: cdr
```

**重点看 `Count`**：`cmd_vel` 只有 9 条（按键次数），`pose` 有 3004 条（持续以固定频率发布）。录之前大致知道各 topic 的频率，才能算出 bag 会有多大。

### 5. ros2 bag play

先 `Ctrl+C` 停掉 teleop，保证 turtlesim 窗口可见。

```bash
ros2 bag play subset
```

![[回放时的 turtlesim|playback|playback.png]]

```text
[INFO] [rosbag2_storage]: Opened database 'subset'.
```

乌龟会按录制轨迹重走一遍（不完全精确：turtlesim 对系统时间很敏感）。

`ros2 bag play` 会一直运行到 bag 里的**时间戳**放完为止 —— 因为 `pose` 一直在发，所以看起来"停不下来"。

```bash
ros2 topic hz /turtle1/pose    # 确认发布频率
```

## 常见用法补充

| 需求 | 命令 |
| --- | --- |
| 只录某几个 topic（正则） | `ros2 bag record -e "/(turtle\|camera)/.*"` |
| 限定时长 | `ros2 bag record -d 30 /scan` |
| 限制单个文件大小并分卷 | `ros2 bag record -b 100000000 -a`（约 100 MB 一个文件） |
| 限速回放 | `ros2 bag play subset -r 0.5`（半速） |
| 循环回放 | `ros2 bag play subset -l` |
| 从某个时间点开始 | `ros2 bag play subset -s 10`（跳过前 10 s） |
| 转成 csv 分析 | `ros2 bag export`（新版）或 `ros2bag-convert` 工具链 |

:::warning
录 `-a` 会连 `/parameter_events`、`/rosout` 一起录，体积涨得很快。**优先显式列出需要的 topic**，并配合 `--qos-profile-overrides-path` 处理 QoS 不兼容（比如传感器用的是 `best_effort`）。
:::

## 总结

- `record / info / play` 三个命令覆盖 90% 需求；
- `info` 里的 `Count` 和 `Duration` 是判断"录到没有、录了多久"的第一手证据；
- 复现 bug 的标准动作：**录 bag → 发给别人 → 对方 `play` 就能重现**。

## 下一步

CLI 系列到此结束。接下来进入 **初级：客户端库**，从 [[创建工作空间|https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Creating-A-Workspace/Creating-A-Workspace.html]] 开始写代码。
