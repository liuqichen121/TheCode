"""04 从零造一个 YOLO 数据集：合成图片 → VOC XML → YOLO txt → data.yaml → 检查。

目的：**不依赖任何下载**，把"私有数据集制作"整条链路走通。
用法：
    python 04_make_yolo_dataset.py                 # 生成 out/shapes_ds
    python 04_make_yolo_dataset.py --train          # 再顺手训 5 epoch

产物：
    out/shapes_ds/
    ├── data.yaml
    ├── voc/Annotations/*.xml  voc/JPEGImages/*.jpg     （模拟已有标注）
    ├── images/{train,val}/*.jpg
    └── labels/{train,val}/*.txt
"""

from __future__ import annotations

import argparse
import random
import xml.etree.ElementTree as ET
from pathlib import Path

import cv2
import numpy as np

HERE = Path(__file__).resolve().parent
OUT = HERE / "out"

CLASSES = ["circle", "rect", "triangle"]          # id: 0,1,2
COLORS = [(0, 200, 255), (60, 200, 60), (255, 120, 60)]   # BGR


def synth_image(rng: random.Random, w: int = 416, h: int = 416):
    """随机画 1–3 个形状，返回 (图, [(cls, x1, y1, x2, y2), ...])。"""
    img = np.full((h, w, 3), rng.randint(20, 60), np.uint8)
    img[:] = (rng.randint(20, 60),) * 3
    objs = []
    for _ in range(rng.randint(1, 3)):
        cid = rng.randrange(len(CLASSES))
        size = rng.randint(40, 110)
        x1 = rng.randint(5, w - size - 5)
        y1 = rng.randint(5, h - size - 5)
        x2, y2 = x1 + size, y1 + size
        cx, cy = (x1 + x2) // 2, (y1 + y2) // 2
        color = COLORS[cid]
        if cid == 0:
            cv2.circle(img, (cx, cy), size // 2, color, -1)
        elif cid == 1:
            cv2.rectangle(img, (x1, y1), (x2, y2), color, -1)
        else:
            pts = np.array([[cx, y1], [x2, y2], [x1, y2]], np.int32).reshape(-1, 1, 2)
            cv2.fillPoly(img, [pts], color)
        objs.append((cid, x1, y1, x2, y2))
        cv2.putText(img, CLASSES[cid], (x1, max(y1 - 4, 12)),
                    cv2.FONT_HERSHEY_SIMPLEX, 0.4, (255, 255, 255), 1)
    img = cv2.GaussianBlur(img, (3, 3), 0)
    return img, objs


def write_voc(xml_path: Path, img_name: str, w: int, h: int, objs) -> None:
    root = ET.Element("annotation")
    ET.SubElement(root, "filename").text = img_name
    size = ET.SubElement(root, "size")
    ET.SubElement(size, "width").text = str(w)
    ET.SubElement(size, "height").text = str(h)
    for cid, x1, y1, x2, y2 in objs:
        obj = ET.SubElement(root, "object")
        ET.SubElement(obj, "name").text = CLASSES[cid]
        bb = ET.SubElement(obj, "bndbox")
        for k, v in (("xmin", x1), ("ymin", y1), ("xmax", x2), ("ymax", y2)):
            ET.SubElement(bb, k).text = str(v)
    ET.ElementTree(root).write(xml_path, encoding="utf-8")


def voc_to_yolo(xml_path: Path, img_w: int, img_h: int) -> list[str]:
    """VOC(像素、左上右下) -> YOLO(归一化、中心宽高)。"""
    root = ET.parse(xml_path).getroot()
    lines = []
    for obj in root.iter("object"):
        name = obj.findtext("name")
        if name not in CLASSES:
            continue
        bb = obj.find("bndbox")
        x1, y1 = float(bb.findtext("xmin")), float(bb.findtext("ymin"))
        x2, y2 = float(bb.findtext("xmax")), float(bb.findtext("ymax"))
        cx, cy = (x1 + x2) / 2 / img_w, (y1 + y2) / 2 / img_h
        bw, bh = (x2 - x1) / img_w, (y2 - y1) / img_h
        lines.append(f"{CLASSES.index(name)} {cx:.6f} {cy:.6f} {bw:.6f} {bh:.6f}")
    return lines


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--n", type=int, default=60, help="生成的图片总数")
    ap.add_argument("--val-ratio", type=float, default=0.25)
    ap.add_argument("--train", action="store_true", help="转换完顺便训练 5 epoch")
    args = ap.parse_args()

    root = OUT / "shapes_ds"
    for sub in ("voc/Annotations", "voc/JPEGImages", "images/train", "images/val",
                "labels/train", "labels/val"):
        (root / sub).mkdir(parents=True, exist_ok=True)

    rng = random.Random(0)
    np_rng = np.random.default_rng(0)
    random.seed(0)
    # 用 random 保证可复现（cv2 的随机不影响）
    for i in range(args.n):
        img, objs = synth_image(random)
        name = f"img_{i:04d}.jpg"
        cv2.imwrite(str(root / "voc/JPEGImages" / name), img)
        write_voc(root / "voc/Annotations" / f"img_{i:04d}.xml", name,
                  img.shape[1], img.shape[0], objs)

    # ---- 转换 + 划分 ----
    xmls = sorted((root / "voc/Annotations").glob("*.xml"))
    random.Random(42).shuffle(xmls)
    n_val = max(1, int(len(xmls) * args.val_ratio))
    split_map = {p.stem: ("val" if i < n_val else "train") for i, p in enumerate(xmls)}

    for xml in xmls:
        stem = xml.stem
        split = split_map[stem]
        img_src = root / "voc/JPEGImages" / f"{stem}.jpg"
        img = cv2.imread(str(img_src))
        h, w = img.shape[:2]
        lines = voc_to_yolo(xml, w, h)

        cv2.imwrite(str(root / "images" / split / f"{stem}.jpg"), img)
        (root / "labels" / split / f"{stem}.txt").write_text("\n".join(lines) + "\n",
                                                             encoding="utf-8")

    (root / "data.yaml").write_text(
        f"""# 自动生成：合成形状数据集
path: {root}
train: images/train
val: images/val

names:
  0: circle
  1: rect
  2: triangle
""",
        encoding="utf-8",
    )

    n_train = sum(1 for v in split_map.values() if v == "train")
    n_val_ = len(split_map) - n_train
    print(f"生成 {len(xmls)} 张 → train {n_train} / val {n_val_}")
    print("data.yaml:", root / "data.yaml")
    sample = next((root / "labels/train").glob("*.txt"))
    print(f"样例标签 {sample.name}:\n{sample.read_text(encoding='utf-8')}")

    # ---- 自查 ----
    bad = 0
    for txt in (root / "labels").rglob("*.txt"):
        for ln, line in enumerate(txt.read_text(encoding="utf-8").splitlines(), 1):
            if not line.strip():
                continue
            parts = line.split()
            if len(parts) != 5:
                bad += 1
                print("列数错:", txt.name, ln)
                continue
            cid = int(parts[0])
            vals = [float(v) for v in parts[1:]]
            if cid not in range(len(CLASSES)) or not all(0 <= v <= 1 for v in vals):
                bad += 1
                print("越界:", txt.name, ln, line)
    print("自检:", "OK" if bad == 0 else f"{bad} 处问题")
    if bad:
        raise AssertionError("生成的标签不合法")

    # ---- 可选：训练 ----
    if args.train:
        from ultralytics import YOLO

        w = HERE.parent / "weights" / "yolo26n.pt"
        model = YOLO(str(w) if w.exists() else "yolo26n.pt")
        model.train(data=str(root / "data.yaml"), epochs=5, imgsz=320, batch=8,
                    device="0", project=str(OUT / "runs"), name="shapes", exist_ok=True)
        print("训练完成 →", OUT / "runs" / "shapes")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
