"""06 多 tag 融合：单 tag 位姿 vs 9-tag 板一次性求解（含真值对比）。

合成一块 3x3 AprilTag 板（tag 8 cm、间隔 2 cm），以已知位姿"拍"进画面，
加高斯噪声后分别用：
  A) 检出面积最大的单个 tag 求位姿，再把板中心外推到相机系
  B) 全部角点 + 已知板布局，一次 solvePnP
统计板中心的位置误差与抖动。

用法：
    python 06_multi_tag_fusion.py
产物：
    out/06_fusion.json
"""

from __future__ import annotations

import json
from pathlib import Path

import cv2
import numpy as np

import april_utils as U

HERE = Path(__file__).resolve().parent
OUT = HERE / "out"

K = U.K_DEFAULT
DIST = np.zeros((5, 1))
TAG_M = 0.08
EXT = 0.28                    # 板边长：3*0.08 + 2*0.02
FLIP = np.diag([1.0, -1.0, -1.0])   # 与 april_utils.object_points 的 y 向上约定对齐


def build_board():
    board = cv2.aruco.GridBoard((3, 3), TAG_M, 0.02, U.dict_of("36h11"))
    img = board.generateImage((600, 600), marginSize=0, borderBits=1)
    centers = {tid: o.reshape(-1, 3).mean(0) for tid, o in enumerate(board.getObjPoints())}
    return board, img, centers


def render(board_img, rvec, tvec, seed, noise=8.0):
    src = np.array([[0, 0], [599, 0], [599, 599], [0, 599]], np.float32)
    obj = np.array([[0, 0, 0], [EXT, 0, 0], [EXT, EXT, 0], [0, EXT, 0]], np.float64)
    proj, _ = cv2.projectPoints(obj, rvec.reshape(3, 1), tvec.reshape(3, 1), K, DIST)
    M = cv2.getPerspectiveTransform(src, proj.reshape(-1, 2).astype(np.float32))
    H, W = 480, 640
    warp = cv2.warpPerspective(board_img, M, (W, H))
    mask = cv2.warpPerspective(np.full_like(board_img, 255), M, (W, H))
    img = np.full((H, W), 140, np.uint8)
    img[mask > 200] = warp[mask > 200]
    img = cv2.GaussianBlur(img, (3, 3), 0)
    rng = np.random.default_rng(seed)
    img = np.clip(img.astype(np.float32) + rng.normal(0, noise, img.shape), 0, 255)
    return img.astype(np.uint8)


def rot_err_deg(R_a, R_b) -> float:
    return float(np.degrees(np.arccos(np.clip((np.trace(R_a.T @ R_b) - 1) / 2, -1, 1))))


def main() -> int:
    OUT.mkdir(parents=True, exist_ok=True)
    board, board_img, centers = build_board()
    det = U.detector("36h11", refine=cv2.aruco.CORNER_REFINE_SUBPIX)

    rvec_gt = np.array([0.12, -0.18, 0.08])
    tvec_gt = np.array([0.0, 0.0, 0.75])
    R_gt = cv2.Rodrigues(rvec_gt)[0]
    center_board = np.array([EXT / 2, EXT / 2, 0.0])
    truth = tvec_gt + R_gt @ center_board

    single_pos, single_rot, board_pos, board_rot = [], [], [], []
    for seed in range(15):
        img = render(board_img, rvec_gt, tvec_gt, seed)
        corners, ids, _ = det.detectMarkers(img)
        if ids is None or len(np.asarray(ids).ravel()) == 0:
            continue
        ids = np.asarray(ids).ravel()

        # A) 单 tag
        area = [cv2.contourArea(c.reshape(-1, 2).astype(np.float32)) for c in corners]
        k = int(np.argmax(area))
        tid = int(ids[k])
        _, rv, tv = U.solve_pose(corners[k], TAG_M, K, DIST)
        R1 = cv2.Rodrigues(rv)[0]
        p1 = tv.ravel() + R1 @ FLIP @ (center_board - centers[tid])
        single_pos.append(np.linalg.norm(p1 - truth) * 1000)
        single_rot.append(rot_err_deg(R1 @ FLIP, R_gt))

        # B) 全部 tag 一次求解
        objp, imgp = board.matchImagePoints(corners, ids)
        _, rv2, tv2 = cv2.solvePnP(objp, imgp, K, DIST, flags=cv2.SOLVEPNP_ITERATIVE)
        R2 = cv2.Rodrigues(rv2)[0]
        p2 = tv2.ravel() + R2 @ center_board
        board_pos.append(np.linalg.norm(p2 - truth) * 1000)
        board_rot.append(rot_err_deg(R2, R_gt))

    res = {
        "frames": len(single_pos),
        "single_tag": {"pos_err_mm": round(float(np.mean(single_pos)), 2),
                       "jitter_mm": round(float(np.std(single_pos)), 2),
                       "rot_err_deg": round(float(np.mean(single_rot)), 2)},
        "nine_tag_board": {"pos_err_mm": round(float(np.mean(board_pos)), 2),
                           "jitter_mm": round(float(np.std(board_pos)), 2),
                           "rot_err_deg": round(float(np.mean(board_rot)), 2)},
    }
    print(json.dumps(res, ensure_ascii=False, indent=2))
    (OUT / "06_fusion.json").write_text(json.dumps(res, ensure_ascii=False, indent=2),
                                        encoding="utf-8")
    print("输出: out/06_fusion.json")

    assert res["nine_tag_board"]["pos_err_mm"] < res["single_tag"]["pos_err_mm"], \
        "多 tag 融合应优于单 tag"
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
