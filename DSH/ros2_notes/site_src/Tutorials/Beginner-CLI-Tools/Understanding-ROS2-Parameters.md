# 理解参数

**目标**：在 ROS 2 中获取、修改、导出、重新加载参数。

**教程等级**：初级　**预计时长**：5 分钟

## 背景

**参数 = 节点的配置项**。可以理解为"节点的设置"。

- 类型：整数、浮点、布尔、字符串、列表（以及字节数组）；
- 每个节点**自己维护自己的参数**；
- 参数不是通信通道，它是"启动时可配置、运行时也可改"的节点属性；
- 每个节点都自带 `use_sim_time` 等标准参数，以及一组 `qos_overrides.*`（**只读**）。

## 前提条件

已安装 turtlesim。每次开新终端记得 `source`。

## 任务

### 1. 准备

```bash
ros2 run turtlesim turtlesim_node    # 终端 A
ros2 run turtlesim turtle_teleop_key # 终端 B
```

### 2. ros2 param list

```bash
ros2 param list
```

```text
/teleop_turtle:
  qos_overrides./parameter_events.publisher.depth
  qos_overrides./parameter_events.publisher.durability
  qos_overrides./parameter_events.publisher.history
  qos_overrides./parameter_events.publisher.reliability
  scale_angular
  scale_linear
  use_sim_time
/turtlesim:
  background_b
  background_g
  background_r
  qos_overrides./parameter_events.publisher.depth
  qos_overrides./parameter_events.publisher.durability
  qos_overrides./parameter_events.publisher.history
  qos_overrides./parameter_events.publisher.reliability
  use_sim_time
```

`/turtlesim` 的 `background_r/g/b` 显然就是窗口背景色的 RGB 分量。

### 3. ros2 param get

```bash
ros2 param get <node_name> <parameter_name>
```

```bash
ros2 param get /turtlesim background_g
```

```text
Integer value is: 86
```

同理 `background_r` = 69、`background_b` = 255。**`get` 同时告诉你类型和当前值** —— 改参数前先 `get`，避免类型不匹配。

### 4. ros2 param set

```bash
ros2 param set <node_name> <parameter_name> <value>
```

```bash
ros2 param set /turtlesim background_r 150
```

```text
Set parameter successful
```

![[修改 background_r 后背景变红|set|set.png]]

窗口背景会立刻变色。

:::warning
`set` **只对当前会话有效**，节点重启就恢复默认值。要持久化必须 dump/写 YAML。
:::

### 5. ros2 param dump

```bash
ros2 param dump <node_name>
```

```bash
ros2 param dump /turtlesim > turtlesim.yaml
```

`turtlesim.yaml` 内容：

```yaml
/turtlesim:
  ros__parameters:
    background_b: 255
    background_g: 86
    background_r: 150
    qos_overrides:
      /parameter_events:
        publisher:
          depth: 1000
          durability: volatile
          history: keep_last
          reliability: reliable
    use_sim_time: false
```

注意结构：**顶层是节点名，第二层固定叫 `ros__parameters`**（两个下划线）。这是 ROS 2 参数文件的固定格式。

### 6. ros2 param load

```bash
ros2 param load <node_name> <parameter_file>
```

```bash
ros2 param load /turtlesim turtlesim.yaml
```

```text
Set parameter background_b successful
Set parameter background_g successful
Set parameter background_r successful
Set parameter qos_overrides./parameter_events.publisher.depth failed: parameter '...' cannot be set because it is read-only
...
Set parameter use_sim_time successful
```

:::note
`qos_overrides.*` 是**只读参数**，运行时不能改 —— 所以出现那几条 failed 是正常的，不影响其他参数生效。
:::

### 7. 启动时加载参数文件

```bash
ros2 run <package_name> <executable_name> --ros-args --params-file <file_name>
```

先停掉 turtlesim，再用保存的参数重启：

```bash
ros2 run turtlesim turtlesim_node --ros-args --params-file turtlesim.yaml
```

窗口背景变成你之前设的紫色。

:::note
启动时加载参数文件会**连只读参数一起设置**（因为此时它们还没被锁定），这正是 `param load` 做不到的事。
:::

## 总结

- 参数是节点的配置项，`get/set/list/dump/load` 五件套够用；
- `dump` 出来的 YAML 就是标准的参数文件格式：`/节点名: ros__parameters: ...`；
- `--ros-args --params-file xxx.yaml` 是工程里最常见的写法（launch 文件里也一样）；
- 只读参数（`qos_overrides.*`、`use_sim_time` 之外的部分标准参数）运行时改不了。

## 下一步

[[理解 actions|Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Actions.html]]
