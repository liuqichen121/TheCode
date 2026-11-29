"""02 绘图与交互：形状、文字、检测框标签、半透明叠加、参数扫描。

交互部分（鼠标/轨迹栏）只在带 GUI 的环境手动运行，这里用"参数扫描 + 拼图"
复现调参过程，保证脚本在无显示器环境也能跑。
运行：python3 02_draw_and_trackbar.py [--gui]
"""

from __future__ import annotations

import argparse
import os
from pathlib import Path

import cv2 as cv
import numpy as np

OUT = Path(__file__).resolve().parent / "out"


def draw_shapes() -> np.ndarray:
    canvas = np.zeros((420, 760, 3), np.uint8)

    cv.line(canvas, (40, 40), (260, 120), (255, 0, 0), 2, cv.LINE_AA)
    cv.rectangle(canvas, (300, 40), (450, 150), (0, 255, 0), 2, cv.LINE_AA)
    cv.rectangle(canvas, (480, 40), (560, 150), (0, 255, 0), -1)
    cv.circle(canvas, (120, 280), 60, (0, 0, 255), 3, cv.LINE_AA)
    cv.circle(canvas, (270, 280), 40, (0, 0, 255), -1)
    cv.ellipse(canvas, (430, 280), (90, 45), 30, 0, 360, (255, 255, 0), 2, cv.LINE_AA)

    pts = np.array([[600, 230], [680, 260], [650, 330], [590, 300]], np.int32)
    cv.polylines(canvas, [pts.reshape(-1, 1, 2)], True, (0, 255, 255), 2, cv.LINE_AA)

    cv.putText(canvas, "Hello OpenCV", (40, 390), cv.FONT_HERSHEY_SIMPLEX,
               0.9, (255, 255, 255), 2, cv.LINE_AA)
    return canvas


def put_text_with_background(img: np.ndarray, text: str, org: tuple[int, int],
                             font_scale: float = 0.6, thickness: int = 2) -> None:
    x, y = org
    (tw, th), baseline = cv.getTextSize(text, cv.FONT_HERSHEY_SIMPLEX,
                                        font_scale, thickness)
    y = max(y, th + baseline + 2)
    cv.rectangle(img, (x, y - th - baseline - 4), (x + tw + 4, y), (0, 0, 0), -1)
    cv.putText(img, text, (x + 2, y - baseline), cv.FONT_HERSHEY_SIMPLEX,
               font_scale, (255, 255, 255), thickness, cv.LINE_AA)


def draw_detection(img: np.ndarray, box: tuple[int, int, int, int],
                   label: str, score: float, color: tuple[int, int, int] = (0, 255, 0)) -> None:
    x1, y1, x2, y2 = box
    cv.rectangle(img, (x1, y1), (x2, y2), color, 2, cv.LINE_AA)

    text = f"{label} {score:.2f}"
    (tw, th), baseline = cv.getTextSize(text, cv.FONT_HERSHEY_SIMPLEX, 0.55, 2)
    ty = max(y1, th + baseline + 4)
    cv.rectangle(img, (x1, ty - th - baseline - 4), (x1 + tw + 4, ty), color, -1)
    cv.putText(img, text, (x1 + 2, ty - baseline), cv.FONT_HERSHEY_SIMPLEX,
               0.55, (0, 0, 0), 2, cv.LINE_AA)


def parameter_sweep(gray: np.ndarray, values: list[int]) -> np.ndarray:
    """模拟轨迹栏调阈值：每个值生成一张二值图，拼成对照表。"""
    panels = []
    for t in values:
        _, binary = cv.threshold(gray, t, 255, cv.THRESH_BINARY)
        panel = cv.cvtColor(binary, cv.COLOR_GRAY2BGR)
        put_text_with_background(panel, f"threshold={t}", (8, 24))
        panels.append(cv.resize(panel, (320, 200)))

    rows = (len(panels) + 2) // 3
    sheet = np.vstack([np.hstack(panels[i:i + 3]) for i in range(0, len(panels), 3)])
    return sheet.reshape(rows * 200, -1, 3)


def gui_demo(img: np.ndarray) -> None:
    """需要显示器与 GUI 后端；鼠标与轨迹栏的完整写法见 03 章。"""
    win = "draw (press ESC to quit)"
    cv.namedWindow(win, cv.WINDOW_NORMAL)
    cv.imshow(win, img)
    cv.waitKey(0)
    cv.destroyAllWindows()


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--gui", action="store_true", help="显示窗口（需要显示器）")
    args = parser.parse_args()

    OUT.mkdir(parents=True, exist_ok=True)

    canvas = draw_shapes()
    cv.imwrite(str(OUT / "02_shapes.png"), canvas)

    # 检测框标注 + 半透明掩码叠加
    vis = canvas.copy()
    draw_detection(vis, (60, 220, 180, 340), "circle", 0.97)
    draw_detection(vis, (300, 40, 450, 150), "rect", 0.88, color=(0, 200, 255))

    overlay = vis.copy()
    cv.rectangle(overlay, (0, 0), (760, 180), (0, 0, 255), -1)
    vis = cv.addWeighted(overlay, 0.25, vis, 0.75, 0)
    cv.imwrite(str(OUT / "02_annotated.png"), vis)

    # 阈值参数扫描（对应 GUI 里的轨迹栏）
    gray = np.tile(np.linspace(0, 255, 640, dtype=np.uint8), (360, 1))
    gray = cv.GaussianBlur(gray, (5, 5), 0)
    sheet = parameter_sweep(gray, [40, 80, 120, 160, 200, 240])
    cv.imwrite(str(OUT / "02_threshold_sweep.png"), sheet)

    print("形状图:", (OUT / "02_shapes.png").name)
    print("标注图:", (OUT / "02_annotated.png").name)
    print("阈值扫描:", sheet.shape)

    if args.gui:
        if os.environ.get("DISPLAY") or os.name == "nt":
            gui_demo(vis)
        else:
            print("没有 DISPLAY，跳过 GUI 演示")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
