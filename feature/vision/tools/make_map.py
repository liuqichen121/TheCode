#!/usr/bin/env python3
"""地图尺寸整理工具：将已有正射图案缩放到指定米/像素比例。

实现功能与输入参数：
    source 是正射原图；--width/--height 是场地宽高（米）；--mm-per-px
    是目标地图分辨率（毫米/像素）；-o/--output 指定保存路径。
    本脚本只读取命令行参数，不会读取或修改现有视觉 JSON 配置。

实现步骤：
    1. 用 argparse 解析参数，用 OpenCV 按 BGR 彩色图读取原图。
    2. 将毫米/像素换算成米/像素，用场地尺寸除以比例计算目标像素尺寸。
    3. 用 INTER_AREA 缩放并保存；比较原图与场地宽高比，提示可能的拉伸。
    4. 打印尺寸信息和 localizer 配置片段，供人工检查后填写到配置文件。

提供结果与边界：
    生成地图图片，正常返回 0；显式检查到读图/写图失败时返回 1。
    需要安装 cv2；输出父目录应预先存在，尺寸参数应为合理正数。
    部分 OpenCV/参数异常会直接抛出，当前未统一捕获。

用法:
    python3 tools/make_map.py <原图> --width 3.2 --height 2.4 --mm-per-px 2 -o config/map.png

输出:
    - 缩放后的地图 config/map.png（宽 = width / (mm_per_px/1000) 像素）
    - 可直接粘进 config/vision.json 的 localizer 片段

注意：输入的应是**正射**图案（扫描/设计稿/俯拍矫正后），透视照片请先做四点矫正。
"""

from __future__ import annotations

import argparse
import sys

import cv2 as cv


def main() -> int:
    # 命令行解析只转换参数类型；实际场地尺寸与原图比例需使用者确认。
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

    # 例如 3.2 米 / 0.002 米每像素 = 1600 像素；宽高分别计算会改变不匹配原图的比例。
    out_w = int(round(args.width / (args.mm_per_px / 1000.0)))
    out_h = int(round(args.height / (args.mm_per_px / 1000.0)))
    resized = cv.resize(img, (out_w, out_h), interpolation=cv.INTER_AREA)

    if not cv.imwrite(args.output, resized):
        print(f"写入失败: {args.output}", file=sys.stderr)
        return 1

    # 提示发生在保存之后，不会阻止缩放，也不会自动做透视或镜头畸变校正。
    ratio = img.shape[1] / max(1, img.shape[0])
    print(f"已写出 {args.output}  {out_w}x{out_h}  ({args.mm_per_px} mm/px)")
    print(f"原图宽高比 {ratio:.3f}，场地宽高比 {args.width / args.height:.3f}"
          f"{'（一致）' if abs(ratio - args.width / args.height) < 0.02 else '（不一致，图像会被拉伸）'}")
    print()
    # 只打印配置片段；cameraHeightM=0.5 是示例，正式使用需填写实际测量高度。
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
