"""02 最小训练闭环：train → val → 读 results.csv。

用法：
    python 02_train_min.py                       # coco8，3 epoch，imgsz=320（约 30 秒）
    python 02_train_min.py --epochs 30 --imgsz 640
    python 02_train_min.py --data /path/my.yaml --weights yolo26n.pt

说明：
    这是"验证链路"用的脚本，不是训练脚本模板。真实项目请参考 05 章的参数组合。
"""

from __future__ import annotations

import argparse
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = HERE / "out"


def default_data() -> str:
    for p in (Path("/home/liuqichen121/TheCode/DSH/datasets/coco8/data.yaml"),
              Path("/home/liuqichen121/TheCode/DSH/datasets/coco8.yaml")):
        if p.exists():
            return str(p)
    try:
        import ultralytics

        return str(Path(ultralytics.__file__).parent / "cfg" / "datasets" / "coco8.yaml")
    except Exception:
        return "coco8.yaml"


def default_weights() -> str:
    for p in (HERE.parent / "weights" / "yolo26n.pt", HERE / "yolo26n.pt"):
        if p.exists():
            return str(p)
    return "yolo26n.pt"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--data", default=default_data())
    ap.add_argument("--weights", default=default_weights())
    ap.add_argument("--epochs", type=int, default=3)
    ap.add_argument("--imgsz", type=int, default=320)
    ap.add_argument("--batch", type=int, default=4)
    ap.add_argument("--device", default="0")
    args = ap.parse_args()

    from ultralytics import YOLO

    model = YOLO(args.weights)
    print(f"模型: {args.weights}  任务: {model.task}  类别数: {len(model.names)}")

    results = model.train(
        data=args.data,
        epochs=args.epochs,
        imgsz=args.imgsz,
        batch=args.batch,
        device=args.device,
        project=str(OUT / "runs"),
        name="train_min",
        exist_ok=True,
        plots=True,
        verbose=True,
    )

    save_dir = Path(results.save_dir)
    best = save_dir / "weights" / "best.pt"
    print(f"\n训练完成 → {save_dir}")
    print("产物：")
    for p in sorted(save_dir.iterdir()):
        print("  ", p.name, "(dir)" if p.is_dir() else f"{p.stat().st_size/1024:.0f} KB")

    # ---------- 验证 ----------
    m = YOLO(str(best))
    met = m.val(data=args.data, imgsz=args.imgsz, batch=args.batch,
                device=args.device, verbose=False, plots=False)
    print(f"\n验证: mAP50={met.box.map50:.4f}  mAP50-95={met.box.map:.4f}  "
          f"P={met.box.mp:.4f}  R={met.box.mr:.4f}")
    print("推理速度:", {k: round(v, 2) for k, v in met.speed.items()})

    # ---------- 逐类指标 ----------
    print("\n逐类（前 8 类）:")
    for row in met.summary()[:8]:
        print(f"  {row['Class']:<14} P={row['Box-P']:.3f} R={row['Box-R']:.3f} "
              f"mAP50-95={row['mAP50-95']:.3f} n={row['Instances']}")

    # ---------- results.csv ----------
    try:
        import polars as pl

        df = pl.read_csv(save_dir / "results.csv")
        print("\nresults.csv 列名:", df.columns)
        best_row = df.sort("metrics/mAP50-95(B)", descending=True).row(0, named=True)
        print(f"最佳 epoch: {int(best_row['epoch'])}  "
              f"mAP50-95={best_row['metrics/mAP50-95(B)']:.4f}")
    except Exception as e:
        print("读 results.csv 跳过:", e)

    if not best.exists():
        raise AssertionError("没有生成 best.pt")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
