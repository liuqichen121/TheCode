"""05 视频流水线：合成视频 -> 背景减除找运动 -> 光流跟踪 -> 写出结果。

不依赖摄像头与显示器，结果写入 examples/out/。
运行：python3 05_video_pipeline.py
"""

from __future__ import annotations

from pathlib import Path

import cv2 as cv
import numpy as np

OUT = Path(__file__).resolve().parent / "out"
W, H, FPS, N_FRAMES = 640, 400, 30, 90


def make_frame(i: int) -> np.ndarray:
    """固定背景 + 一个沿椭圆轨迹运动的球 + 轻微噪声。"""
    rng = np.random.default_rng(i)

    frame = np.zeros((H, W, 3), np.uint8)
    frame[:, :, 0] = np.linspace(20, 90, W, dtype=np.uint8)[None, :]
    frame[:, :, 1] = 60
    frame[:, :, 2] = np.linspace(90, 20, W, dtype=np.uint8)[None, :]

    # 静态参照物，方便观察
    cv.rectangle(frame, (40, 40), (140, 120), (70, 70, 70), -1)
    cv.putText(frame, "static", (48, 90), cv.FONT_HERSHEY_SIMPLEX,
               0.6, (200, 200, 200), 1, cv.LINE_AA)

    t = 2 * np.pi * i / N_FRAMES
    cx = int(W / 2 + 190 * np.cos(t))
    cy = int(H / 2 + 90 * np.sin(2 * t))
    cv.circle(frame, (cx, cy), 26, (0, 220, 255), -1, cv.LINE_AA)
    cv.circle(frame, (cx, cy), 26, (255, 255, 255), 2, cv.LINE_AA)

    noise = rng.normal(0, 3, frame.shape)
    return np.clip(frame.astype(np.float32) + noise, 0, 255).astype(np.uint8)


def write_source_video(path: Path) -> int:
    fourcc = cv.VideoWriter_fourcc(*"mp4v")
    writer = cv.VideoWriter(str(path), fourcc, FPS, (W, H))
    if not writer.isOpened():
        raise RuntimeError("VideoWriter 打开失败，检查 fourcc/后端")

    for i in range(N_FRAMES):
        writer.write(make_frame(i))
    writer.release()

    size = path.stat().st_size
    print(f"写入 {path.name}: {size} bytes, {N_FRAMES} 帧")
    if size == 0:
        raise AssertionError("视频文件为空")
    return size


