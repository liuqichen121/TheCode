"""07 → 导出 ONNX 并用两种方式推理：ultralytics 直读 / 纯 onnxruntime 手写前后处理。

用法（需要 ultralytics + onnx + onnxruntime）：
    python 05_export_and_onnx_infer.py            # 用 assets/bus.jpg
    python 05_export_and_onnx_infer.py --img a.jpg

产物写到 out/：
    05_yolo26n.onnx           导出的模型
    05_ort_result.jpg         手写 ORT 后处理的标注图
    05_ultra_result.jpg       ultralytics 直读 onnx 的结果
"""

from __future__ import annotations

import argparse
import time
from pathlib import Path

import cv2
import numpy as np

HERE = Path(__file__).resolve().parent
OUT = HERE / "out"
COCO_NAMES = None  # 从 ultralytics 取，避免手抄 80 类出错


def letterbox(img: np.ndarray, new: int = 640, color=(114, 114, 114)):
    """等比缩放 + 居中填充，返回 (图, ratio, (dw, dh))。"""
    h, w = img.shape[:2]
    r = min(new / h, new / w)
    nw, nh = round(w * r), round(h * r)
    resized = cv2.resize(img, (nw, nh), interpolation=cv2.INTER_LINEAR)
    canvas = np.full((new, new, 3), color, np.uint8)
    dw, dh = (new - nw) // 2, (new - nh) // 2
    canvas[dh:dh + nh, dw:dw + nw] = resized
    return canvas, r, (dw, dh)


def nms(boxes: np.ndarray, scores: np.ndarray, iou_thr: float = 0.45) -> list[int]:
    idx = scores.argsort()[::-1]
    keep = []
    while idx.size:
        i = idx[0]
        keep.append(int(i))
        if idx.size == 1:
            break
        xx1 = np.maximum(boxes[i, 0], boxes[idx[1:], 0])
        yy1 = np.maximum(boxes[i, 1], boxes[idx[1:], 1])
        xx2 = np.minimum(boxes[i, 2], boxes[idx[1:], 2])
        yy2 = np.minimum(boxes[i, 3], boxes[idx[1:], 3])
        inter = np.clip(xx2 - xx1, 0, None) * np.clip(yy2 - yy1, 0, None)
        area_i = (boxes[i, 2] - boxes[i, 0]) * (boxes[i, 3] - boxes[i, 1])
        area_j = (boxes[idx[1:], 2] - boxes[idx[1:], 0]) * (boxes[idx[1:], 3] - boxes[idx[1:], 1])
        iou = inter / (area_i + area_j - inter + 1e-9)
        idx = idx[1:][iou <= iou_thr]
    return keep


def postprocess(output: np.ndarray, ratio: float, pad: tuple[int, int],
                orig_shape: tuple[int, int], conf_thr: float = 0.25):
    """output: (1, 84, N) -> xyxy 原图坐标 + 分数 + 类别。"""
    pred = output[0].T                       # (N, 84)
    scores_all = pred[:, 4:]                 # COCO 80 类
    cls_ids = scores_all.argmax(1)
    scores = scores_all.max(1)
    m = scores >= conf_thr
    if not m.any():
        return np.zeros((0, 4)), np.zeros(0), np.zeros(0, int)

    boxes = pred[m, :4]                      # cx, cy, w, h（letterbox 尺度）
    scores, cls_ids = scores[m], cls_ids[m]

    xyxy = np.empty_like(boxes)
    xyxy[:, 0] = boxes[:, 0] - boxes[:, 2] / 2
    xyxy[:, 1] = boxes[:, 1] - boxes[:, 3] / 2
    xyxy[:, 2] = boxes[:, 0] + boxes[:, 2] / 2
    xyxy[:, 3] = boxes[:, 1] + boxes[:, 3] / 2

    dw, dh = pad
    xyxy[:, [0, 2]] -= dw
    xyxy[:, [1, 3]] -= dh
    xyxy /= ratio

    h, w = orig_shape
    xyxy[:, [0, 2]] = xyxy[:, [0, 2]].clip(0, w - 1)
    xyxy[:, [1, 3]] = xyxy[:, [1, 3]].clip(0, h - 1)

    keep = nms(xyxy, scores, 0.45)
    return xyxy[keep], scores[keep], cls_ids[keep]


