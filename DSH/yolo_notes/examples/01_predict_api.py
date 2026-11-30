"""01 预测 API：一次看懂 Results 里有什么。

用法：
    python 01_predict_api.py                      # 用 assets/bus.jpg
    python 01_predict_api.py --source imgs/       # 目录
    python 01_predict_api.py --source 0           # 摄像头（需要显示器）

输出：
    out/01_annotated.jpg     带框的图
    out/01_boxes.json        结构化结果（下游系统可直接吃）
"""

from __future__ import annotations

import argparse
import json
from pathlib import Path

from ultralytics import YOLO

HERE = Path(__file__).resolve().parent
OUT = HERE / "out"


def default_weights() -> str:
    for p in (HERE.parent / "weights" / "yolo26n.pt", HERE / "yolo26n.pt"):
        if p.exists():
            return str(p)
    return "yolo26n.pt"          # 本地没有就自动下载（5 MB）


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--source", default=str(HERE / "assets" / "bus.jpg"))
    ap.add_argument("--weights", default=default_weights())
    ap.add_argument("--conf", type=float, default=0.25)
    ap.add_argument("--classes", default=None, help="只看某些类，如 0,2")
    args = ap.parse_args()

    OUT.mkdir(parents=True, exist_ok=True)
    classes = [int(c) for c in args.classes.split(",")] if args.classes else None

    model = YOLO(args.weights)
    print("task:", model.task, "| 类别数:", len(model.names))

    # ---------- 1) 一次前向 ----------
    results = model(args.source, conf=args.conf, classes=classes, verbose=False)
    print(f"共 {len(results)} 个输入")

    rows = []
    for r in results:
        n = len(r.boxes)
        print(f"\n{r.path}  shape={r.orig_shape}  检出 {n} 个")
        print(f"  耗时: preprocess={r.speed['preprocess']:.1f}ms "
              f"inference={r.speed['inference']:.1f}ms postprocess={r.speed['postprocess']:.1f}ms")

        # xyxy 是原图像素坐标；conf/cls 是 tensor
        for box, score, c in zip(r.boxes.xyxy.tolist(), r.boxes.conf.tolist(), r.boxes.cls.tolist()):
            name = r.names[int(c)]
            print(f"  {name:<12} {score:.3f}  "
                  f"[{box[0]:.0f},{box[1]:.0f},{box[2]:.0f},{box[3]:.0f}]")
            rows.append({
                "image": Path(r.path).name,
                "class_id": int(c),
                "class": name,
                "conf": round(score, 4),
                "xyxy": [round(v, 1) for v in box],
            })

        # 一张图存一份可视化
        if n:
            r.save(str(OUT / "01_annotated.jpg"))

    (OUT / "01_boxes.json").write_text(
        json.dumps(rows, ensure_ascii=False, indent=2), encoding="utf-8"
    )
    print(f"\n共 {len(rows)} 个目标 → out/01_boxes.json")
    print("polars 表格（前 5 行）:\n", results[0].to_df().head(5))

    if not rows:
        raise AssertionError("一个目标都没检出，检查输入颜色通道/conf")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
