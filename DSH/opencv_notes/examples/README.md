# 示例脚本

五个脚本都**不需要摄像头和显示器**：图像/视频由 numpy 合成，结果写入 `out/`。
它们覆盖了手册里的主干 API，跑一遍就能确认环境可用，也可以直接当模板改。

| 脚本 | 演示内容 | 产出 |
| --- | --- | --- |
| `01_image_io_demo.py` | `imread` 三种标志、中文路径、通道拆分、ROI 视图、边框、拼图 | `out/01_source.png`、`out/01_montage.png` |
| `02_draw_and_trackbar.py` | 线/矩形/圆/椭圆/多边形/文字、检测框标签、半透明叠加、阈值参数扫描 | `out/02_shapes.png`、`out/02_annotated.png`、`out/02_threshold_sweep.png` |
| `03_processing_pipeline.py` | 灰度 → CLAHE → 双边滤波 → Otsu → 形态学 → 轮廓 → Canny/Sobel | `out/03_scene.png`、`out/03_result.png`、`out/03_stages.png` |
| `04_contours_and_match.py` | 轮廓属性/面积过滤/多边形逼近、模板匹配多目标、霍夫圆 | `out/04_contours.png`、`out/04_template.png`、`out/04_circles.png` |
| `05_video_pipeline.py` | 合成 mp4、`VideoWriter`、MOG2 背景减除、LK 稀疏光流、轨迹绘制 | `out/05_source.mp4`、`out/05_result.mp4`、`out/05_keyframes.png` |

## 运行

```bash
cd /home/liuqichen121/TheCode/DSH/opencv_notes/examples
python3 01_image_io_demo.py
python3 02_draw_and_trackbar.py          # 加 --gui 可在有显示器时弹窗
python3 03_processing_pipeline.py
python3 04_contours_and_match.py
python3 05_video_pipeline.py
```

## 约定

- 所有脚本都是 `main() -> int` + `raise SystemExit(main())`，失败时用断言直接报错。
- 路径统一基于 `Path(__file__).resolve().parent`，不受当前工作目录影响。
- 输出目录 `out/` 会自动创建，可以随时删除重跑。
- 示例中每个关键步骤前都有注释，对应手册的章节。

## 环境要求

- Python 3.9+
- `opencv-python >= 4.4`（SIFT 在主模块）
- `numpy >= 1.20`

检查：

```bash
python3 -c "import cv2 as cv, numpy as np; print(cv.__version__, np.__version__)"
```
