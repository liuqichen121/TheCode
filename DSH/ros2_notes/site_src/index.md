# 教程

> **这一页是什么**：ROS 2 Humble 官方教程的中文导读 + 本站已完整翻译的部分。全部教程的英文原文在 [docs.ros.org/en/humble/Tutorials.html](https://docs.ros.org/en/humble/Tutorials.html)。

| 章节 | 内容 | 本站状态 |
| --- | --- | --- |
| [[初级：命令行交互工具\|Tutorials/Beginner-CLI-Tools.html]] | 10 篇，纯命令行玩转 turtlesim | **已全部翻译** |
| 初级：客户端库 | colcon、工作空间、包、pub/sub、service/client、自定义接口、参数、ros2doctor | 未翻译（外链原文） |
| 中级教程 | action、composable node、launch 深入、tf2、测试、URDF、RViz | 未翻译（外链原文） |
| 高级教程 | 性能、DDS、内存分配器、tracing、仿真器 | 未翻译（外链原文） |

## 学习路线（建议）

```text
① 装环境 → ② CLI 工具（10 篇，本站已译）
              ↓
        ③ 工作空间 + 包 + colcon
              ↓
        ④ 写 publisher / subscriber（Python 或 C++）
              ↓
        ⑤ 写 service / client
              ↓
        ⑥ 自定义 msg / srv / action
              ↓
        ⑦ launch / 参数 / tf2 / URDF
              ↓
        ⑧ 接真实机器人或 Gazebo/Webots 仿真
```

:::tip
**不要只读不敲**。ROS 2 的学习曲线几乎全在"环境没 source 对""名字写错""QoS 不匹配"这三类问题上，只有亲手跑过才会形成肌肉记忆。
:::

## 初级：客户端库（原文目录）

- [使用 colcon 构建包](https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Colcon-Tutorial.html)
- [创建工作空间](https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Creating-A-Workspace/Creating-A-Workspace.html)
- [创建 ROS 2 包](https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Creating-Your-First-ROS2-Package.html)
- [实现发布者与订阅者（C++）](https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Writing-A-Simple-Cpp-Publisher-And-Subscriber.html)
- [实现发布者与订阅者（Python）](https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Writing-A-Simple-Py-Publisher-And-Subscriber.html)
- [实现服务与客户端（C++）](https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Writing-A-Simple-Cpp-Service-And-Client.html)
- [实现服务与客户端（Python）](https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Writing-A-Simple-Py-Service-And-Client.html)
- [创建自定义 msg 和 srv](https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Custom-ROS2-Interfaces.html)
- [实现自定义接口](https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Single-Package-Define-And-Use-Interface.html)
- [在类中使用参数（C++）](https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Using-Parameters-In-A-Class-CPP.html)
- [在类中使用参数（Python）](https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Using-Parameters-In-A-Class-Python.html)
- [用 ros2doctor 排查问题](https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Getting-Started-With-Ros2doctor.html)

## 中级 / 高级（原文目录）

| 主题 | 入口 |
| --- | --- |
| action | [创建 action](https://docs.ros.org/en/humble/Tutorials/Intermediate/Creating-an-Action.html) · [实现 action 服务端/客户端](https://docs.ros.org/en/humble/Tutorials/Intermediate/Writing-an-Action-Server-Client/Py.html) |
| 组合节点 | [Composing multiple nodes](https://docs.ros.org/en/humble/Tutorials/Intermediate/Composition.html) |
| launch | [创建 launch 文件](https://docs.ros.org/en/humble/Tutorials/Intermediate/Launch/Creating-Launch-Files.html) |
| tf2 | [Introducing tf2](https://docs.ros.org/en/humble/Tutorials/Intermediate/Tf2/Tf2-Main.html) |
| URDF | [从零建机器人模型](https://docs.ros.org/en/humble/Tutorials/Intermediate/URDF/URDF-Main.html) |
| RViz | [RViz 用户指南](https://docs.ros.org/en/humble/Tutorials/Intermediate/RViz/RViz-User-Guide/RViz-User-Guide.html) |
| 测试 | [命令行运行测试](https://docs.ros.org/en/humble/Tutorials/Intermediate/Testing/Testing-Main.html) |
| 高级 | [topic 统计](https://docs.ros.org/en/humble/Tutorials/Advanced/Topic-Statistics-Tutorial/Topic-Statistics-Tutorial.html) · [ros2_tracing](https://docs.ros.org/en/humble/Tutorials/Advanced/ROS2-Tracing-Trace-and-Analyze.html) |

## 关于本站

- 内容基于 ROS 2 Humble 官方文档（Apache-2.0）整理与翻译，便于中文阅读；
- 已翻译部分保持原文的结构、命令与输出，只对表述做了中文润色，并补充了少量实操提示；
- 所有命令均以 **Humble + Ubuntu 22.04** 为准；其他发行版把 `humble` 换成你的发行版名即可。
