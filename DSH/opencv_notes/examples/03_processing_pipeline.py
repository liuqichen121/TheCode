"""03 预处理流水线：灰度 -> CLAHE -> 去噪 -> Otsu -> 形态学 -> 轮廓。

合成一张"光照不均 + 噪声 + 三个目标"的图，走完整条链路，
打印每一步的统计量，并把中间结果拼成一张对照图。
运行：python3 03_processing_pipeline.py
"""

from __future__ import annotations

from pathlib import Path

import cv2 as cv
import numpy as np

OUT = Path(__file__).resolve().parent / "out"


def make_scene(w: int = 720, h: int = 480) -> np.ndarray:
    """暗色渐变背景 + 3 个亮色目标 + 高斯噪声 + 一小块阴影。"""
    rng = np.random.default_rng(7)

    # 背景：从左到右由暗到稍亮，模拟光照不均
    scene = np.zeros((h, w), np.uint8)
    scene[:, :] = np.linspace(25, 95, w, dtype=np.uint8)[None, :]

    # 三个目标（画图函数要求 uint8）
    cv.circle(scene, (150, 240), 70, 225, -1)
    cv.rectangle(scene, (290, 130), (430, 300), 235, -1)
    tri = np.array([[560, 330], [640, 120], [690, 340]], np.int32).reshape(-1, 1, 2)
    cv.fillPoly(scene, [tri], 215)

    # 阴影：一块暗矩形，制造"全局阈值切不干净"的效果
    cv.rectangle(scene, (0, 380), (300, 480), 15, -1)

    # 噪声
    noisy = scene.astype(np.float32) + rng.normal(0, 6, scene.shape)
    return np.clip(noisy, 0, 255).astype(np.uint8)


def preprocess(bgr: np.ndarray) -> dict[str, np.ndarray]:
    gray = cv.cvtColor(bgr, cv.COLOR_BGR2GRAY)

    clahe = cv.createCLAHE(clipLimit=2.0, tileGridSize=(8, 8))
    enhanced = clahe.apply(gray)

    denoised = cv.bilateralFilter(enhanced, d=9, sigmaColor=75, sigmaSpace=75)

    otsu_value, binary = cv.threshold(denoised, 0, 255,
                                      cv.THRESH_BINARY + cv.THRESH_OTSU)

    kernel = cv.getStructuringElement(cv.MORPH_ELLIPSE, (5, 5))
    opened = cv.morphologyEx(binary, cv.MORPH_OPEN, kernel, iterations=1)
    cleaned = cv.morphologyEx(opened, cv.MORPH_CLOSE, kernel, iterations=2)

    edges = cv.Canny(denoised, otsu_value * 0.5, otsu_value)

    # 梯度（演示 CV_64F 的必要性）
    sobel_x = cv.convertScaleAbs(cv.Sobel(denoised, cv.CV_64F, 1, 0, ksize=3))
    sobel_y = cv.convertScaleAbs(cv.Sobel(denoised, cv.CV_64F, 0, 1, ksize=3))
    sobel = cv.addWeighted(sobel_x, 0.5, sobel_y, 0.5, 0)

    return {
        "gray": gray,
        "clahe": enhanced,
        "denoised": denoised,
        "binary": binary,
        "cleaned": cleaned,
        "edges": edges,
        "sobel": sobel,
        "otsu_value": np.array([otsu_value], np.float64),
    }


def analyze(bgr: np.ndarray, mask: np.ndarray, min_area: int = 800) -> tuple[np.ndarray, list]:
    contours, _ = cv.findContours(mask, cv.RETR_EXTERNAL, cv.CHAIN_APPROX_SIMPLE)
    vis = bgr.copy()
    found = []

    for c in contours:
        area = cv.contourArea(c)
        if area < min_area:
            continue
        x, y, w, h = cv.boundingRect(c)
        peri = cv.arcLength(c, True)
        approx = cv.approxPolyDP(c, 0.02 * peri, True)
        m = cv.moments(c)
        cx = int(m["m10"] / m["m00"]) if m["m00"] else x + w // 2
        cy = int(m["m01"] / m["m00"]) if m["m00"] else y + h // 2

        found.append({
            "area": area,
            "bbox": (x, y, w, h),
            "vertices": len(approx),
            "center": (cx, cy),
            "circularity": 4 * np.pi * area / (peri ** 2) if peri else 0.0,
        })

        cv.rectangle(vis, (x, y), (x + w, y + h), (0, 255, 0), 2)
        cv.drawContours(vis, [c], -1, (0, 200, 255), 1)
        cv.circle(vis, (cx, cy), 4, (0, 0, 255), -1)
        cv.putText(vis, f"{int(area)}px2", (x, max(y - 8, 14)),
                   cv.FONT_HERSHEY_SIMPLEX, 0.5, (255, 255, 255), 1, cv.LINE_AA)

    found.sort(key=lambda d: d["area"], reverse=True)
    return vis, found


def to_bgr(img: np.ndarray) -> np.ndarray:
    if img.ndim == 2:
        return cv.cvtColor(img, cv.COLOR_GRAY2BGR)
    return img


def montage(images: list[np.ndarray], labels: list[str], cols: int = 2,
            cell: tuple[int, int] = (360, 240)) -> np.ndarray:
    cw, ch = cell
    label_h = 26
    rows = (len(images) + cols - 1) // cols
    canvas = np.full((rows * (ch + label_h), cols * cw, 3), 24, np.uint8)
    for i, (im, label) in enumerate(zip(images, labels)):
        r, c = divmod(i, cols)
        top = r * (ch + label_h)
        left = c * cw
        panel = cv.resize(to_bgr(im), (cw, ch))
        canvas[top + label_h:top + label_h + ch, left:left + cw] = panel
        cv.putText(canvas, label, (left + 8, top + 18),
                   cv.FONT_HERSHEY_SIMPLEX, 0.55, (255, 255, 255), 1, cv.LINE_AA)
    return canvas


def main() -> int:
    OUT.mkdir(parents=True, exist_ok=True)

    gray_scene = make_scene()
    bgr = cv.cvtColor(gray_scene, cv.COLOR_GRAY2BGR)

    stages = preprocess(bgr)
    vis, found = analyze(bgr, stages["cleaned"])

    print("Otsu 阈值:", float(stages["otsu_value"][0]))
    print("前景像素占比: %.1f%%" % (100 * np.count_nonzero(stages["cleaned"]) / stages["cleaned"].size))
    print("检测到目标数:", len(found))
    for item in found:
        print(f"  area={item['area']:.0f} bbox={item['bbox']} "
              f"vertices={item['vertices']} center={item['center']} "
              f"circularity={item['circularity']:.2f}")

    if len(found) != 3:
        raise AssertionError(f"期望 3 个目标，实际 {len(found)} 个")

    cv.imwrite(str(OUT / "03_scene.png"), bgr)
    cv.imwrite(str(OUT / "03_result.png"), vis)
    cv.imwrite(str(OUT / "03_stages.png"), montage(
        [stages["gray"], stages["clahe"], stages["denoised"], stages["binary"],
         stages["cleaned"], stages["edges"], stages["sobel"], vis],
        ["gray", "CLAHE", "bilateral", "Otsu", "morph open+close", "Canny", "Sobel", "contours"],
    ))

    print("输出:", OUT / "03_stages.png")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
