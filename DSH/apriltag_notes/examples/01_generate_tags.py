"""01 生成 AprilTag：单张 PNG + 可打印 A4 拼版。

用法：
    python 01_generate_tags.py                       # 36h11 id 0-9，单张 + A4 拼版
    python 01_generate_tags.py --family 16h5 --ids 0-5
    python 01_generate_tags.py --physical-mm 80      # 按 80mm 边长输出 300dpi

产物（out/）：
    tags/tag36h11_0000.png …         单张，含白静区
    sheet_A4_300dpi.png              可直接打印的 A4 拼版（含尺寸标注）
"""

from __future__ import annotations

import argparse
from pathlib import Path

import cv2
import numpy as np

HERE = Path(__file__).resolve().parent
OUT = HERE / "out"

FAMILIES = {
    "16h5": cv2.aruco.DICT_APRILTAG_16H5,
    "25h9": cv2.aruco.DICT_APRILTAG_25H9,
    "36h10": cv2.aruco.DICT_APRILTAG_36H10,
    "36h11": cv2.aruco.DICT_APRILTAG_36h11,
}

A4_300DPI = (2480, 3508)      # 宽, 高（300 dpi）


def make_tag(dict_id: int, tag_id: int, side_px: int, quiet_ratio: float = 0.15) -> np.ndarray:
    """生成含白色静区（quiet zone）的 tag。

    注意：generateImageMarker 只画黑边+数据位，**不含静区**；
    没有静区时检测率会大幅下降（实测裸 tag 直接检不到）。
    """
    marker = cv2.aruco.generateImageMarker(cv2.aruco.getPredefinedDictionary(dict_id),
                                           tag_id, side_px, 1)
    pad = max(4, int(side_px * quiet_ratio))
    return cv2.copyMakeBorder(marker, pad, pad, pad, pad,
                              cv2.BORDER_CONSTANT, value=255)


def make_sheet(tags: list[tuple[str, int, np.ndarray]], page=A4_300DPI,
               cols: int = 3, margin_px: int = 150) -> np.ndarray:
    """把多个 tag 拼到一张 A4 上，带名称/ID 标注。"""
    pw, ph = page
    sheet = np.full((ph, pw), 255, np.uint8)
    rows = (len(tags) + cols - 1) // cols
    cell_w = (pw - 2 * margin_px) // cols
    cell_h = (ph - 2 * margin_px) // max(rows, 1)

    for i, (fam, tid, img) in enumerate(tags):
        r, c = divmod(i, cols)
        h, w = img.shape[:2]
        scale = min(cell_w / w, cell_h / h) * 0.72
        nw, nh = int(w * scale), int(h * scale)
        resized = cv2.resize(img, (nw, nh), interpolation=cv2.INTER_NEAREST)
        x = margin_px + c * cell_w + (cell_w - nw) // 2
        y = margin_px + r * cell_h + (cell_h - nh) // 2 - 40
        sheet[y:y + nh, x:x + nw] = resized
        cv2.putText(sheet, f"{fam}  id={tid}", (x, y - 16),
                    cv2.FONT_HERSHEY_SIMPLEX, 1.1, 0, 2, cv2.LINE_AA)
        cv2.rectangle(sheet, (x, y), (x + nw - 1, y + nh - 1), 0, 2)

    cv2.putText(sheet, "print at 100% scale - do NOT fit to page", (margin_px, ph - 80),
                cv2.FONT_HERSHEY_SIMPLEX, 1.2, 0, 3, cv2.LINE_AA)
    return sheet


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--family", default="36h11", choices=sorted(FAMILIES))
    ap.add_argument("--ids", default="0-9", help="如 0-9 或 0,3,7")
    ap.add_argument("--side-px", type=int, default=600, help="黑边方块边长（像素）")
    ap.add_argument("--physical-mm", type=int, default=0,
                    help=">0 时按 300dpi 换算像素：side_px = mm/25.4*300")
    args = ap.parse_args()

    dict_id = FAMILIES[args.family]
    if "-" in args.ids:
        a, b = args.ids.split("-")
        ids = list(range(int(a), int(b) + 1))
    else:
        ids = [int(v) for v in args.ids.split(",")]

    side_px = args.side_px
    if args.physical_mm > 0:
        side_px = int(round(args.physical_mm / 25.4 * 300))
        print(f"物理边长 {args.physical_mm} mm @300dpi → {side_px} px")

    tag_dir = OUT / "tags"
    tag_dir.mkdir(parents=True, exist_ok=True)

    made = []
    for tid in ids:
        img = make_tag(dict_id, tid, side_px)
        path = tag_dir / f"tag{args.family}_{tid:04d}.png"
        assert cv2.imwrite(str(path), img), path
        made.append((args.family, tid, img))

    print(f"生成 {len(made)} 张：{tag_dir}")
    print("单张尺寸:", made[0][2].shape, "（含静区）")
    print("黑边边长:", side_px, "px")

    # 自检：生成完必须能被自己检测到
    detector = cv2.aruco.ArucoDetector(cv2.aruco.getPredefinedDictionary(dict_id),
                                       cv2.aruco.DetectorParameters())
    for fam, tid, img in made:
        _, got, _ = detector.detectMarkers(img)
        ok = got is not None and len(got) > 0 and int(np.asarray(got).ravel()[0]) == tid
        if not ok:
            raise AssertionError(f"自检失败：{fam} id={tid} 检测结果 {None if got is None else got.ravel()}")
    print(f"自检通过：{len(made)} 张全部可检出")

    sheet = make_sheet(made)
    sheet_path = OUT / "sheet_A4_300dpi.png"
    cv2.imwrite(str(sheet_path), sheet)
    print(f"A4 拼版：{sheet_path}  {sheet.shape}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
