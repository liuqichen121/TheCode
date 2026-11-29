"""04 轮廓与匹配：轮廓属性/过滤、模板匹配多目标、霍夫圆。

运行：python3 04_contours_and_match.py
"""

from __future__ import annotations

from pathlib import Path

import cv2 as cv
import numpy as np

OUT = Path(__file__).resolve().parent / "out"


# ---------- 轮廓 ----------

def make_shapes(w: int = 720, h: int = 420) -> np.ndarray:
    mask = np.zeros((h, w), np.uint8)
    cv.circle(mask, (140, 200), 75, 255, -1)
    cv.rectangle(mask, (280, 90), (450, 300), 255, -1)
    tri = np.array([[560, 320], [640, 90], [700, 330]], np.int32).reshape(-1, 1, 2)
    cv.fillPoly(mask, [tri], 255)
    cv.circle(mask, (620, 60), 12, 255, -1)      # 小噪点，应被面积过滤掉
    return mask


def contour_report(mask: np.ndarray, min_area: int = 1500) -> tuple[np.ndarray, list[dict]]:
    contours, _ = cv.findContours(mask, cv.RETR_EXTERNAL, cv.CHAIN_APPROX_SIMPLE)
    vis = cv.cvtColor(mask, cv.COLOR_GRAY2BGR)
    vis[:] = (20, 20, 20)
    cv.drawContours(vis, contours, -1, (60, 60, 60), 1)

    found = []
    for c in contours:
        area = cv.contourArea(c)
        if area < min_area:
            continue

        peri = cv.arcLength(c, True)
        approx = cv.approxPolyDP(c, 0.02 * peri, True)
        x, y, w, h = cv.boundingRect(c)
        M = cv.moments(c)
        cx = int(M["m10"] / M["m00"]) if M["m00"] else x + w // 2
        cy = int(M["m01"] / M["m00"]) if M["m00"] else y + h // 2
        circularity = 4 * np.pi * area / (peri ** 2) if peri else 0.0

        found.append({
            "area": area, "bbox": (x, y, w, h), "vertices": len(approx),
            "center": (cx, cy), "circularity": circularity,
            "extent": area / (w * h),
        })

        cv.rectangle(vis, (x, y), (x + w, y + h), (0, 255, 0), 2)
        cv.drawContours(vis, [c], -1, (0, 180, 255), 2)
        cv.drawContours(vis, [approx], -1, (255, 0, 255), 2)
        cv.circle(vis, (cx, cy), 4, (0, 0, 255), -1)
        cv.putText(vis, f"{len(approx)}v", (x, max(y - 8, 14)),
                   cv.FONT_HERSHEY_SIMPLEX, 0.6, (255, 255, 255), 1, cv.LINE_AA)

    found.sort(key=lambda d: d["area"], reverse=True)
    return vis, found


# ---------- 模板匹配 ----------

