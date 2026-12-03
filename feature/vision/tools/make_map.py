#!/usr/bin/env python3
"""把一张场地图案（照片/设计稿）整理成定位模块可直接用的地图。

用法:
    python3 tools/make_map.py <原图> --width 3.2 --height 2.4 --mm-per-px 2 -o config/map.png

输出:
    - 正射地图 config/map.png（宽 = width / (mm_per_px/1000) 像素）
    - 可直接粘进 config/vision.json 的 localizer 片段

注意：输入的应是**正射**图案（扫描/设计稿/俯拍矫正后），透视照片请先做四点矫正。
"""

from __future__ import annotations

import argparse
import sys

import cv2 as cv


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("source", help="正射图案图")
    ap.add_argument("--width", type=float, default=3.2, help="场地宽（米）")
    ap.add_argument("--height", type=float, default=2.4, help="场地高（米）")
    ap.add_argument("--mm-per-px", type=float, default=2.0,
                    help="地图分辨率（毫米/像素），建议 1~2")
    ap.add_argument("-o", "--output", default="config/map.png")
    args = ap.parse_args()

    img = cv.imread(args.source, cv.IMREAD_COLOR)
    if img is None:
        print(f"读取失败: {args.source}", file=sys.stderr)
        return 1

    out_w = int(round(args.width / (args.mm_per_px / 1000.0)))
    out_h = int(round(args.height / (args.mm_per_px / 1000.0)))
    resized = cv.resize(img, (out_w, out_h), interpolation=cv.INTER_AREA)

    if not cv.imwrite(args.output, resized):
        print(f"写入失败: {args.output}", file=sys.stderr)
        return 1

    ratio = img.shape[1] / max(1, img.shape[0])
    print(f"已写出 {args.output}  {out_w}x{out_h}  ({args.mm_per_px} mm/px)")
    print(f"原图宽高比 {ratio:.3f}，场地宽高比 {args.width / args.height:.3f}"
          f"{'（一致）' if abs(ratio - args.width / args.height) < 0.02 else '（不一致，图像会被拉伸）'}")
    print()
    print('"localizer": {')
    print(f'  "backend": "floor_pattern",')
    print(f'  "mapImage": "{args.output}",')
    print(f'  "fieldWidthM": {args.width},')
    print(f'  "fieldHeightM": {args.height},')
    print(f'  "cameraHeightM": 0.5')
    print('}')
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
