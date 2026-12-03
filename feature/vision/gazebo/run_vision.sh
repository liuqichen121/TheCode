#!/usr/bin/env bash
# 持续处理 Gazebo 相机：配置可选 Transport 构建 → 编译 vision_node → 加载仿真专用配置。
# 传入的参数继续覆盖默认运行配置，例如 --max-frames 60、--record 路径、--dump 路径。
# 使用 gz.sh 的相同环境和分组；此脚本不启动世界，请先运行同目录 run.sh。
set -euo pipefail
gazebo_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
vision_dir="$(cd -- "$gazebo_dir/.." && pwd)"
"$gazebo_dir/gz.sh" --exec env -u CMAKE_PREFIX_PATH cmake \
    -S "$vision_dir" -B "$vision_dir/build-gazebo" \
    -DVISION_WITH_GAZEBO=ON -DCMAKE_BUILD_TYPE=Release
"$gazebo_dir/gz.sh" --exec cmake --build "$vision_dir/build-gazebo" --target vision_node --parallel 4
cd -- "$vision_dir"
mkdir -p build-gazebo/frames
exec "$gazebo_dir/gz.sh" --exec "$vision_dir/build-gazebo/vision_node" \
    --config "$gazebo_dir/vision.json" "$@"
