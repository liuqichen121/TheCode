"""AprilTag 笔记共用工具：合成渲染、位姿、绘图。

只依赖 opencv（>=4.7 的新 ArucoDetector API）与 numpy。
"""

from __future__ import annotations

import cv2
import numpy as np

FAMILIES = {
    "16h5": cv2.aruco.DICT_APRILTAG_16H5,
    "25h9": cv2.aruco.DICT_APRILTAG_25H9,
    "36h10": cv2.aruco.DICT_APRILTAG_36H10,
    "36h11": cv2.aruco.DICT_APRILTAG_36h11,
}

# 常用假想相机：f=600, 640x480
K_DEFAULT = np.array([[600.0, 0, 320.0],
                      [0, 600.0, 240.0],
                      [0, 0, 1.0]])


def dict_of(family: str = "36h11"):
    return cv2.aruco.getPredefinedDictionary(FAMILIES[family])


def detector(family: str = "36h11", refine: int = cv2.aruco.CORNER_REFINE_NONE,
             **params):
    """构造 ArucoDetector；params 可覆盖 DetectorParameters 的字段。"""
    p = cv2.aruco.DetectorParameters()
    p.cornerRefinementMethod = refine
    for k, v in params.items():
        if not hasattr(p, k):
            raise AttributeError(f"DetectorParameters 没有字段 {k}")
        setattr(p, k, v)
    return cv2.aruco.ArucoDetector(dict_of(family), p)


def make_tag(family: str, tag_id: int, side_px: int = 400, quiet_ratio: float = 0.15) -> np.ndarray:
    """生成带白色静区的 tag（generateImageMarker 本身不含静区）。"""
    marker = cv2.aruco.generateImageMarker(dict_of(family), tag_id, side_px, 1)
    pad = max(4, int(side_px * quiet_ratio))
    return cv2.copyMakeBorder(marker, pad, pad, pad, pad, cv2.BORDER_CONSTANT, value=255)


def render_tag(img_size, family, tag_id, side_m, rvec, tvec,
               K=K_DEFAULT, dist=None, s_px=400, quiet_ratio=0.15,
               blur: int = 3, noise: float = 0.0, seed: int = 0):
    """把 tag 以已知位姿"拍"进一张灰度图（z=0 平面，x 右 y 下）。"""
    if dist is None:
        dist = np.zeros((5, 1))
    sheet = make_tag(family, tag_id, s_px, quiet_ratio)
    pad = (sheet.shape[0] - s_px) / 2
    half = side_m / 2 * (1 + 2 * pad / s_px)          # 含静区的半边长（米）
    obj = np.array([[-half, -half, 0], [half, -half, 0],
                    [half, half, 0], [-half, half, 0]], np.float64)
    proj, _ = cv2.projectPoints(obj, np.asarray(rvec, np.float64).reshape(3, 1),
                                np.asarray(tvec, np.float64).reshape(3, 1), K, dist)
    proj = proj.reshape(-1, 2).astype(np.float32)

    h, w = sheet.shape
    src = np.array([[0, 0], [w - 1, 0], [w - 1, h - 1], [0, h - 1]], np.float32)
    M = cv2.getPerspectiveTransform(src, proj)

    H, W = img_size
    bg = np.full((H, W), 110, np.uint8)
    warped = cv2.warpPerspective(sheet, M, (W, H))
    mask = cv2.warpPerspective(np.full_like(sheet, 255), M, (W, H))
    out = bg.copy()
    out[mask > 200] = warped[mask > 200]

    if blur > 0:
        out = cv2.GaussianBlur(out, (blur, blur), 0)
    if noise > 0:
        rng = np.random.default_rng(seed)
        out = np.clip(out.astype(np.float32) + rng.normal(0, noise, out.shape), 0, 255).astype(np.uint8)
    # 返回的是"黑边方块"的像素宽（不含静区）：sheet 宽 × s_px/(s_px+2*pad)
    sheet_px = float(np.linalg.norm(proj[0] - proj[1]))
    marker_px = sheet_px * s_px / (s_px + 2 * pad)
    return out, marker_px


def object_points(side_m: float) -> np.ndarray:
    """SOLVEPNP_IPPE_SQUARE 要求的顺序：(-s/2,+s/2) (+s/2,+s/2) (+s/2,-s/2) (-s/2,-s/2)，y 向上。"""
    s = side_m / 2
    return np.array([[-s, s, 0], [s, s, 0], [s, -s, 0], [-s, -s, 0]], np.float32)


def solve_pose(corners_one: np.ndarray, side_m: float, K=K_DEFAULT, dist=None):
    """单个 tag 的位姿。返回 (ok, rvec, tvec)，tvec 单位与 side_m 一致。"""
    if dist is None:
        dist = np.zeros((5, 1))
    pts = np.asarray(corners_one, np.float32).reshape(-1, 2)
    return cv2.solvePnP(object_points(side_m), pts, K, dist,
                        flags=cv2.SOLVEPNP_IPPE_SQUARE)


def draw_result(img, corners, ids, rvecs=None, tvecs=None, K=K_DEFAULT, dist=None,
                axis_len=0.05):
    vis = cv2.cvtColor(img, cv2.COLOR_GRAY2BGR) if img.ndim == 2 else img.copy()
    if ids is None or len(ids) == 0:
        return vis
    cv2.aruco.drawDetectedMarkers(vis, corners, np.asarray(ids).reshape(-1, 1))
    if rvecs is not None:
        for rv, tv in zip(rvecs, tvecs):
            cv2.drawFrameAxes(vis, K, np.zeros((5, 1)) if dist is None else dist,
                              rv, tv, axis_len, 2)
    return vis


def rotate_yaw(deg: float) -> np.ndarray:
    """绕 z 轴（tag 法线）转 deg 度的 rvec。"""
    return np.array([0.0, 0.0, np.deg2rad(deg)])
