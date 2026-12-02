# 初级：命令行交互工具

这一组教程不需要写任何代码，全部用 `ros2` 命令 + `turtlesim` + `rqt` 完成。**目标是先建立"ROS 2 是怎么跑起来的"直觉**，后面写 C++/Python 时才不会懵。

按顺序做，每篇 5–20 分钟：

1. [[配置环境|Tutorials/Beginner-CLI-Tools/Configuring-ROS2-Environment.html]] —— `source` 到底做了什么、`ROS_DOMAIN_ID` 怎么用
2. [[使用 turtlesim, ros2, rqt|Tutorials/Beginner-CLI-Tools/Introducing-Turtlesim.html]] —— 第一个能动的机器人
3. [[理解节点|Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Nodes.html]] —— `node list / info`
4. [[理解 topics|Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Topics.html]] —— 发布/订阅、`echo`、`pub`
5. [[理解服务|Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Services.html]] —— 请求/响应、`call`
6. [[理解参数|Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Parameters.html]] —— `get/set/dump/load`
7. [[理解 actions|Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Actions.html]] —— goal/feedback/result
8. [[使用 rqt_console 查看日志|Tutorials/Beginner-CLI-Tools/Using-Rqt-Console.html]] —— 日志级别与过滤
9. [[启动多个节点|Tutorials/Beginner-CLI-Tools/Launching-Multiple-Nodes.html]] —— launch 文件初体验
10. [[记录和回放数据|Tutorials/Beginner-CLI-Tools/Recording-And-Playing-Back-Data.html]] —— `ros2 bag`

## 这一组教程的"骨架"

```text
                         ┌──────────────┐
                         │  /turtlesim  │  节点（单一职责）
                         └──────┬───────┘
    topic  /turtle1/cmd_vel  ◄──┘  持续数据流（发布/订阅）
    topic  /turtle1/pose     ──►   持续数据流（发布/订阅）
    service /spawn           ──►   一问一答（请求/响应）
    action  /turtle1/rotate_absolute  长任务（goal→feedback→result）
    parameter background_r   ──►   配置项（可读写、可持久化）
```

五个概念，五种"数据怎么走"的方式：

| 概念 | 方向 | 时机 | 一句话 |
| --- | --- | --- | --- |
| topic | 单向、多对多 | 持续 | "有数据就发，谁听都行" |
| service | 双向、一对一 | 调用瞬间 | "我问一句，你答一句" |
| action | 双向、一对一 | 长任务 | "派个活，干的过程要汇报，能叫停" |
| parameter | 节点内部 | 启动/运行 | "这个节点的设置" |
| launch | — | 启动 | "一次把整个系统拉起来" |

## 学完应该能做到

- [ ] 看到 `rqt_graph` 的一张图，能说出"谁给谁发数据、走的是什么类型的消息"
- [ ] 用 `ros2 topic pub` 手动驱动一台仿真机器人
- [ ] 用 `ros2 param` 改配置、dump 出 YAML、启动时加载
- [ ] 录一段 bag，换台机器 `play` 出来

## 下一步

进入 **初级：客户端库**，开始写代码：[[创建工作空间|https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Creating-A-Workspace/Creating-A-Workspace.html]]。
