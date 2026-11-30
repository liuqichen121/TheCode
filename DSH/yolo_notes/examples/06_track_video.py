"""06 多目标跟踪：合成一段平移视频 → ByteTrack → 统计 ID 与轨迹。

用法：
    python 06_track_video.py                        # 用 assets/bus.jpg 合成 60 帧
    python 06_track_video.py --source video.mp4     # 跟踪自己的视频

产物：
    out/06_pan.mp4        合成的测试视频
    out/06_tracked.mp4    带 ID 的跟踪结果
    out/06_tracks.json    {track_id: [[cx,cy], ...]}
"""

from __future__ import annotations

import argparse
import json
from collections import defaultdict
from pathlib import Path

import cv2
import numpy as np

HERE = Path(__file__).resolve().parent
OUT = HERE / "out"


def default_weights() -> str:
    for p in (HERE.parent / "weights" / "yolo26n.pt", HERE / "yolo26n.pt"):
        if p.exists():
            return str(p)
    return "yolo26n.pt"


def make_pan_video(src_img: Path, dst: Path, n_frames: int = 60, fps: int = 25) -> None:
    img = cv2.imread(str(src_img))
    if img is None:
        raise FileNotFoundError(src_img)
    h, w = img.shape[:2]
    writer = cv2.VideoWriter(str(dst), cv2.VideoWriter_fourcc(*"mp4v"), fps, (w, h))
    if not writer.isOpened():
        raise RuntimeError("VideoWriter 打开失败")
    for i in range(n_frames):
        t = 2 * np.pi * i / n_frames
        M = np.float32([[1, 0, 40 * np.sin(t)], [0, 1, 10 * np.cos(t)]])
        writer.write(cv2.warpAffine(img, M, (w, h), borderMode=cv2.BORDER_REPLICATE))
    writer.release()
    print(f"合成视频: {dst.name}  {w}x{h}  {n_frames} 帧")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--source", default=None, help="视频路径；不给就合成")
    ap.add_argument("--weights", default=default_weights())
    ap.add_argument("--tracker", default="bytetrack.yaml", help="bytetrack / botsort / tracktrack")
    ap.add_argument("--conf", type=float, default=0.25)
    args = ap.parse_args()

    OUT.mkdir(parents=True, exist_ok=True)
    if args.source is None:
        src = OUT / "06_pan.mp4"
        if not src.exists():
            make_pan_video(HERE / "assets" / "bus.jpg", src)
    else:
        src = Path(args.source)

    from ultralytics import YOLO

    model = YOLO(args.weights)
    tracks: dict[int, list] = defaultdict(list)
    n_frames = 0
    per_frame = []

    writer = None
    for r in model.track(source=str(src), tracker=args.tracker, conf=args.conf,
                         stream=True, persist=True, verbose=False):
        n_frames += 1
        if r.boxes.id is not None:
            ids = r.boxes.id.int().tolist()
            centers = r.boxes.xywh[:, :2].int().tolist()
            per_frame.append(len(ids))
            for tid, (cx, cy) in zip(ids, centers):
                tracks[tid].append([cx, cy])
        else:
            per_frame.append(0)

        vis = r.plot()
        if writer is None:
            h, w = vis.shape[:2]
            writer = cv2.VideoWriter(str(OUT / "06_tracked.mp4"),
                                     cv2.VideoWriter_fourcc(*"mp4v"), 25, (w, h))
        writer.write(vis)

    if writer is not None:
        writer.release()

    print(f"跟踪器: {args.tracker}  帧数: {n_frames}")
    print(f"唯一 ID 数: {len(tracks)}  每帧平均目标: {np.mean(per_frame):.1f}")
    for tid, pts in sorted(tracks.items()):
        xs = [p[0] for p in pts]
        print(f"  ID {tid:>2}: {len(pts):>3} 帧  x 范围 [{min(xs)}, {max(xs)}]")

    (OUT / "06_tracks.json").write_text(json.dumps(tracks, ensure_ascii=False), encoding="utf-8")
    print("输出: out/06_tracked.mp4, out/06_tracks.json")

    if not tracks:
        raise AssertionError("没有跟踪到任何 ID，检查模型/视频")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
