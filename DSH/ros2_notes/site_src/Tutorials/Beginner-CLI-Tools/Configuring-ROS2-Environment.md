# 配置环境

**目标**：学会配置 ROS 2 环境，知道 `source` 到底做了什么。

**教程等级**：初级　**预计时长**：5 分钟

## 背景

ROS 2 依赖 **shell 环境**来"组合工作空间"。

"工作空间（workspace）"是 ROS 术语，指你在系统上开发 ROS 2 的位置。ROS 2 自带的核心工作空间叫**底层空间（underlay）**，你自己新建的本地工作空间叫**上层空间（overlay）**。开发时通常会同时激活多个工作空间。

组合工作空间的好处是：可以同时装多个 ROS 2 发行版（例如 Humble 和 Jazzy），并在它们之间切换。

激活工作空间有两种方式：

1. 每打开一个新终端就 `source` 一次配置脚本；
2. 把 `source` 命令写进 shell 启动脚本，之后每次开新终端自动执行。

不 `source` 配置脚本，你就无法使用 `ros2` 命令，也找不到 ROS 2 的包 —— 换句话说，用不了 ROS 2。

## 前提条件

先完成 [[安装|https://docs.ros.org/en/humble/Installation.html]]。本教程假定你使用**二进制安装**；如果是从源码编译安装，配置脚本路径会不一样，而且不能使用 `sudo apt install ros-<distro>-<package>` 这类命令。不熟悉 shell 的话，建议先看一份 shell 入门教程。

## 任务

### 1. Source 配置脚本

每次打开新终端、要用 `ros2` 命令时，先执行：

```bash
# 如果你用的不是 bash，把 ".bash" 换成你的 shell 类型
# 常见的有：setup.bash、setup.sh、setup.zsh
source /opt/ros/humble/setup.bash
```

macOS（源码安装）：

```bash
. ~/ros2_install/ros2-osx/setup.bash
```

Windows（cmd）：

```bat
call C:\dev\ros2\local_setup.bat
```

:::note
具体路径取决于你的安装方式。如果命令报错，先确认脚本文件真的存在于该路径。
:::

### 2. 把 source 写进 shell 启动脚本

不想每次都手动 `source`，就把它加进启动脚本：

```bash
echo "source /opt/ros/humble/setup.bash" >> ~/.bashrc
```

撤销的话，用编辑器打开 `~/.bashrc`，删掉这一行即可。

macOS：

```bash
echo "source ~/ros2_install/ros2-osx/setup.bash" >> ~/.bash_profile
```

Windows（仅 PowerShell）：在"我的文档"里建一个 `WindowsPowerShell` 文件夹，在其中新建 `Microsoft.PowerShell_profile.ps1`，写入：

```powershell
C:\dev\ros2_humble\local_setup.ps1
```

每次都弹权限询问的话，执行一次：

```powershell
Unblock-File C:\dev\ros2_humble\local_setup.ps1
```

### 3. 检查环境变量

`source` 会设置一组必要的环境变量。后续 `ros2` 命令出问题时，先检查：

```bash
printenv | grep -i ROS
```

Windows：

```bat
set | findstr -i ROS
```

应能看到类似下面的输出：

```text
ROS_VERSION=2
ROS_PYTHON_VERSION=3
ROS_DISTRO=humble
```

`ROS_VERSION`、`ROS_DISTRO` 等变量没设置好的话，重新按安装教程做一遍。

#### 3.1 ROS_DOMAIN_ID

`ROS_DOMAIN_ID` 用来把一组 ROS 2 节点隔离到同一个"域"里：

```bash
export ROS_DOMAIN_ID=<your_domain_id>
echo "export ROS_DOMAIN_ID=<your_domain_id>" >> ~/.bashrc
```

- 同一台机器上跑多组互不干扰的节点（比如两个学生共用一台电脑）时非常有用；
- 取值范围建议 **0–101**（官方文档给出的安全区间），超出会有端口冲突风险；
- **同一域内的所有机器必须用同一个 `ROS_DOMAIN_ID`** 才能互相发现。

#### 3.2 ROS_LOCALHOST_ONLY

只允许本机通信（不出网卡）时：

```bash
export ROS_LOCALHOST_ONLY=1
echo "export ROS_LOCALHOST_ONLY=1" >> ~/.bashrc
```

适合：实验室网络有多台机器人、你只想连自己这台；或者网络里组播被禁用、发现不了别的机器。

:::warning
`ROS_LOCALHOST_ONLY` 只在 **Humble** 及更早版本有效；新版改用 `ROS_AUTOMATIC_DISCOVERY_RANGE`。另外它需要中间件支持（默认的 Fast DDS / Cyclone DDS 都支持）。
:::

## 总结

- `source` 是把工作空间"叠"到当前 shell 上的唯一方式；
- 想永久生效就写进 `~/.bashrc`；
- 多个机器人/多组实验用 `ROS_DOMAIN_ID` 隔离；
- 排错第一步永远是 `printenv | grep -i ROS`。

## 下一步

[[使用 turtlesim, ros2, rqt|Tutorials/Beginner-CLI-Tools/Introducing-Turtlesim.html]]
