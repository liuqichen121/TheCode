#!/usr/bin/env bash
# 下载用于接口联调的COCO YOLOv8n ONNX，固定来源版本并验证SHA256。
# 它不是比赛玩偶分类器；自训模型请按docs/YOLO_TRAINING.md部署。
set -euo pipefail
vision_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
model="$vision_dir/models/yolov8n-coco.onnx"
expected=190ba5f1e61411a001683e349d6b2cdb0804c0dc67a5e34cd8ff6fd00ee54b4d
mkdir -p "$vision_dir/models"
if [[ -f "$model" ]] && echo "$expected  $model" | sha256sum --check --status; then echo 'YOLO示例模型已就绪'; exit 0; fi
tmp="$(mktemp "$vision_dir/models/yolo-download.XXXXXX")"
trap 'rm -f "$tmp"' EXIT
curl --location --fail --retry 2 --max-time 180 --output "$tmp" \
  https://huggingface.co/webml/yolov8n/resolve/85bc8d7/onnx/yolov8n.onnx
echo "$expected  $tmp" | sha256sum --check
mv "$tmp" "$model"
echo '已安装COCO示例模型；比赛玩偶需要另行训练。'
