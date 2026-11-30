"""03 数据集体检：训练前把"结构性错误"全部查出来。

用法：
    python 03_dataset_check.py                       # 默认检查 DSH/datasets/coco8
    python 03_dataset_check.py --data /path/data.yaml
    python 03_dataset_check.py --data /path/data.yaml --fix-hint

检查项：
  1. data.yaml 必需字段 / names 是否从 0 连续
  2. train/val 目录是否存在
  3. 图片 ↔ 标签 是否一一对应（缺标签、孤立标签）
  4. 标签行格式（5 列 / 数值 / 归一化范围 / 宽高 > 0）
  5. class_id 是否越界
  6. 图片能否解码、尺寸是否记录
  7. 类别分布（长尾提示）
"""

from __future__ import annotations

import argparse
import sys
from collections import Counter
from pathlib import Path

import cv2


DEFAULT_CANDIDATES = [
    Path("/home/liuqichen121/TheCode/DSH/datasets/coco8/data.yaml"),
    Path("/home/liuqichen121/TheCode/DSH/datasets/coco8.yaml"),
]


def default_data() -> str:
    for p in DEFAULT_CANDIDATES:
        if p.exists():
            return str(p)
    # 回退到 ultralytics 内置的 coco8.yaml（path 会按 datasets_dir 解析）
    try:
        import ultralytics

        return str(Path(ultralytics.__file__).parent / "cfg" / "datasets" / "coco8.yaml")
    except Exception:
        return str(DEFAULT_CANDIDATES[0])


def load_yaml(path: Path) -> dict:
    """优先 PyYAML；8.4 起 ultralytics 自带极简 YAML（不再依赖 PyYAML）。"""
    try:
        import yaml

        with path.open(encoding="utf-8") as f:
            return yaml.safe_load(f)
    except ModuleNotFoundError:
        from ultralytics.utils import YAML

        return YAML.load(str(path))


def resolve_root(cfg: dict, yaml_path: Path) -> Path:
    """`path` 的相对路径按 yaml 所在目录解析；找不到就回退到 datasets_dir。"""
    p = cfg.get("path")
    if not p:
        return yaml_path.parent
    p = Path(p)
    if p.is_absolute():
        return p
    for base in (yaml_path.parent, Path.cwd() / "datasets", datasets_dir()):
        cand = (base / p).resolve()
        if cand.exists():
            return cand
    return (yaml_path.parent / p).resolve()


def datasets_dir() -> Path:
    try:
        from ultralytics import settings

        return Path(settings["datasets_dir"])
    except Exception:
        return Path.cwd() / "datasets"


def list_images(split_value) -> list[Path]:
    """支持 目录 / 图片 / 列表 / *.txt 清单 四种写法。"""
    if split_value is None:
        return []
    items = split_value if isinstance(split_value, list) else [split_value]
    out: list[Path] = []
    for item in items:
        p = Path(item)
        if p.is_dir():
            for ext in ("*.jpg", "*.jpeg", "*.png", "*.bmp", "*.webp"):
                out.extend(sorted(p.glob(ext)))
        elif p.suffix == ".txt" and p.exists():
            base = p.parent
            for line in p.read_text(encoding="utf-8").splitlines():
                line = line.strip()
                if not line:
                    continue
                q = Path(line)
                out.append((base / q).resolve() if not q.is_absolute() else q)
        elif p.exists():
            out.append(p)
    return out


def label_path_for(img: Path) -> Path:
    parts = list(img.parts)
    for i in range(len(parts) - 1, -1, -1):
        if parts[i] == "images":
            parts[i] = "labels"
            break
    return Path(*parts).with_suffix(".txt")


