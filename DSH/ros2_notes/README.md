# ROS 2 Humble 学习笔记

> 学习来源：<https://ros2docs.robook.org/humble/Tutorials.html>（ROS 2 Humble 官方教程的中文镜像）与 <https://docs.ros.org/en/humble/>。
> 中文站点（同款式，可离线打开）：**[site/index.html](site/index.html)**
>
> 已完整翻译并重建为静态站点：**初级：命令行交互工具** 全部 10 篇 + 2 个索引页（共 13 个页面）。

---

## 目录

| 文件 | 内容 |
| --- | --- |
| [site/index.html](site/index.html) | **中文镜像站**（Sphinx Read the Docs 同款主题，可直接用浏览器打开） |
| 本文件 | 学习笔记：概念关系、命令速查、踩坑清单、学习路径 |

打开方式（任选）：

```bash
# 直接双击
xdg-open /home/liuqichen121/TheCode/DSH/ros2_notes/site/index.html

# 或起个本地服务（相对路径更稳）
cd /home/liuqichen121/TheCode/DSH/ros2_notes/site && python3 -m http.server 8080
# 然后浏览器访问 http://localhost:8080/
```

---

## 1. 一句话理解 ROS 2

ROS 2 不是操作系统，也不是一个"大程序"，而是：

> **一套让许多独立进程（节点）互相找到对方、并按约定格式交换数据的通信中间件 + 一套工程工具链。**

比起 ROS 1，它换掉了中心化的 `roscore`（改用 DDS 自动发现）、支持实时与多机器人、跨平台，并用 `colcon` + `ament` 取代 `catkin`。

## 2. 五个核心概念的关系（这是全篇的骨架）

```text
                    ┌─────────────────────────────┐
                    │        节点 node            │  单一职责的进程
                    │  （一个可执行文件可含多个）  │
                    └───────────┬─────────────────┘
                                │ 五种"数据怎么走"
     ┌──────────────┬───────────┼────────────┬──────────────┐
     ▼              ▼           ▼            ▼              ▼
  topic         service      action      parameter      launch
 发布/订阅      请求/响应   goal+feedback  节点配置      启动编排
 持续、异步      一问一答    长任务可取消   可持久化      多节点一次起
```

| 概念 | 方向 | 典型用途 | 关键命令 |
| --- | --- | --- | --- |
| **topic** | 单向、多对多 | 传感器流、控制指令 | `ros2 topic list/echo/info/pub/hz/bw` |
| **service** | 双向、一对一 | 开关、查询、一次性操作 | `ros2 service list/call/type/find` |
| **action** | 双向、一对一 | 导航、抓取等长任务 | `ros2 action list/info/send_goal --feedback` |
| **parameter** | 节点内部 | 分辨率、阈值、增益 | `ros2 param list/get/set/dump/load` |
| **launch** | — | 一次启动整个系统 | `ros2 launch <pkg> <file.launch.py>` |

**消息类型是契约**：`geometry_msgs/msg/Twist` 这样的类型名 = 包名 + 目录 + 名字。两端类型不一致就完全收不到数据（而且往往**不报错**）。

## 3. 命令速查表（按任务）

### 3.1 环境

```bash
source /opt/ros/humble/setup.bash          # 每个新终端
printenv | grep -i ROS                      # 检查是否生效
export ROS_DOMAIN_ID=42                     # 隔离一组节点（0–101）
export ROS_LOCALHOST_ONLY=1                 # 只本机通信
```

### 3.2 包与可执行文件

```bash
ros2 pkg list                               # 所有包
ros2 pkg executables turtlesim              # 某包的可执行文件
ros2 pkg prefix rclcpp                      # 包安装路径
ros2 run <pkg> <exe> [--ros-args ...]       # 运行
```

### 3.3 节点

```bash
ros2 node list
ros2 node info /turtlesim
ros2 run turtlesim turtlesim_node --ros-args --remap __node:=my_turtle
```

### 3.4 topic

```bash
ros2 topic list -t
ros2 topic echo /turtle1/pose
ros2 topic info /turtle1/cmd_vel
ros2 interface show geometry_msgs/msg/Twist
ros2 topic pub /turtle1/cmd_vel geometry_msgs/msg/Twist \
  "{linear: {x: 2.0, y: 0.0, z: 0.0}, angular: {x: 0.0, y: 0.0, z: 1.8}}"
ros2 topic pub --once -w 2 ...              # 等 2 个订阅者，只发一条
ros2 topic hz /turtle1/pose
ros2 topic bw /turtle1/pose
ros2 topic find geometry_msgs/msg/Twist
```

### 3.5 service / action

```bash
ros2 service list -t
ros2 service find std_srvs/srv/Empty
ros2 interface show turtlesim/srv/Spawn
ros2 service call /spawn turtlesim/srv/Spawn "{x: 2, y: 2, theta: 0.2, name: ''}"

ros2 action list -t
ros2 action info /turtle1/rotate_absolute
ros2 interface show turtlesim/action/RotateAbsolute   # goal --- result --- feedback
ros2 action send_goal /turtle1/rotate_absolute turtlesim/action/RotateAbsolute "{theta: 1.57}" --feedback
```

