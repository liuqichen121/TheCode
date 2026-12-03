#!/usr/bin/env bash
# 启动相机差速小车世界。默认运行中文 GUI；--server 用于无窗口相机/运动验证。
# 参数会继续传给 gz sim。GUI 配置仅在启动时加载一次，不依赖用户保存的空配置。
set -euo pipefail
gazebo_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
if [[ "${1:-}" == "--server" ]]; then
    shift
    exec "$gazebo_dir/gz.sh" sim -s --headless-rendering "$gazebo_dir/worlds/vision_arena.sdf" "$@"
fi
exec "$gazebo_dir/gz.sh" sim -r --gui-config "$gazebo_dir/gui.config" \
    "$gazebo_dir/worlds/vision_arena.sdf" "$@"
