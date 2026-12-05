#!/usr/bin/env bash
# 一键桌面联调：构建→Gazebo双图像→精确摆位/实际光心面板→终端定位属性。
# --test在启动后自动执行协同测试；默认仅手动控制。退出终端程序时清理本脚本启动的子进程。
set -euo pipefail
vision_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$vision_dir"
./tools/fetch_yolo_model.sh
mkdir -p build-gazebo
exec 9>build-gazebo/demo.lock
flock -n 9 || { echo '双车联调已在运行，请使用已打开的窗口。'; exit 1; }
./gazebo/gz.sh --exec env -u CMAKE_PREFIX_PATH cmake -S . -B build-gazebo -DVISION_WITH_GAZEBO=ON -DVISION_GAZEBO_CHECKS=ON -DVISION_SIM_CONSOLE=ON -DCMAKE_BUILD_TYPE=Release
./gazebo/gz.sh --exec cmake --build build-gazebo --parallel 4
children=()
cleanup(){ trap - EXIT INT TERM; for pid in "${children[@]}"; do kill -TERM -- "-$pid" 2>/dev/null || true; done; }
trap cleanup EXIT INT TERM
setsid ./gazebo/run.sh >build-gazebo/demo-gazebo.log 2>&1 & children+=("$!")
setsid ./gazebo/gz.sh --exec ./build-gazebo/vision_sim_console config/fleet.json >build-gazebo/demo-panel.log 2>&1 & children+=("$!")
if [[ "${1:-}" == "--test" ]]; then
  setsid bash -c 'sleep 4; echo "[TEST] 开始自动协同测试，期间请勿手动驾驶。"; exec ./gazebo/gz.sh --exec ./build-gazebo/vision_sim_console --test config/fleet.json' > >(tee build-gazebo/cooperative-test.log) & children+=("$!")
fi
prefix=()
if [[ -n "${VISION_CPUSET:-}" ]]; then prefix=(taskset -c "$VISION_CPUSET"); fi
echo '主车：箭头/S；从车：I K J L/空格。位置面板可精确摆位，Ctrl+C退出整套联调。'
setsid "${prefix[@]}" ./gazebo/gz.sh --exec ./build-gazebo/vision_node --fleet config/fleet.json & children+=("$!")
wait "${children[-1]}"
