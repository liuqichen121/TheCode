#!/usr/bin/env python3
"""Post-process the rendered PDF: Chinese bookmarks, metadata, and a QA report."""
import json, sys, re, collections
import pymupdf


def finalize(pdf, out):
    doc = pymupdf.open(pdf)
    en = json.load(open('bookmarks_en.json'))
    zh = json.load(open('bookmarks_zh.json'))
    toc = []
    for k, v in en.items():
        t = zh.get(k, v['title'])
        toc.append([v['level'], t, v['page']])
    try:
        doc.subset_fonts()
        print('fonts subset OK')
    except Exception as e:
        print('subset failed', e)
    doc.set_toc(toc)
    doc.set_metadata({
        'title': '卡尔曼滤波器：从基础到进阶（中文译版）',
        'author': 'Alex Becker',
        'subject': 'Kalman Filter / 卡尔曼滤波器',
        'keywords': '卡尔曼滤波器, 扩展卡尔曼滤波器, 无迹卡尔曼滤波器, EKF, UKF, 状态估计',
        'creator': 'LaTeX (original) / PyMuPDF (typesetting)',
        'producer': 'PyMuPDF',
    })
    doc.save(out, garbage=4, deflate=True, clean=True)
    print('saved', out, len(doc), 'pages')


def qa(pdf):
    doc = pymupdf.open(pdf)
    issues = collections.defaultdict(list)
    for i, page in enumerate(doc, start=1):
        W, H = page.rect.width, page.rect.height
        spans = []
        for b in page.get_text('dict')['blocks']:
            if b['type'] != 0:
                continue
            for l in b['lines']:
                for s in l['spans']:
                    if s['text'].strip():
                        spans.append(s)
        for s in spans:
            x0, y0, x1, y1 = s['bbox']
            if x1 > W - 20 or x0 < 20:
                issues['margin'].append((i, round(x0), round(x1), s['text'][:30]))
            if y1 > H - 18:
                issues['bottom'].append((i, round(y1), s['text'][:30]))
        # overlapping text lines (different blocks drawing over each other)
        boxes = [(s['bbox'], s['text']) for s in spans if re.search(r'[\u4e00-\u9fff]', s['text'])]
        for a in range(len(boxes)):
            for b2 in range(a + 1, len(boxes)):
                r1, t1 = boxes[a]; r2, t2 = boxes[b2]
                ox = min(r1[2], r2[2]) - max(r1[0], r2[0])
                oy = min(r1[3], r2[3]) - max(r1[1], r2[1])
                if ox > 6 and oy > 6:
                    issues['overlap'].append((i, t1[:20], t2[:20]))
    for k, v in issues.items():
        print(k, len(v), v[:6])
    return issues


if __name__ == '__main__':
    if sys.argv[1] == 'qa':
        qa(sys.argv[2])
    else:
        finalize(sys.argv[1], sys.argv[2])