def check_split(name: str, root: Path, value, names: dict, report: dict) -> None:
    imgs = list_images((root / value) if not isinstance(value, list) else [root / v for v in value])
    # 相对路径要拼到 root 上
    if not imgs:
        cand = root / str(value)
        if cand.is_dir():
            imgs = list_images(str(cand))
    if not imgs:
        report["errors"].append(f"[{name}] 找不到图片目录：{root / str(value)}")
        return

    print(f"\n[{name}] {len(imgs)} 张图片")
    cls_counter: Counter = Counter()
    n_boxes = 0

    for img in imgs:
        if cv2.imread(str(img)) is None:
            report["errors"].append(f"[{name}] 无法解码：{img}")
            continue

        lbl = label_path_for(img)
        if not lbl.exists():
            report["warnings"].append(f"[{name}] 缺标签：{img.name}（无目标的图可忽略）")
            continue

        for ln, line in enumerate(lbl.read_text(encoding="utf-8").splitlines(), 1):
            if not line.strip():
                continue
            parts = line.split()
            if len(parts) < 5:
                report["errors"].append(f"[{name}] {lbl.name}:{ln} 列数 {len(parts)} < 5")
                continue
            try:
                cid = int(float(parts[0]))
                vals = [float(v) for v in parts[1:5]]
            except ValueError:
                report["errors"].append(f"[{name}] {lbl.name}:{ln} 无法解析：{line[:40]}")
                continue

            if cid not in names:
                report["errors"].append(f"[{name}] {lbl.name}:{ln} class_id={cid} 越界（names 只有 {len(names)} 类）")
            cls_counter[cid] += 1
            n_boxes += 1

            cx, cy, w, h = vals
            if not all(-1e-6 <= v <= 1 + 1e-6 for v in (cx, cy, w, h)):
                report["errors"].append(f"[{name}] {lbl.name}:{ln} 坐标未归一化：{vals}")
            if w <= 0 or h <= 0:
                report["errors"].append(f"[{name}] {lbl.name}:{ln} 宽或高 <= 0：{vals}")

    # 孤立标签（有 txt 没图）
    lbl_root = root / ("labels/" + name) if (root / "labels" / name).exists() else None
    if lbl_root:
        img_stems = {p.stem for p in imgs}
        for t in lbl_root.glob("*.txt"):
            if t.stem not in img_stems:
                report["warnings"].append(f"[{name}] 孤立标签：{t.name}")

    print(f"  框数 {n_boxes}，类别分布：",
          {names.get(k, k): v for k, v in sorted(cls_counter.items())})
    report["stats"][name] = {"images": len(imgs), "boxes": n_boxes,
                             "per_class": {names.get(k, k): v for k, v in cls_counter.items()}}


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--data", default=default_data())
    args = ap.parse_args()

    yaml_path = Path(args.data).expanduser().resolve()
    if not yaml_path.exists():
        print(f"找不到 {yaml_path}\n提示：先按 04 章准备数据集，或手动下载 coco8.zip")
        return 2

    cfg = load_yaml(yaml_path)
    root = resolve_root(cfg, yaml_path)
    names = cfg.get("names") or {}
    if isinstance(names, list):                       # 兼容 list 写法
        names = dict(enumerate(names))

    report = {"errors": [], "warnings": [], "stats": {}}

    print(f"data.yaml : {yaml_path}")
    print(f"根目录    : {root}  (存在: {root.exists()})")
    print(f"类别数    : {len(names)}   样例: {list(names.items())[:3]}")

    if not names:
        report["errors"].append("data.yaml 缺少 names")
    else:
        if sorted(names) != list(range(len(names))):
            report["errors"].append(f"names 的键不是 0..{len(names)-1} 连续整数：{sorted(names)[:10]}")
    for key in ("train", "val"):
        if key not in cfg:
            report["errors"].append(f"data.yaml 缺少 {key}")

    for split in ("train", "val", "test"):
        if split in cfg and cfg[split]:
            val = cfg[split]
            if isinstance(val, str) and (root / val).is_dir():
                check_split(split, root, val, names, report)
            elif isinstance(val, list):
                check_split(split, root, val, names, report)
            else:
                check_split(split, root, val, names, report)

    # 长尾提示
    for split, st in report["stats"].items():
        pc = st["per_class"]
        if pc:
            lo = min(pc.items(), key=lambda kv: kv[1])
            hi = max(pc.items(), key=lambda kv: kv[1])
            if hi[1] >= 10 * max(lo[1], 1):
                report["warnings"].append(
                    f"[{split}] 类别不均衡：{hi[0]}={hi[1]} vs {lo[0]}={lo[1]}（比例 >10:1）"
                )

    print("\n" + "=" * 60)
    print(f"错误 {len(report['errors'])} 条，警告 {len(report['warnings'])} 条")
    for e in report["errors"][:20]:
        print("  ✗", e)
    for w in report["warnings"][:20]:
        print("  !", w)

    if report["errors"]:
        print("\n结论：数据集有阻塞性错误，训练大概率失败。")
        return 1
    print("\n结论：结构 OK，可以训练。")
    return 0


if __name__ == "__main__":
    sys.exit(main())