def process_video(src: Path, dst: Path) -> dict:
    cap = cv.VideoCapture(str(src))
    if not cap.isOpened():
        raise RuntimeError("VideoCapture 打开失败")

    fps = cap.get(cv.CAP_PROP_FPS) or FPS
    w = int(cap.get(cv.CAP_PROP_FRAME_WIDTH))
    h = int(cap.get(cv.CAP_PROP_FRAME_HEIGHT))
    print(f"读回: {w}x{h} @ {fps:.1f} fps, 总帧数 {int(cap.get(cv.CAP_PROP_FRAME_COUNT))}")

    writer = cv.VideoWriter(str(dst), cv.VideoWriter_fourcc(*"mp4v"), fps, (w, h))
    if not writer.isOpened():
        raise RuntimeError("输出 VideoWriter 打开失败")

    fgbg = cv.createBackgroundSubtractorMOG2(history=300, varThreshold=16,
                                             detectShadows=True)
    kernel = cv.getStructuringElement(cv.MORPH_ELLIPSE, (5, 5))

    prev_gray = None
    p0 = None
    trail = np.zeros((h, w, 3), np.uint8)
    tracked = 0
    centers: list[tuple[int, int]] = []
    sample_frames: list[np.ndarray] = []

    idx = 0
    while True:
        ok, frame = cap.read()
        if not ok:
            break

        fg = fgbg.apply(frame, learningRate=-1)
        fg[fg == 127] = 0                     # 忽略阴影
        fg = cv.morphologyEx(fg, cv.MORPH_OPEN, kernel, iterations=1)
        fg = cv.morphologyEx(fg, cv.MORPH_CLOSE, kernel, iterations=2)

        contours, _ = cv.findContours(fg, cv.RETR_EXTERNAL, cv.CHAIN_APPROX_SIMPLE)
        vis = frame.copy()
        if contours:
            c = max(contours, key=cv.contourArea)
            if cv.contourArea(c) > 300:
                x, y, bw, bh = cv.boundingRect(c)
                M = cv.moments(c)
                cx = int(M["m10"] / M["m00"])
                cy = int(M["m01"] / M["m00"])
                centers.append((cx, cy))
                cv.rectangle(vis, (x, y), (x + bw, y + bh), (0, 255, 0), 2)
                cv.circle(vis, (cx, cy), 3, (0, 0, 255), -1)

        # 光流：首帧取角点，之后逐帧跟踪
        gray = cv.cvtColor(frame, cv.COLOR_BGR2GRAY)
        if prev_gray is None:
            p0 = cv.goodFeaturesToTrack(gray, maxCorners=40, qualityLevel=0.01,
                                        minDistance=8, blockSize=5)
        elif p0 is not None and len(p0) > 0:
            p1, st, _ = cv.calcOpticalFlowPyrLK(
                prev_gray, gray, p0, None,
                winSize=(21, 21), maxLevel=3,
                criteria=(cv.TERM_CRITERIA_EPS | cv.TERM_CRITERIA_COUNT, 30, 0.01),
            )
            if p1 is not None:
                good_new = p1[st.ravel() == 1]
                good_old = p0[st.ravel() == 1]
                for (new, old) in zip(good_new, good_old):
                    a, b = new.ravel()
                    c_, d = old.ravel()
                    trail = cv.line(trail, (int(a), int(b)), (int(c_), int(d)),
                                    (0, 255, 0), 1, cv.LINE_AA)
                p0 = good_new.reshape(-1, 1, 2)
                tracked = max(tracked, len(good_new))

        vis = cv.add(vis, trail)
        writer.write(vis)
        if idx in (0, 25, 55, 85):
            sample_frames.append(vis.copy())
        prev_gray = gray
        idx += 1

    cap.release()
    writer.release()

    steps = [float(np.hypot(b[0] - a[0], b[1] - a[1]))
             for a, b in zip(centers, centers[1:])]
    print(f"处理帧数: {idx}, 检出运动目标帧: {len(centers)}")
    print(f"轨迹点数: {len(centers)}, 光流最多跟踪点数: {tracked}")
    if steps:
        print(f"相邻帧位移: 均值 {np.mean(steps):.1f}px, 最大 {np.max(steps):.1f}px")

    # 拼一张 2x2 关键帧
    if len(sample_frames) == 4:
        top = np.hstack(sample_frames[:2])
        bottom = np.hstack(sample_frames[2:])
        cv.imwrite(str(OUT / "05_keyframes.png"), np.vstack([top, bottom]))

    # 轨迹图
    canvas = np.zeros((h, w, 3), np.uint8)
    for a, b in zip(centers, centers[1:]):
        cv.line(canvas, a, b, (0, 255, 255), 2, cv.LINE_AA)
    cv.imwrite(str(OUT / "05_trajectory.png"), canvas)

    return {"frames": idx, "detections": len(centers), "tracked": tracked}


def main() -> int:
    OUT.mkdir(parents=True, exist_ok=True)
    src = OUT / "05_source.mp4"
    dst = OUT / "05_result.mp4"

    write_source_video(src)
    stats = process_video(src, dst)

    if stats["frames"] != N_FRAMES:
        raise AssertionError(f"帧数不符: {stats['frames']} != {N_FRAMES}")
    if stats["detections"] < N_FRAMES * 0.8:
        raise AssertionError("大部分帧都没检出运动目标，检查背景减除参数")
    if stats["tracked"] < 5:
        raise AssertionError("光流跟踪点数过少")
    if dst.stat().st_size == 0:
        raise AssertionError("结果视频为空")

    print("输出:", OUT)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