def draw_marker(img: np.ndarray, x: int, y: int, size: int = 60) -> None:
    cv.rectangle(img, (x, y), (x + size - 1, y + size - 1), (45, 45, 45), -1)
    c = (x + size // 2, y + size // 2)
    cv.circle(img, c, size // 3, (220, 220, 220), 2)
    cv.circle(img, c, size // 7, (255, 255, 255), -1)
    cv.line(img, (x + 8, c[1]), (x + size - 9, c[1]), (170, 170, 170), 1)
    cv.line(img, (c[0], y + 8), (c[0], y + size - 9), (170, 170, 170), 1)


def make_match_scene(w: int = 900, h: int = 560) -> tuple[np.ndarray, tuple[int, int, int, int]]:
    rng = np.random.default_rng(3)
    bg = rng.integers(60, 130, (h, w, 3), dtype=np.uint8)
    scene = cv.GaussianBlur(bg, (0, 0), 4)

    positions = [(90, 80), (410, 240), (700, 420)]
    for x, y in positions:
        draw_marker(scene, x, y)

    template_rect = (positions[0][0], positions[0][1], 60, 60)
    return scene, template_rect


def find_all(res: np.ndarray, threshold: float, tw: int, th: int,
             max_count: int = 20) -> list[tuple[float, int, int]]:
    ys, xs = np.where(res >= threshold)
    candidates = sorted(((float(res[y, x]), int(x), int(y)) for y, x in zip(ys, xs)),
                        reverse=True)
    picked: list[tuple[float, int, int]] = []
    for score, x, y in candidates:
        if all(abs(x - px) > tw * 0.6 or abs(y - py) > th * 0.6
               for _, px, py in picked):
            picked.append((score, x, y))
        if len(picked) >= max_count:
            break
    return picked


# ---------- 霍夫圆 ----------

def make_circles(w: int = 520, h: int = 360) -> np.ndarray:
    img = np.full((h, w, 3), 30, np.uint8)
    for center, radius in [((130, 180), 55), ((280, 120), 40), ((400, 230), 65)]:
        cv.circle(img, center, radius, (210, 210, 210), 3, cv.LINE_AA)
    return img


def main() -> int:
    OUT.mkdir(parents=True, exist_ok=True)

    # --- 轮廓 ---
    mask = make_shapes()
    vis, found = contour_report(mask)
    print("有效轮廓数:", len(found))
    for item in found:
        print(f"  area={item['area']:.0f} vertices={item['vertices']} "
              f"center={item['center']} circularity={item['circularity']:.2f} "
              f"extent={item['extent']:.2f}")
    if len(found) != 3:
        raise AssertionError(f"面积过滤后应为 3 个，实际 {len(found)}")
    cv.imwrite(str(OUT / "04_contours.png"), vis)

    # --- 模板匹配 ---
    scene, (tx, ty, tw, th) = make_match_scene()
    template = scene[ty:ty + th, tx:tx + tw].copy()
    gray = cv.cvtColor(scene, cv.COLOR_BGR2GRAY)
    tmpl_gray = cv.cvtColor(template, cv.COLOR_BGR2GRAY)

    res = cv.matchTemplate(gray, tmpl_gray, cv.TM_CCOEFF_NORMED)
    matches = find_all(res, threshold=0.9, tw=tw, th=th)
    print("模板匹配结果数:", len(matches), [round(m[0], 3) for m in matches])
    if len(matches) != 3:
        raise AssertionError(f"期望 3 个匹配，实际 {len(matches)}")

    vis_match = scene.copy()
    for score, x, y in matches:
        cv.rectangle(vis_match, (x, y), (x + tw, y + th), (0, 255, 0), 2)
        cv.putText(vis_match, f"{score:.2f}", (x, max(y - 6, 14)),
                   cv.FONT_HERSHEY_SIMPLEX, 0.5, (255, 255, 255), 1, cv.LINE_AA)
    cv.imwrite(str(OUT / "04_template.png"), vis_match)

    # 对比：TM_SQDIFF 要取最小值
    res_sq = cv.matchTemplate(gray, tmpl_gray, cv.TM_SQDIFF_NORMED)
    min_val, _, min_loc, _ = cv.minMaxLoc(res_sq)
    print(f"TM_SQDIFF_NORMED min={min_val:.3f} at {min_loc}")

    # --- 霍夫圆 ---
    circles_img = make_circles()
    circles_gray = cv.cvtColor(circles_img, cv.COLOR_BGR2GRAY)
    circles_gray = cv.GaussianBlur(circles_gray, (9, 9), 2)
    circles = cv.HoughCircles(circles_gray, cv.HOUGH_GRADIENT, dp=1.2, minDist=60,
                              param1=100, param2=30, minRadius=25, maxRadius=90)
    vis_circles = circles_img.copy()
    count = 0
    if circles is not None:
        for x, y, r in np.uint16(np.around(circles[0])):
            cv.circle(vis_circles, (x, y), r, (0, 255, 0), 2)
            cv.circle(vis_circles, (x, y), 2, (0, 0, 255), 3)
            count += 1
    print("霍夫圆检测数:", count)
    if count < 3:
        raise AssertionError("至少应检测到 3 个圆")
    cv.imwrite(str(OUT / "04_circles.png"), vis_circles)

    print("输出:", OUT)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
