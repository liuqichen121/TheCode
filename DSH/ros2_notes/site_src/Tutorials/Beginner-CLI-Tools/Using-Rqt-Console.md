# 使用 rqt_console 查看日志

**目标**：学会用 `rqt_console` 收集、过滤、保存日志。

**教程等级**：初级　**预计时长**：5 分钟

## 背景

日志消息通常只在你启动节点的那个终端里滚动，一闪就过。`rqt_console` 是 GUI 版的"日志收集器"：把随时间产生的消息集中起来，可以**分类、过滤、高亮、保存、重新加载**。

节点用日志输出各种事件与状态，内容通常包含大量便于定位问题的信息。

## 前提条件

已安装 `rqt_console` 与 `turtlesim`。每次开新终端记得 `source`。

## 任务

### 1. 准备

```bash
ros2 run rqt_console rqt_console
```

![[rqt_console 界面|console|console.png]]

窗口分三块：

| 区域 | 作用 |
| --- | --- |
| 上半部 | 日志消息列表（时间、级别、节点、消息正文） |
| 中部 | **排除过滤器**（按严重级别排除），右侧 `+` 可加更多条件 |
| 下半部 | **高亮过滤器**（包含指定字符串的消息高亮），同样可加多条 |

再启动 turtlesim：

```bash
ros2 run turtlesim turtlesim_node
```

### 2. 制造一条警告

让乌龟撞墙：

```bash
ros2 topic pub -r 1 /turtle1/cmd_vel geometry_msgs/msg/Twist \
  "{linear: {x: 2.0, y: 0.0, z: 0.0}, angular: {x: 0.0, y: 0.0, z: 0.0}}"
```

`-r 1` 表示以 1 Hz 持续发布，乌龟会一直顶着墙。`rqt_console` 里就会不停出现 **Warn** 级消息（"Oh no! I hit the wall!"）。

按 `Ctrl+C` 停掉 `ros2 topic pub`。

![[撞墙产生的 Warn 消息|warn|warn.png]]

:::tip
这就是 logs 的典型用法：**不是用来打印调试信息，而是用来记录"异常发生的时间线"**。撞墙、丢帧、超时、控制超限，都应该打 Warn/Error。
:::

### 3. Logger 等级

ROS 2 的日志级别，按严重性从高到低：

```text
Fatal
Error
Warn
Info
Debug
```

含义（业界通行的约定）：

| 级别 | 含义 |
| --- | --- |
| **Fatal** | 系统即将终止以自保（硬件故障、内存耗尽） |
| **Error** | 重要问题，不一定损坏系统，但会阻止正常运行 |
| **Warn** | 意外行为或非理想结果，可能暗示更深层问题，但不直接损害功能 |
| **Info** | 事件与状态更新，用于确认"系统运转正常" |
| **Debug** | 详细到每一步的执行细节 |

**默认级别是 `Info`**，所以默认只显示 `Info/Warn/Error/Fatal`，`Debug` 被隐藏。

把默认级别设成 `Warn`，就只看到 `Warn/Error/Fatal`。

#### 3.1 设置默认日志级别

启动节点时用重映射设置：

```bash
ros2 run turtlesim turtlesim_node --ros-args --log-level WARN
```

现在 `rqt_console` 里只剩 `Warn/Error/Fatal` —— `Info` 低于新阈值，被过滤掉了。

:::note
也可以在**运行时**改某个节点的日志级别（不用重启）：

```bash
ros2 service call /turtlesim/set_logger_level rcl_interfaces/srv/SetLoggerLevel \
  "{logger: 'turtlesim', level: 'debug'}"
```
前提是该节点开启了 logger 服务（`enable_logger_service` 参数，默认关闭）。
:::

## 总结

- `rqt_console` = 日志的集中查看与过滤面板；
- 级别有严格顺序，`--log-level` 设的是"下限"；
- 排障时把 `Warn` 以上当成"必须处理"，`Debug` 只在需要时打开（它会显著增加 IO）；
- 保存日志（菜单 **File → Save**）后可以离线对比两次运行。

## 下一步

[[启动多个节点|Tutorials/Beginner-CLI-Tools/Launching-Multiple-Nodes.html]]
