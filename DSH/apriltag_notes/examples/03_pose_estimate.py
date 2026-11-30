"""03 位姿估计：求解 tag 相对相机的位姿，并画坐标轴；验证坐标约定与精度。

用法：
    python 03_pose_estimate.py
    python 03_pose_estimate.py --show-convention     # 演示 180° 现象与修正

产物：
    out/03_pose.jpg      带坐标轴的图（红=X 绿=Y 蓝=Z）
    out/03_pose.json     位姿数值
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

SIDE_M = 0.10          # tag 黑边边长 10 cm


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--show-convention", action="store_true")
    args = ap.parse_args()

    OUT.mkdir(parents=True, exist_ok=True)
    K = U.K_DEFAULT

    # ---------- 1) 合成一张"已知位姿"的图 ----------
    gt_rvec = np.array([0.15, -0.20, 0.10])       # 弧度
    gt_tvec = np.array([0.02, -0.01, 0.60])       # 米：相机前方 60 cm
    img, tag_px = U.render_tag((480, 640), "36h11", 3, SIDE_M, gt_rvec, gt_tvec, K=K)
    print(f"合成图: tag 宽 ≈ {tag_px:.0f}px, 真值 t = {gt_tvec} m")

    # ---------- 2) 检测 + 解位姿 ----------
    # 合成图边缘是"理想硬边"，不开亚像素精化反而更准；
    # 真实照片请改用 CORNER_REFINE_SUBPIX 或 CORNER_REFINE_APRILTAG
    det = U.detector("36h11", refine=cv2.aruco.CORNER_REFINE_NONE)
    corners, ids, _ = det.detectMarkers(img)
    if ids is None or len(np.asarray(ids).ravel()) == 0:
        raise AssertionError("没检出 tag")
    ok, rvec, tvec = U.solve_pose(corners[0], SIDE_M, K)
    print(f"solvePnP ok={ok}")
    print(f"估计 t = {np.round(tvec.ravel(), 4)} m")
    print(f"估计 r = {np.round(np.degrees(rvec.ravel()), 2)} 度 (rvec)")

    t_err = np.linalg.norm(tvec.ravel() - gt_tvec) * 1000
    print(f"平移误差: {t_err:.2f} mm ({t_err/1000/np.linalg.norm(gt_tvec)*100:.2f}%)")

    # ---------- 3) 坐标约定：OpenCV 的 tag 系 vs "x右 y下 z入tag" ----------
    R_gt, _ = cv2.Rodrigues(gt_rvec)
    R_est, _ = cv2.Rodrigues(rvec)
    F = np.diag([1.0, -1.0, -1.0])
    ang_raw = np.degrees(np.arccos(np.clip((np.trace(R_est.T @ R_gt) - 1) / 2, -1, 1)))
    ang_fix = np.degrees(np.arccos(np.clip((np.trace(R_est.T @ (R_gt @ F)) - 1) / 2, -1, 1)))
    print(f"旋转误差（直接用）: {ang_raw:.2f}°  ← 应接近 180，说明 y/z 轴反了")
    print(f"旋转误差（乘 F=diag(1,-1,-1) 后）: {ang_fix:.2f}°")

    # ---------- 4) 画轴 ----------
    vis = U.draw_result(img, corners, ids, [rvec], [tvec], K, axis_len=SIDE_M * 0.8)
    cv2.putText(vis, f"t=({tvec[0,0]:.2f},{tvec[1,0]:.2f},{tvec[2,0]:.2f})m",
                (10, 24), cv2.FONT_HERSHEY_SIMPLEX, 0.6, (0, 255, 255), 1, cv2.LINE_AA)
    cv2.imwrite(str(OUT / "03_pose.jpg"), vis)

    (OUT / "03_pose.json").write_text(json.dumps({
        "ground_truth": {"rvec": gt_rvec.tolist(), "tvec": gt_tvec.tolist(),
                         "side_m": SIDE_M},
        "estimated": {"rvec": rvec.ravel().tolist(), "tvec": tvec.ravel().tolist()},
        "t_error_mm": round(float(t_err), 3),
        "rot_error_deg_raw": round(float(ang_raw), 3),
        "rot_error_deg_after_flip": round(float(ang_fix), 3),
    }, ensure_ascii=False, indent=2), encoding="utf-8")
    print("输出: out/03_pose.jpg, out/03_pose.json")

    if args.show_convention:
        print("\n正对相机（R=I）时的结果：")
        img2, _ = U.render_tag((480, 640), "36h11", 0, SIDE_M,
                               np.zeros(3), np.array([0, 0, 0.8]), K=K)
        c2, i2, _ = det.detectMarkers(img2)
        ok2, rv2, tv2 = U.solve_pose(c2[0], SIDE_M, K)
        print("  rvec(deg) =", np.round(np.degrees(rv2.ravel()), 2),
              " tvec =", np.round(tv2.ravel(), 4))

    if t_err > 20 or ang_fix > 5:
        raise AssertionError("位姿误差过大，检查 object points 顺序/单位")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