def default_weights() -> str:
    """优先用本仓库预置的权重，避免每次联网下载。"""
    for p in (HERE.parent / "weights" / "yolo26n.pt", HERE / "yolo26n.pt"):
        if p.exists():
            return str(p)
    return "yolo26n.pt"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--img", default=str(HERE / "assets" / "bus.jpg"))
    ap.add_argument("--weights", default=default_weights())
    args = ap.parse_args()

    OUT.mkdir(parents=True, exist_ok=True)
    img_path = Path(args.img)
    img = cv2.imread(str(img_path))
    if img is None:
        raise FileNotFoundError(img_path)

    # ---------- 1) 导出 ----------
    from ultralytics import YOLO

    model = YOLO(args.weights)
    exported = Path(model.export(format="onnx", imgsz=640))
    onnx_path = OUT / exported.name
    if exported.resolve() != onnx_path.resolve():
        onnx_path.write_bytes(exported.read_bytes())   # 导出在权重旁边，挪到 out/
    print(f"[export] {onnx_path.name}  {onnx_path.stat().st_size/1e6:.1f} MB")

    # ---------- 2) 纯 onnxruntime ----------
    import onnxruntime as ort

    sess = ort.InferenceSession(str(onnx_path), providers=["CPUExecutionProvider"])
    in_name = sess.get_inputs()[0].name
    out_shape = sess.get_outputs()[0].shape
    print(f"[ort] input={in_name} outputs={[(o.name, o.shape) for o in sess.get_outputs()]}")

    lb, ratio, pad = letterbox(img, 640)
    blob = lb[:, :, ::-1].transpose(2, 0, 1)[None].astype(np.float32) / 255.0   # BGR->RGB, NCHW
    blob = np.ascontiguousarray(blob)

    for _ in range(3):                     # warmup
        sess.run(None, {in_name: blob})
    t0 = time.perf_counter()
    for _ in range(20):
        out = sess.run(None, {in_name: blob})[0]
    dt = (time.perf_counter() - t0) / 20 * 1000
    print(f"[ort] output={out.shape}  {dt:.2f} ms/张 (CPU)")

    xyxy, scores, cls_ids = postprocess(out, ratio, pad, img.shape[:2])
    from ultralytics import YOLO as _Y

    names = _Y(args.weights).names
    vis = img.copy()
    for (x1, y1, x2, y2), s, c in zip(xyxy, scores, cls_ids):
        cv2.rectangle(vis, (int(x1), int(y1)), (int(x2), int(y2)), (0, 255, 0), 2)
        cv2.putText(vis, f"{names[int(c)]} {s:.2f}", (int(x1), max(int(y1) - 6, 12)),
                    cv2.FONT_HERSHEY_SIMPLEX, 0.55, (0, 255, 0), 2, cv2.LINE_AA)
    cv2.imwrite(str(OUT / "05_ort_result.jpg"), vis)
    print(f"[ort] 检出 {len(xyxy)} 个目标：",
          ", ".join(f"{names[int(c)]}:{s:.2f}" for c, s in zip(cls_ids, scores)))

    # ---------- 3) ultralytics 直读 onnx ----------
    # device="cpu" 避免 ultralytics 去装 onnxruntime-gpu（否则首次会联网自动安装，很慢）
    m2 = YOLO(str(onnx_path))
    r = m2(img_path, verbose=False, device="cpu")[0]
    r.save(str(OUT / "05_ultra_result.jpg"))
    print(f"[ultralytics] 检出 {len(r.boxes)} 个目标，已存 out/05_ultra_result.jpg")

    if len(xyxy) == 0:
        raise AssertionError("ORT 后处理没检测到任何目标，检查 letterbox/解码")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
