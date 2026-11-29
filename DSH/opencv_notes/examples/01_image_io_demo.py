"""01 图像 IO：读写、标志位、属性、通道、ROI、边框、拼图。

无 GUI 依赖：所有结果写入 examples/out/。
运行：python3 01_image_io_demo.py
"""

from __future__ import annotations

import os
from pathlib import Path

import cv2 as cv
import numpy as np

OUT = Path(__file__).resolve().parent / "out"


def imread_unicode(path: str | Path, flags: int = cv.IMREAD_COLOR) -> np.ndarray | None:
    """支持中文路径的 imread。"""
    data = np.fromfile(str(path), dtype=np.uint8)
    if data.size == 0:
        return None
    return cv.imdecode(data, flags)


def imwrite_unicode(path: str | Path, img: np.ndarray) -> bool:
    """支持中文路径的 imwrite。"""
    ext = os.path.splitext(str(path))[1]
    ok, buf = cv.imencode(ext, img)
    if ok:
        buf.tofile(str(path))
    return bool(ok)


def build_demo_image(w: int = 640, h: int = 360) -> np.ndarray:
    """合成一张有渐变、形状和文字的 BGR 图。"""
    img = np.zeros((h, w, 3), np.uint8)
    ramp = np.linspace(20, 200, w, dtype=np.uint8)
    img[:, :, 0] = ramp[None, :]
    img[:, :, 2] = ramp[::-1][None, :]
    img[:, :, 1] = 90

    cv.circle(img, (150, 180), 70, (0, 255, 0), -1, cv.LINE_AA)
    cv.rectangle(img, (300, 100), (470, 260), (0, 0, 255), -1)
    triangle = np.array([[540, 260], [610, 90], [630, 260]], np.int32).reshape(-1, 1, 2)
    cv.fillPoly(img, [triangle], (255, 255, 255), cv.LINE_AA)

    cv.putText(img, "OpenCV", (220, 330), cv.FONT_HERSHEY_SIMPLEX,
               1.0, (255, 255, 255), 2, cv.LINE_AA)
    return img


def montage(images: list[np.ndarray], cols: int = 3, gap: int = 8) -> np.ndarray:
    rows = (len(images) + cols - 1) // cols
    h = max(im.shape[0] for im in images)
    w = max(im.shape[1] for im in images)
    canvas = np.full((rows * h + (rows - 1) * gap, cols * w + (cols - 1) * gap, 3),
                     32, np.uint8)
    for i, im in enumerate(images):
        if im.ndim == 2:
            im = cv.cvtColor(im, cv.COLOR_GRAY2BGR)
        elif im.shape[2] == 4:
            im = cv.cvtColor(im, cv.COLOR_BGRA2BGR)
        r, c = divmod(i, cols)
        y, x = r * (h + gap), c * (w + gap)
        canvas[y:y + im.shape[0], x:x + im.shape[1]] = im
    return canvas


def main() -> int:
    OUT.mkdir(parents=True, exist_ok=True)

    original = build_demo_image()
    src_path = OUT / "01_source.png"
    assert cv.imwrite(str(src_path), original), "写图失败"

    # --- 1. 用不同标志位读图 ---
    color = cv.imread(str(src_path), cv.IMREAD_COLOR)
    gray = cv.imread(str(src_path), cv.IMREAD_GRAYSCALE)
    unchanged = cv.imread(str(src_path), cv.IMREAD_UNCHANGED)
    assert color is not None and gray is not None and unchanged is not None

    print(f"IMREAD_COLOR      shape={color.shape} dtype={color.dtype}")
    print(f"IMREAD_GRAYSCALE  shape={gray.shape} dtype={gray.dtype}")
    print(f"IMREAD_UNCHANGED  shape={unchanged.shape} dtype={unchanged.dtype}")
    print(f"size={color.size} ndim={color.ndim} bytes={color.nbytes}")

    # --- 2. 中文路径读写 ---
    cn_path = OUT / "示例图片_中文.png"
    assert imwrite_unicode(cn_path, original), "中文路径写图失败"
    back = imread_unicode(cn_path)
    assert back is not None and back.shape == original.shape
    print("中文路径读写 OK:", cn_path.name)

    # --- 3. 通道拆分（BGR）---
    b, g, r = cv.split(original)

    # --- 4. ROI 与切片是视图 ---
    roi = color[100:260, 300:470].copy()      # copy 避免改原图
    roi[:, :, :] = 255
    assert color[150, 350].tolist() == [0, 0, 255], "copy 之后不应影响原图"

    # --- 5. 边框 ---
    bordered = cv.copyMakeBorder(gray, 10, 10, 10, 10,
                                 cv.BORDER_REFLECT_101)
    print("bordered:", bordered.shape)

    # --- 6. 拼图并保存 ---
    panels = [
        original,
        gray,
        cv.cvtColor(gray, cv.COLOR_GRAY2BGR),
        cv.merge((b, np.zeros_like(g), np.zeros_like(r))),
        roi,
        cv.resize(bordered, (color.shape[1], color.shape[0])),
    ]
    sheet = montage(panels, cols=3)
    cv.putText(sheet, "color | gray | gray2bgr", (10, 28),
               cv.FONT_HERSHEY_SIMPLEX, 0.6, (255, 255, 255), 1, cv.LINE_AA)
    cv.imwrite(str(OUT / "01_montage.png"), sheet)

    # --- 7. 失败案例要检查返回值 ---
    assert cv.imread(str(OUT / "not_exist.png")) is None
    print("imread 失败返回 None：OK")

    print("输出目录:", OUT)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
