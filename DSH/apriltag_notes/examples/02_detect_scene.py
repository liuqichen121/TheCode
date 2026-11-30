"""02 检测多张 AprilTag：合成一个场景 → 检测 → 标注 → 统计。

用法：
    python 02_detect_scene.py
    python 02_detect_scene.py --image photo.jpg      # 换成真实照片

产物：
    out/02_detected.jpg     标注图
    out/02_detections.json  id / 角点 / 中心 / 朝向
"""

from __future__ import annotations

import argparse
import json
from pathlib import Path

import cv2
import numpy as np

import april_utils as U

HERE = Path(__file__).resolve().parent
OUT = HERE / "out"


def synth_scene() -> np.ndarray:
    """把 4 张 tag 贴到同一张 720x960 画布的不同位置/角度/大小。"""
    H, W = 720, 960
    bg = np.full((H, W), 120, np.uint8)
    # (id, 中心x, 中心y, 目标边长px, 旋转角)
    layout = [(0, 200, 200, 170, 0), (1, 620, 190, 140, 20),
              (2, 330, 540, 240, -30), (3, 780, 560, 110, 45)]
    for tid, cx, cy, side, ang in layout:
        tag = U.make_tag("36h11", tid, side)
        if ang:
            M = cv2.getRotationMatrix2D((tag.shape[1] / 2 - 0.5, tag.shape[0] / 2 - 0.5), ang, 1.0)
            tag = cv2.warpAffine(tag, M, (tag.shape[1], tag.shape[0]),
                                 flags=cv2.INTER_NEAREST, borderValue=255)
        h, w = tag.shape
        x0, y0 = int(cx - w / 2), int(cy - h / 2)
        roi = bg[y0:y0 + h, x0:x0 + w]
        # 只把"非纯白静区"之外的内容贴上去，保留背景
        paint = tag < 250
        roi[paint] = tag[paint]
    return cv2.GaussianBlur(bg, (3, 3), 0)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--image", default=None)
    ap.add_argument("--family", default="36h11")
    ap.add_argument("--refine", default="subpix", choices=["none", "subpix", "contour", "apriltag"])
    args = ap.parse_args()

    OUT.mkdir(parents=True, exist_ok=True)

    if args.image:
        img = cv2.imread(args.image, cv2.IMREAD_GRAYSCALE)
        if img is None:
            raise FileNotFoundError(args.image)
        src = args.image
    else:
        img = synth_scene()
        src = "(synthetic 720x960)"
        cv2.imwrite(str(OUT / "02_scene.png"), img)

    refine = {"none": cv2.aruco.CORNER_REFINE_NONE,
              "subpix": cv2.aruco.CORNER_REFINE_SUBPIX,
              "contour": cv2.aruco.CORNER_REFINE_CONTOUR,
              "apriltag": cv2.aruco.CORNER_REFINE_APRILTAG}[args.refine]

    det = U.detector(args.family, refine=refine)
    corners, ids, rejected = det.detectMarkers(img)

    # 兼容 4.x（ids 形状 (N,1)）与 5.x（(N,)）；空结果可能是 None 也可能是空数组
    n = 0 if ids is None else len(np.asarray(ids).ravel())
    ids_flat = [] if ids is None else np.asarray(ids).ravel().tolist()
    print(f"图像: {src}  {img.shape[1]}x{img.shape[0]}  精化={args.refine}")
    print(f"检出 {n} 个 tag，候选被拒 {0 if rejected is None else len(rejected)} 个象限")
    print("IDs:", ids_flat)

    rows = []
    for i, (c, tid) in enumerate(zip(corners, ids_flat)):
        pts = c.reshape(-1, 2)
        center = pts.mean(axis=0)
        # 用第一条边的角度粗略表示朝向（度）
        v = pts[1] - pts[0]
        angle = float(np.degrees(np.arctan2(v[1], v[0])))
        print(f"  id={tid:2d}  center=({center[0]:.1f},{center[1]:.1f})  "
              f"边长≈{np.linalg.norm(v):.1f}px  边角度={angle:.1f}°")
        rows.append({"id": int(tid), "center": center.round(2).tolist(),
                     "corners": pts.round(2).tolist(), "side_px": round(float(np.linalg.norm(v)), 2),
                     "angle_deg": round(angle, 2)})

    vis = U.draw_result(img, corners, ids)
    cv2.imwrite(str(OUT / "02_detected.jpg"), vis)
    (OUT / "02_detections.json").write_text(json.dumps(rows, ensure_ascii=False, indent=2),
                                            encoding="utf-8")
    print("输出: out/02_detected.jpg, out/02_detections.json")

    if not args.image and n != 4:
        raise AssertionError(f"合成场景里 4 个 tag 应全部检出，实际 {n}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
