#!/usr/bin/env python3
"""Extract structured, translation-ready text units from the PDF, preserving layout info.

Output: pages.json  -> [{page, width, height, units:[{id, kind, bbox, size, bold, font, text}]}]
kind: 'para' | 'math'
Math units are NOT translated (kept as in the original PDF).
Table cells are emitted as individual 'para' units with kind 'cell'.
"""
import json, pymupdf, re, sys

doc = pymupdf.open('book.pdf')

MATH_FONTS = ('CMMI', 'CMSY', 'CMEX', 'CMR', 'CMBX', 'CMMIB', 'MSAM', 'MSBM', 'EUSM', 'EUFM')
MATH_CHARS = set('αβγδεζηθικλμνξπρστυφχψωΑΒΓΔΘΛΞΠΣΦΨΩ−±×÷≤≥≈≠∞∑∏∫√∂∆∇∈∉⊂⊃∩∪→←↔⇒⇔∥⊥⋯…′″ˆ˙˜¯')


def is_math_span(span):
    f = span['font']
    if any(f.startswith(m) for m in MATH_FONTS):
        return True
    t = span['text']
    if not t.strip():
        return False
    m = sum(1 for ch in t if ch in MATH_CHARS)
    return m / max(1, len(t)) > 0.25


def unit_from_lines(lines, kind='para'):
    """lines: list of span-lists (each line a list of spans)."""
    spans = [s for l in lines for s in l]
    text = ''
    for li, l in enumerate(lines):
        piece = ''.join(s['text'] for s in l)
        if li == 0:
            text = piece
        else:
            # join with space unless previous ended with hyphen or we're in CJK-ish math
            prev = text.rstrip()
            if prev.endswith('-') and not prev.endswith('--'):
                text = prev[:-1] + piece
            elif prev.endswith('−') or prev.endswith('/') or piece.startswith((')', ',', '.', ';', ':')):
                text = prev + piece
            else:
                text = prev + ' ' + piece
    text = re.sub(r'[ \t]+', ' ', text).strip()
    x0 = min(s['bbox'][0] for s in spans)
    y0 = min(s['bbox'][1] for s in spans)
    x1 = max(s['bbox'][2] for s in spans)
    y1 = max(s['bbox'][3] for s in spans)
    sizes = [s['size'] for s in spans if s['text'].strip()]
    size = max(set(sizes), key=sizes.count) if sizes else 12
    # bold: any bold-ish font, or demi
    bold = any(('Bold' in s['font'] or 'Demi' in s['font'] or 'BX' in s['font'] or 'bold' in s['font'].lower()) for s in spans)
    fam = next((s['font'] for s in spans if s['text'].strip()), '')
    mchars = sum(len(s['text']) for s in spans if is_math_span(s))
    total = sum(len(s['text']) for s in spans)
    math_frac = mchars / max(1, total)
    return dict(bbox=[round(x0, 2), round(y0, 2), round(x1, 2), round(y1, 2)],
                size=round(size, 2), bold=bold, font=fam, text=text,
                math_frac=round(math_frac, 2), kind=kind,
                lines=max(1, len(lines)))


def block_lines(b):
    return [l['spans'] for l in b['lines'] if any(s['text'].strip() for s in l['spans'])]


def grid_cells(page):
    """Detect a ruled table: vertical rules clustered over a y-range plus horizontal
    rules spanning that x-range. Returns (xs, ys) cell boundaries or None."""
    hs, vs = [], []
    for d in page.get_drawings():
        r = d['rect']
        if r.height < 2.0 and r.width > 30:
            hs.append((r.y0, r.x0, r.x1))
        elif r.width < 2.5 and r.height > 15:
            vs.append((r.x0, r.y0, r.y1))
    if len(vs) < 3 or len(hs) < 2:
        return None
    # cluster vertical rules by x (they tile the table body row by row)
    vs.sort()
    xclusters = []
    for x, y0, y1 in vs:
        if xclusters and abs(xclusters[-1]['x'] - x) < 3:
            xclusters[-1]['y0'] = min(xclusters[-1]['y0'], y0)
            xclusters[-1]['y1'] = max(xclusters[-1]['y1'], y1)
        else:
            xclusters.append(dict(x=x, y0=y0, y1=y1))
    if len(xclusters) < 3:
        return None
    y0 = min(c['y0'] for c in xclusters)
    y1 = max(c['y1'] for c in xclusters)
    xs = sorted(round(c['x'], 1) for c in xclusters)
    x0, xe = xs[0], xs[-1]
    if xe - x0 < 150 or y1 - y0 < 30:
        return None
    ys = sorted(set(round(y, 1) for (y, a, b) in hs
                    if y0 - 3 <= y <= y1 + 3 and a <= x0 + 6 and b >= xe - 6))
    if len(ys) < 2:
        return None
    return xs, ys


def main():
    pages = []
    for pno, page in enumerate(doc, start=1):
        units = []
        blocks = page.get_text('dict')['blocks']
        table_cells = []
        grid = grid_cells(page)
        if grid:
            xs, ys = grid
            x0g, x1g = min(xs), max(xs)
            y0g, y1g = min(ys), max(ys)
            if (x1g - x0g) > 200 and (y1g - y0g) > 40:
                table_cells = (xs, ys)
        for b in blocks:
            if b['type'] != 0:
                continue
            lines = block_lines(b)
            if not lines:
                continue
            u = unit_from_lines(lines)
            if not u['text']:
                continue
            # inside a detected table?
            cx = (u['bbox'][0] + u['bbox'][2]) / 2
            cy = (u['bbox'][1] + u['bbox'][3]) / 2
            if table_cells:
                xs, ys = table_cells
                if xs[0] - 2 <= cx <= xs[-1] + 2 and ys[0] - 2 <= cy <= ys[-1] + 2:
                    u['kind'] = 'cell'
                    # column/row index for reading order
                    col = max(i for i, x in enumerate(xs) if x <= cx) if any(x <= cx for x in xs) else 0
                    row = max(i for i, y in enumerate(ys) if y <= cy) if any(y <= cy for y in ys) else 0
                    u['_row'] = row
                    u['_col'] = col
            u['id'] = f'p{pno}u{len(units)}'
            units.append(u)
        if table_cells:
            # sort cells by row then column so the translator reads them naturally
            cells = [u for u in units if u.get('kind') == 'cell']
            others = [u for u in units if u.get('kind') != 'cell']
            cells.sort(key=lambda u: (u.get('_row', 0), u.get('_col', 0), u['bbox'][1], u['bbox'][0]))
            ax0 = min(xs); ym = ys[0]
            before = [u for u in others if u['bbox'][3] < ym - 1]
            after = [u for u in others if u['bbox'][1] > ys[-1] + 1]
            mid = [u for u in others if not (u['bbox'][3] < ym - 1 or u['bbox'][1] > ys[-1] + 1)]
            units = sorted(before, key=lambda u: (u['bbox'][1], u['bbox'][0])) + cells + \
                    sorted(mid, key=lambda u: (u['bbox'][1], u['bbox'][0])) + \
                    sorted(after, key=lambda u: (u['bbox'][1], u['bbox'][0]))
        for i, u in enumerate(units):
            u['id'] = f'p{pno}u{i}'
            u.pop('_row', None); u.pop('_col', None)
        pages.append(dict(page=pno, width=round(page.rect.width, 1), height=round(page.rect.height, 1), units=units))

    with open('pages.json', 'w') as f:
        json.dump(pages, f, ensure_ascii=False, indent=0)
    n = sum(len(p['units']) for p in pages)
    print('pages', len(pages), 'units', n)


if __name__ == '__main__':
    main()
