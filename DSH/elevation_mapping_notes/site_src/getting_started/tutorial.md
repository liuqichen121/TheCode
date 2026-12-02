# 教程

本教程覆盖 `ros2` 分支在 ROS2/Jazzy 上**受支持**的 launch 文件。

想自己写后处理图层，请看 [[Plugins|usage/plugins.html]]。

## 启动核心节点

通用 launch 文件接受 `config/setups/` 下的**机器人专属配置**：

```bash
source /opt/ros/jazzy/setup.bash
source ~/ros2_ws/install/setup.bash

ros2 launch elevation_mapping_cupy elevation_mapping.launch.py \
  robot_config:=menzi/base.yaml \
  launch_rviz:=false
```

换一台机器人就换 YAML：

```bash
ros2 launch elevation_mapping_cupy elevation_mapping.launch.py \
  robot_config:=turtle_bot/turtle_bot_simple.yaml \
  launch_rviz:=true
```

:::note
`robot_config` 是**相对 `config/setups/` 的路径**，不是绝对路径；`launch_rviz` 决定是否顺手拉起 RViz（服务器上跑时关掉）。
:::

## 跑 TurtleBot3 示例

先装仿真包：

```bash
sudo apt install ros-jazzy-turtlebot3-gazebo ros-jazzy-turtlebot3-teleop
```

再启动示例：

```bash
export TURTLEBOT3_MODEL=waffle
ros2 launch elevation_mapping_cupy elevation_mapping_turtle.launch.py
```

第二个终端里遥控机器人：

```bash
source /opt/ros/jazzy/setup.bash
source ~/ros2_ws/install/setup.bash
export TURTLEBOT3_MODEL=waffle
ros2 run turtlebot3_teleop teleop_keyboard
```

按键：`w` 前进、`a` 左转、`s` 后退、`d` 右转、`x` 停止。

## 跑语义示例

语义工作流分两段：

1. `semantic_sensor` 从图像或点云生成语义通道；
2. `elevation_mapping_cupy` 把这些通道融合进地图图层。

点云语义示例：

```bash
ros2 launch elevation_mapping_cupy turtlesim_semantic_pointcloud_example.launch.py
```

图像语义示例：

```bash
ros2 launch elevation_mapping_cupy turtlesim_semantic_image_example.launch.py
```

两个 launch 都在 ROS2 分支上恢复并重新验证过。前置条件：`semantic_sensor` 已编译并 source；图像示例可能还需要本地安装与 PyTorch/CUDA 匹配的 `torchvision`。

## 测试 launch 面

发布流程会对所有随包发布的 launch 做显式检查。你可以在本地跑同样的覆盖：

**检查 launch 描述能否生成：**

```bash
ros2 launch elevation_mapping_cupy turtlesim_semantic_image_example.launch.py --print-description
ros2 launch elevation_mapping_cupy turtlesim_semantic_pointcloud_example.launch.py --print-description
```

**语义 launch 测试：**

```bash
colcon test --packages-select elevation_mapping_cupy \
  --ctest-args -R test_semantic_launch_descriptions
```

:::tip
`--print-description` 不启动任何节点，只是把 launch 展开后的节点列表打印出来。**改完 launch 先用它验证语法和参数替换**，比直接跑起来看报错快得多。
:::

## 常见问题

**找不到 GPU / `libcuda.so.1`：**

```bash
nvidia-smi
python3 -c "import cupy as cp; print(cp.cuda.runtime.getDeviceCount())"
```

**语义示例缺 torchvision：**

```bash
python3 -m pip install torchvision
```

**集成测试里 DDS 发现异常：**

```bash
ros2 daemon stop
FASTDDS_BUILTIN_TRANSPORTS=UDPv4 python3 -m launch_testing.launch_test \
  src/elevation_mapping_cupy/elevation_mapping_cupy/test/test_tf_gridmap_integration.py
```
