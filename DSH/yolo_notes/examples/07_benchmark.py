"""07 速度基准：.pt(GPU/CPU) 与 .onnx(CPU) 的端到端延迟对比。

用法：
    python 07_benchmark.py                     # 用 yolo26n，640，100 次
    python 07_benchmark.py --imgsz 1280 --runs 50

说明：
    测的是"模型调用"耗时（含预处理与后处理），比只测 forward 更接近线上。
"""

from __future__ import annotations

import argparse
import time
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
OUT = HERE / "out"


def default_weights() -> str:
    for p in (HERE.parent / "weights" / "yolo26n.pt", HERE / "yolo26n.pt"):
        if p.exists():
            return str(p)
    return "yolo26n.pt"


def bench(model, source, runs: int, warmup: int = 10, **kw) -> float:
    for _ in range(warmup):
        model(source, verbose=False, **kw)
    t0 = time.perf_counter()
    for _ in range(runs):
        model(source, verbose=False, **kw)
    return (time.perf_counter() - t0) / runs * 1000


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--weights", default=default_weights())
    ap.add_argument("--imgsz", type=int, default=640)
    ap.add_argument("--runs", type=int, default=100)
    args = ap.parse_args()

    import torch
    from ultralytics import YOLO

    OUT.mkdir(parents=True, exist_ok=True)
    img_path = HERE / "assets" / "bus.jpg"
    arr = np.random.randint(0, 255, (720, 1280, 3), dtype=np.uint8)

    rows = []

    model = YOLO(args.weights)

    if torch.cuda.is_available():
        ms = bench(model, str(img_path), args.runs)
        rows.append(("pt (GPU)", f"{torch.cuda.get_device_name(0)[:28]}", args.imgsz, ms))
    else:
        print("没有可用 CUDA，跳过 GPU 项")

    ms = bench(model, str(img_path), args.runs, device="cpu")
    rows.append(("pt (CPU)", "torch CPU", args.imgsz, ms))

    # ONNX（存在就测）
    onnx = Path(args.weights).with_suffix(".onnx")
    if not onnx.exists():
        onnx = HERE.parent / "weights" / "yolo26n.onnx"
    if onnx.exists():
        m2 = YOLO(str(onnx))
        ms = bench(m2, str(img_path), max(20, args.runs // 2), device="cpu")
        rows.append(("onnx (CPU)", "onnxruntime", args.imgsz, ms))

    # 大图（1280x720 随机噪声，模拟视频帧）
    ms = bench(model, arr, max(20, args.runs // 2))
    rows.append(("pt (GPU) 1280x720", "numpy 数组", args.imgsz, ms))

    print("\n" + "=" * 66)
    print(f"{'后端':<20}{'设备':<30}{'imgsz':>6}{'ms/张':>9}{'FPS':>8}")
    print("-" * 66)
    for name, dev, sz, ms in rows:
        print(f"{name:<20}{dev:<30}{sz:>6}{ms:>9.2f}{1000/ms:>8.0f}")
    print("=" * 66)
    print("注：含预处理/后处理，比纯 forward 慢；首次运行含 warmup 已排除。")

    if not rows:
        raise AssertionError("没有任何基准结果")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
