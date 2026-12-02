# 安装

本页说明官方 `ros2` 分支**受支持**的安装路径。

## 支持的平台

| 项 | 要求 |
| --- | --- |
| 操作系统 | **Ubuntu 24.04** |
| ROS | **ROS 2 Jazzy** |
| GPU | NVIDIA 显卡，且宿主机驱动正常 |
| CUDA | **CUDA 12.x** 用户态（供 CuPy 使用） |

:::warning
`main` 分支对应传统 ROS 1 线，**不要把那里的安装步骤用到本分支**。
:::

## 工作空间准备

创建 ROS 2 工作空间，并**显式 clone `ros2` 分支**：

```bash
mkdir -p ~/ros2_ws/src
cd ~/ros2_ws/src
git clone -b ros2 https://github.com/leggedrobotics/elevation_mapping_cupy.git
```

编译前先 source ROS 2 Jazzy：

```bash
source /opt/ros/jazzy/setup.bash
```

## 系统依赖

用 `rosdep` 安装 ROS 相关依赖：

```bash
cd ~/ros2_ws
rosdep install --from-paths src --ignore-src --rosdistro jazzy -r -y \
  --skip-keys "cupy-cuda12x numpy_lessthan_2 simple-parsing"
```

包清单有意依赖 **CUDA 专用的 CuPy wheel** 与 **numpy<2** 约束。如果你本地的 rosdep 数据库里没有这几个 key，直接用 pip 装：

```bash
python3 -m pip install --upgrade pip
python3 -m pip install "numpy<2.0.0" simple-parsing cupy-cuda12x
```

想跑恢复出来的**语义示例**，还需要装一个与本地 PyTorch/CUDA 匹配的 `torchvision`：

```bash
python3 -m pip install torchvision
```

:::note
`--skip-keys` 里的三个包必须手动处理，原因是：

- `cupy-cuda12x` 与 CUDA 版本强绑定，rosdep 给的版本不一定匹配；
- `numpy_lessthan_2` 是"约束"而不是包名；
- `simple-parsing` 在部分发行版里没有 rosdep key。

`numpy<2` 的限制来自 CuPy 与部分 ROS 二进制包的 ABI 兼容性 —— **不要随便升到 numpy 2**。
:::

## 编译

同时编译核心建图包与仓库内的语义传感器包：

```bash
cd ~/ros2_ws
colcon build \
  --symlink-install \
  --packages-up-to semantic_sensor elevation_mapping_cupy \
  --cmake-args -DBUILD_TESTING=ON
```

叠加（overlay）工作空间：

```bash
source ~/ros2_ws/install/setup.bash
```

## 快速验证

### 1. 确认 CuPy 能看到 GPU

```bash
python3 -c "import cupy as cp; print(cp.cuda.runtime.getDeviceCount())"
```

应当输出 **1 或更大的整数**。如果是 0 或抛异常，先修驱动/CUDA 用户态。

### 2. 跑包测试

```bash
cd ~/ros2_ws
colcon test --packages-select elevation_mapping_cupy --event-handlers console_direct+
```

### 3. 语义包单元测试

```bash
PYTEST_DISABLE_PLUGIN_AUTOLOAD=1 python3 -m pytest \
  src/elevation_mapping_cupy/sensor_processing/semantic_sensor/test -q
```

### 4. ROS 2 集成测试（含 CI 里的 DDS workaround）

```bash
ros2 daemon stop
FASTDDS_BUILTIN_TRANSPORTS=UDPv4 python3 -m launch_testing.launch_test \
  src/elevation_mapping_cupy/elevation_mapping_cupy/test/test_tf_gridmap_integration.py
```

:::tip
`ros2 daemon stop` + `FASTDDS_BUILTIN_TRANSPORTS=UDPv4` 是容器/CI 环境里最常见的两个 DDS 发现问题的解法。测试卡住先试这两条。
:::

## 容器工作流

仓库在 `docker/` 下仍提供 Docker 方案。想要**固定的 ROS2/CUDA 用户态**时用它，但**容器仍然需要访问宿主机的 GPU 驱动**：

```bash
cd ~/ros2_ws/src/elevation_mapping_cupy/docker
./run.sh
```

## 发布验证状态

v2.2.0（ROS 2 / Jazzy）的发布验证使用固定的 GPU CI 容器，在 **NVIDIA RTX 4090** 上完成。具体的测试范围与部署说明见 [[ROS 2 Jazzy v2.2.0 Release|release_notes/jazzy_release.html]]。
