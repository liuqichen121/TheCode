#!/usr/bin/env bash
# 主车集中运算：可选构建Gazebo输入→装配双车独立流水线；外部UDP测距不读取仿真真值。
# 相对配置路径以feature/vision为基准；参数追加给fleet入口。VISION_CPUSET可限定CPU核心。
set -euo pipefail
vision_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
"$vision_dir/gazebo/gz.sh" --exec env -u CMAKE_PREFIX_PATH cmake -S "$vision_dir" -B "$vision_dir/build-gazebo" -DVISION_WITH_GAZEBO=ON -DCMAKE_BUILD_TYPE=Release
"$vision_dir/gazebo/gz.sh" --exec cmake --build "$vision_dir/build-gazebo" --target vision_node --parallel 4
cd "$vision_dir"
mkdir -p build-gazebo
prefix=()
if [[ -n "${VISION_CPUSET:-}" ]]; then prefix=(taskset -c "$VISION_CPUSET"); fi
exec "${prefix[@]}" ./gazebo/gz.sh --exec ./build-gazebo/vision_node --fleet config/fleet.json "$@"