### 3.6 参数

```bash
ros2 param list
ros2 param get /turtlesim background_g
ros2 param set /turtlesim background_r 150
ros2 param dump /turtlesim > turtlesim.yaml
ros2 param load /turtlesim turtlesim.yaml
ros2 run turtlesim turtlesim_node --ros-args --params-file turtlesim.yaml
```

### 3.7 日志

```bash
ros2 run rqt_console rqt_console
ros2 run turtlesim turtlesim_node --ros-args --log-level WARN
```

级别：`Fatal > Error > Warn > Info > Debug`，默认 `Info`。

### 3.8 bag

```bash
ros2 bag record /turtle1/cmd_vel /turtle1/pose
ros2 bag record -o subset -a
ros2 bag info subset
ros2 bag play subset            # -r 0.5 限速、-l 循环、-s 10 跳过前 10 秒
```

## 4. 我踩过/最容易踩的坑

| # | 现象 | 原因 | 解 |
| --- | --- | --- | --- |
| 1 | `ros2: command not found` | 新终端没 `source` | 写进 `~/.bashrc` |
| 2 | 两个节点都起来了，却收不到数据 | topic **名字**不一致（命名空间/前缀） | `ros2 topic list` 对比完整名字 |
| 3 | 名字一样仍收不到 | **消息类型**不一致 | `ros2 topic list -t` 对比 |
| 4 | 名字类型都一样还收不到 | **QoS 不兼容**（reliable vs best_effort） | `ros2 topic info -v` 看 QoS；传感器用 `best_effort` |
| 5 | 两台机器互相看不见 | `ROS_DOMAIN_ID` 不同 / 防火墙挡组播 | 统一 domain；必要时 `ROS_LOCALHOST_ONLY=0` |
| 6 | `param load` 报一堆 `read-only` | `qos_overrides.*` 运行时不可改 | 正常，用 `--params-file` 启动即可 |
| 7 | 服务调用把程序卡死 | service 是**同步阻塞**的 | 高频/长任务改 topic 或 action |
| 8 | 两条乌龟的控制互相串 | teleop 默认发到 `turtle1/cmd_vel` | `--remap turtle1/cmd_vel:=turtle2/cmd_vel` |
| 9 | bag 回放看不到运动 | 只录了 `cmd_vel`，没录 `pose`，或 turtlesim 未重启 | 同时录输入与状态；回放前重置仿真 |
| 10 | `ros2 topic hz` 数字偏低 | 它测的是**自己订阅**的接收率 | 调 QoS/降负载后再判断 |

## 5. 建议的学习顺序（含官方未翻译部分）

```text
① 配置环境                     ← 本站已译
② turtlesim 玩起来              ← 本站已译
③ 节点 / topic / service / 参数 / action   ← 本站已译
④ rqt_console / launch / bag    ← 本站已译
────────────────── 从这里开始要写代码 ──────────────────
⑤ 创建工作空间 + 创建包（colcon）
⑥ 写 publisher / subscriber（Python 先，再 C++）
⑦ 写 service / client
⑧ 自定义 msg / srv / action
⑨ launch 深入（参数、事件、替换）
⑩ tf2（坐标变换）+ URDF（机器人模型）
⑪ 接 Gazebo / Webots / 真机
```

## 6. 与其它笔记的关系

- ROS 2 里做的事，最终都落在**感知与控制**上：
  - 高程图 / 地形建图 → [../elevation_mapping_notes/](../elevation_mapping_notes/)
  - 视觉检测 → [../opencv_notes/](../opencv_notes/) · [../yolo_notes/](../yolo_notes/)
  - 状态估计滤波 → [../kalman_study/](../kalman_study/)

## 7. 怎么改这个站

```
ros2_notes/
├── site/           ← 生成好的静态站（直接浏览器打开）
│   ├── _static/    主题 CSS/JS（sphinx_rtd_theme，来自官方站）
│   ├── _images/    教程配图（来自官方文档）
│   └── *.html
├── site_src/       ← 中文源稿（Markdown + 少量扩展语法）
└── tools/build.py  ← 重新生成 site/*.html
```

```bash
cd /home/liuqichen121/TheCode/DSH/ros2_notes
python3 tools/build.py        # 只重写 HTML，不动 _static/_images
```

`site_src` 里用到的扩展语法（`tools/md.py` 实现）：

| 语法 | 作用 |
| --- | --- |
| `[[文本\|相对路径]]` | 站内链接（自动加相对前缀） |
| `![[图注\|alt\|文件名.png]]` | 插图，自动指向 `_images/` |
| `:::note` / `:::tip` / `:::warning` … `:::` | 提示框（对应 RTD 的 admonition） |

## 8. 关于本站

- 主题、配色、侧边栏、代码高亮全部沿用官方站的 `sphinx_rtd_theme` 静态资源，**离线可用**；
- 图片（`_images/`）来自官方文档，用于教学演示；
- 内容基于 ROS 2 Humble 官方文档（Apache-2.0）整理翻译，命令与输出保持原样。
