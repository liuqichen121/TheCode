# 模型文件

`yolov8n-coco.onnx` 是用于接口联调的 COCO 80 类 YOLOv8n，不代表已经学会比赛玩偶。
由 [WebML 模型发布者](https://huggingface.co/webml/yolov8n/tree/85bc8d7/onnx) 提供的 ONNX 导出，
SHA256 `190ba5f1e61411a001683e349d6b2cdb0804c0dc67a5e34cd8ff6fd00ee54b4d`。
类别来自 [Ultralytics COCO 配置](https://github.com/ultralytics/ultralytics/blob/main/ultralytics/cfg/datasets/coco8.yaml)，保存在 `coco.names`。
下载命令：在视觉项目目录执行 `./tools/fetch_yolo_model.sh`。
原始 Ultralytics 模型遵循其 AGPL-3.0 / 商业许可条款；参考 [官方许可](https://www.ultralytics.com/license)。

自训模型放为 `dolls.onnx`；`dolls.names` 目前仅为三个示例类别，部署前须与训练标签一致。
大权重不纳入 Git。操作步骤见 [训练指南](../docs/YOLO_TRAINING.md)。
