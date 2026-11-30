"""05 对比两套实现：OpenCV aruco vs pupil-apriltags（同一张图）。

用法：
    python 05_compare_libs.py
    pip install pupil-apriltags   # 没装时脚本会自动跳过该部分

产物：
    out/05_compare.jpg       两者角点叠加（红=OpenCV, 绿=pupil）
    out/05_compare.json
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


def build_scene() -> np.ndarray:
    H, W = 640, 640
    img = np.full((H, W), 110, np.uint8)
    for tid in range(4):
        tag = U.make_tag("36h11", tid, 140)
        x = 30 + (tid % 2) * 300
        y = 30 + (tid // 2) * 300
        roi = img[y:y + tag.shape[0], x:x + tag.shape[1]]
        paint = tag < 250
        roi[paint] = tag[paint]
    return cv2.GaussianBlur(img, (3, 3), 0)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--frames", type=int, default=100)
    args = ap.parse_args()
    OUT.mkdir(parents=True, exist_ok=True)

    img = build_scene()
    cv2.imwrite(str(OUT / "05_input.png"), img)
    result = {}

    # ---------- OpenCV ----------
    det = U.detector("36h11")
    corners, ids, _ = det.detectMarkers(img)
    ids_cv = [] if ids is None else np.asarray(ids).ravel().tolist()
    print(f"OpenCV {cv2.__version__}: {len(ids_cv)} 个 tag  ids={ids_cv}")
    for _ in range(10):
        det.detectMarkers(img)
    t0 = time.perf_counter()
    for _ in range(args.frames):
        det.detectMarkers(img)
    ms_cv = (time.perf_counter() - t0) / args.frames * 1000
    print(f"  速度: {ms_cv:.3f} ms/帧  ({1000/ms_cv:.0f} FPS)")

    # 角点顺序（4.x: (N,1,2) / 5.x: 同）
    print("  角点顺序（tag0）:", corners[0].reshape(-1, 2).round(1).tolist())

    vis = cv2.cvtColor(img, cv2.COLOR_GRAY2BGR)
    for c in corners:
        cv2.polylines(vis, [c.reshape(-1, 2).astype(np.int32)], True, (0, 0, 255), 1)
    result["opencv"] = {"n": len(ids_cv), "ids": ids_cv, "ms_per_frame": round(ms_cv, 3)}

    # ---------- pupil-apriltags ----------
    try:
        import pupil_apriltags as pa
    except ModuleNotFoundError:
        print("\npupil-apriltags 未安装，跳过（pip install pupil-apriltags）")
        cv2.imwrite(str(OUT / "05_compare.jpg"), vis)
        (OUT / "05_compare.json").write_text(json.dumps(result, ensure_ascii=False, indent=2),
                                             encoding="utf-8")
        return 0

    d = pa.Detector(families="tag36h11")               # 默认 quad_decimate=2
    res = d.detect(img)
    ids_pa = sorted(r.tag_id for r in res)
    print(f"\npupil_apriltags {getattr(pa, '__version__', '?')}: {len(res)} 个 tag  ids={ids_pa}")
    for _ in range(10):
        d.detect(img)
    t0 = time.perf_counter()
    for _ in range(args.frames):
        d.detect(img)
    ms_pa = (time.perf_counter() - t0) / args.frames * 1000
    print(f"  速度: {ms_pa:.3f} ms/帧  ({1000/ms_pa:.0f} FPS)   [quad_decimate=2]")

    d1 = pa.Detector(families="tag36h11", quad_decimate=1.0, refine_edges=1)
    for _ in range(5):
        d1.detect(img)
    t0 = time.perf_counter()
    for _ in range(args.frames // 2):
        d1.detect(img)
    ms_pa1 = (time.perf_counter() - t0) / (args.frames // 2) * 1000
    print(f"  速度: {ms_pa1:.3f} ms/帧  ({1000/ms_pa1:.0f} FPS)   [quad_decimate=1]")

    # pupil 的角点顺序：逆时针，从右上开始
    r0 = next(r for r in res if r.tag_id == 0)
    print("  角点顺序（tag0）:", np.round(np.array(r0.corners).reshape(-1, 2), 1).tolist())

    # 位姿（需要 camera_params + tag_size）
    K = U.K_DEFAULT
    rp = d.detect(img, estimate_tag_pose=True,
                  camera_params=(K[0, 0], K[1, 1], K[0, 2], K[1, 2]),
                  tag_size=SIDE_M)[0]
    print(f"  位姿（tag{ rp.tag_id }）：t={np.round(rp.pose_t.ravel(), 3)}  "
          f"err={rp.pose_err:.2e}")
    print("  正对相机时 R ≈ diag(-1,-1,1)（与 OpenCV 的 (180°,0,0) 不同，见 04 章）")

    for r in res:
        pts = np.array(r.corners).reshape(-1, 2).astype(np.int32)
        cv2.polylines(vis, [pts], True, (0, 255, 0), 1)
        cv2.putText(vis, f"{r.tag_id}", tuple(pts[0]), cv2.FONT_HERSHEY_SIMPLEX,
                    0.6, (0, 255, 0), 2)
    cv2.imwrite(str(OUT / "05_compare.jpg"), vis)

    result["pupil"] = {"n": len(res), "ids": ids_pa,
                       "ms_qd2": round(ms_pa, 3), "ms_qd1": round(ms_pa1, 3)}
    (OUT / "05_compare.json").write_text(json.dumps(result, ensure_ascii=False, indent=2),
                                         encoding="utf-8")
    print("\n输出: out/05_compare.jpg, out/05_compare.json")

    if set(ids_cv) != set(ids_pa):
        raise AssertionError(f"两个库检测结果不一致: {ids_cv} vs {ids_pa}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
