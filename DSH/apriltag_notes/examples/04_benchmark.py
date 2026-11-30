"""04 基准：家族的最小可检像素、检测速度、距离误差随 tag 像素宽变化。

用法：
    python 04_benchmark.py              # 全量（约 1 分钟）
    python 04_benchmark.py --quick      # 只测两个家族

产物：
    out/04_benchmark_<cv2 版本>.json
"""

from __future__ import annotations

import argparse
import json
import time
from pathlib import Path

import cv2
import numpy as np

import april_utils as U

HERE = Path(__file__).resolve().parent
OUT = HERE / "out"
SIDE_M = 0.10


def min_detectable(tag_family: str, z_range=(0.5, 8.0), step=0.1, blur=3) -> tuple[float, float]:
    """从近到远扫，记录最后一次成功检出的 (距离, tag 像素宽)。"""
    det = U.detector(tag_family)
    z_last, px_last = 0.0, 0.0
    for z in np.arange(z_range[0], z_range[1] + 1e-9, step):
        img, px = U.render_tag((480, 640), tag_family, 0, SIDE_M,
                               np.zeros(3), np.array([0.0, 0.0, float(z)]), blur=blur)
        _, ids, _ = det.detectMarkers(img)
        n = 0 if ids is None else len(np.asarray(ids).ravel())
        if n > 0:
            z_last, px_last = float(z), float(px)
    return z_last, px_last


def pose_error_vs_distance(tag_family: str) -> list[dict]:
    # 开亚像素 + 加噪声，模拟真实照片（纯合成硬边会被"完美量化"成 0 误差）
    det = U.detector(tag_family, refine=cv2.aruco.CORNER_REFINE_SUBPIX)
    rows = []
    for z in (0.5, 0.8, 1.2, 2.0, 3.0, 4.0):
        errs = []
        px = 0.0
        for seed in range(8):
            img, px = U.render_tag((480, 640), tag_family, 7, SIDE_M,
                                   np.zeros(3), np.array([0.0, 0.0, z]),
                                   blur=3, noise=10.0, seed=seed)
            corners, ids, _ = det.detectMarkers(img)
            if ids is None or len(np.asarray(ids).ravel()) == 0:
                continue
            ok, _rv, tv = U.solve_pose(corners[0], SIDE_M)
            errs.append(abs(float(tv.ravel()[2]) - z))
        if errs:
            rows.append({"z_m": z, "tag_px": round(px, 1),
                         "err_mm": round(float(np.mean(errs)) * 1000, 2),
                         "err_pct": round(float(np.mean(errs)) / z * 100, 2)})
    return rows


def speed(family: str, n_tags: int = 4, frames: int = 200) -> float:
    H, W = 640, 640
    img = np.full((H, W), 110, np.uint8)
    for i in range(n_tags):
        tag = U.make_tag(family, i, 120)
        x = 30 + (i % 2) * 300
        y = 30 + (i // 2) * 300
        img[y:y + tag.shape[0], x:x + tag.shape[1]] = tag
    det = U.detector(family)
    for _ in range(10):
        det.detectMarkers(img)
    t0 = time.perf_counter()
    for _ in range(frames):
        det.detectMarkers(img)
    return (time.perf_counter() - t0) / frames * 1000


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--quick", action="store_true")
    args = ap.parse_args()

    OUT.mkdir(parents=True, exist_ok=True)
    families = ["16h5", "36h11"] if args.quick else ["16h5", "25h9", "36h10", "36h11"]
    report = {"opencv": cv2.__version__, "families": [], "accuracy_36h11": [], "speed": []}

    print(f"== OpenCV {cv2.__version__}")
    print("== 最远可检距离（100 mm tag, f=600, 480x640, 3x3 模糊）")
    for fam in families:
        z, px = min_detectable(fam)
        print(f"  {fam:6s}: {z:4.1f} m  (tag ≈ {px:4.0f} px)")
        report["families"].append({"family": fam, "max_dist_m": round(z, 2),
                                   "tag_px_at_max": round(px, 1)})

    print("\n== 距离误差（36h11, 模糊+噪声 σ=10, 亚像素, 8 次平均）")
    for row in pose_error_vs_distance("36h11"):
        print(f"  z={row['z_m']:.1f} m (tag≈{row['tag_px']:4.0f}px): "
              f"{row['err_mm']:6.2f} mm ({row['err_pct']:.2f}%)")
        report["accuracy_36h11"].append(row)

    print("\n== 速度（640x640, 4 个 tag, CPU, 200 帧平均）")
    for fam in families:
        ms = speed(fam)
        print(f"  {fam:6s}: {ms:5.2f} ms/帧  ({1000/ms:4.0f} FPS)")
        report["speed"].append({"family": fam, "ms_per_frame": round(ms, 3)})

    dst = OUT / f"04_benchmark_{cv2.__version__}.json"
    dst.write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding="utf-8")
    print(f"\n输出: {dst}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
