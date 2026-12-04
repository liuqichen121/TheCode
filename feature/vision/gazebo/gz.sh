#!/usr/bin/env bash
# 为本场景统一 Gazebo 环境：隔离 ROS vendor 动态库、使用独立通信分组。
# 输入：与 gz 相同的子命令/参数；VISION_GZ_PARTITION 可覆盖默认分组。
# 输出：启动系统 Gazebo 工具或本机汉化包装器；不会修改父终端/系统的环境。
set -euo pipefail

gz_launcher="${VISION_GZ_LAUNCHER:-}"
if [[ -z "$gz_launcher" ]]; then
    if command -v gz-zh >/dev/null 2>&1; then
        gz_launcher="$(command -v gz-zh)"
    else
        gz_launcher=/usr/bin/gz
    fi
fi
if [[ ! -x "$gz_launcher" ]]; then
    echo "Gazebo 启动器不存在或不可执行：$gz_launcher" >&2
    exit 1
fi

# 后续全部子命令使用同样环境，避免 GUI、server、topic 命令连接到不同版本/分组。
unset LD_LIBRARY_PATH GZ_CONFIG_PATH GZ_SIM_GUI_PLUGIN_PATH GZ_SIM_SYSTEM_PLUGIN_PATH
unset GZ_GUI_PLUGIN_PATH GZ_RENDERING_PLUGIN_PATH GZ_SIM_SERVER_CONFIG_PATH
export PATH=/usr/local/bin:/usr/bin:/bin
# 双车版本使用新默认分组，避免连接仍暂停着的旧单车世界。
export GZ_PARTITION="${VISION_GZ_PARTITION:-vision_zh_ark_dual}"
gazebo_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
export GZ_SIM_RESOURCE_PATH="$gazebo_dir/models:$gazebo_dir${GZ_SIM_RESOURCE_PATH:+:$GZ_SIM_RESOURCE_PATH}"
# sdf 命令独立于模拟器，不会读取其资源查找回调；为离线校验另提供 SDF_PATH。
export SDF_PATH="$gazebo_dir/worlds:$gazebo_dir/models${SDF_PATH:+:$SDF_PATH}"
# 让视觉程序与工具共用同一套库搜索环境和分组，避免再次混用 ROS vendor 库。
if [[ "${1:-}" == "--exec" ]]; then
    shift
    exec "$@"
fi
exec "$gz_launcher" "$@"
