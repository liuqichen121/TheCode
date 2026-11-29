#!/usr/bin/env python3
"""Render the translated PDF.

For every page: snapshot regions that must be kept visually (display-math blocks and
ruled equation tables), redact all original text, then draw the Chinese translation
(or paste the snapshots) back at the original coordinates.

usage: render.py pages.json translations.json out.pdf [scale] [--only=1,2,3]
"""
import json, os, re, sys
import pymupdf

SRC = 'book.pdf'
TOKEN_RE = re.compile(r'⟦(p\d+u\d+m\d+)⟧')
F_BODY = 'fonts/SerifR.otf'
F_BODY_B = 'fonts/SerifB.otf'
F_SANS = 'fonts/SansR.otf'
F_SANS_B = 'fonts/SansB.otf'
FNAME = {F_BODY: 'cjkR', F_BODY_B: 'cjkB', F_SANS: 'cjkSR', F_SANS_B: 'cjkSB'}
SANS_PREFIX = ('URWGothic', 'SFBX', 'SFTT', 'SFRM0600', 'SFCC', 'Aharoni')


class F:
    cache = {}

    @classmethod
    def get(cls, path):
        if path not in cls.cache:
            cls.cache[path] = pymupdf.Font(fontfile=path)
        return cls.cache[path]


def font_for(unit):
    sans = any(unit.get('font', '').startswith(p) for p in SANS_PREFIX)
    if unit.get('bold'):
        return F_SANS_B if sans else F_BODY_B
    return F_SANS if sans else F_BODY


def clean(t):
    for a, b in (('\uf8fa', '('), ('\uf8fb', ')'), ('\uf8f9', '['), ('\uf8fc', ']'),
                 ('\uf8e5', '('), ('\uf8e6', ')'), ('\u2329', '⟨'), ('\u232a', '⟩')):
        t = t.replace(a, b)
    return (t.replace('ˆ', '^').replace('\x00', '(').replace('\x01', ')')
             .replace('\u00a0', ' ').replace('\t', ' ').replace('\u3000', ' '))


def tokenize(txt):
    """Split into atomic tokens: ASCII/math runs stay together, CJK chars separate."""
    out = []
    buf = ''
    for ch in txt:
        if ord(ch) < 128 or ch in 'αβγδεζηθικλμνξπρστυφχψωΑΒΓΔΘΛΞΠΣΦΨΩ−±×÷≤≥≈≠∞∑∏∫√∂∆∇∈∉⊂⊃∩∪→←↔⇒⇔∥⊥⋯…′″ˆ˙˜¯°':
            buf += ch
        else:
            if buf:
                out.append(buf); buf = ''
            out.append(ch)
    if buf:
        out.append(buf)
    return out


CLOSE = '。，、；：）」』】！？%”’'


def wrap_items(items, width, font, size, base=None):
    """items: ('t', text) or ('img', seg, w0, h0, png); returns lines of ('t'|'img')."""
    if base is None:
        base = size
    sc = size / base
    lines = [[]]
    x = 0.0
    for it in items:
        if it[0] == 't':
            payload = it[1].replace('\r', '')
            for pi, part in enumerate(payload.split('\n')):
                if pi > 0:
                    lines.append([]); x = 0.0
                if not part:
                    continue
                for tok in tokenize(part):
                    w1 = font.text_length(tok, size)
                    if x + w1 > width + 0.6 and (lines[-1] or x > 0):
                        lines.append([]); x = 0.0
                        if tok == ' ':
                            continue
                        if tok in CLOSE and len(lines) > 1:
                            lines.pop()
                            x = sum(t[2] for t in lines[-1])
                            lines[-1].append(('t2', tok, w1))
                            continue
                    lines[-1].append(('t2', tok, w1)); x += w1
        else:
            _, seg, w0, h0, png = it
            w, h = w0 * sc, h0 * sc
            if x + w > width + 0.6 and lines[-1]:
                lines.append([]); x = 0.0
            lines[-1].append(('img', seg, w, h, png)); x += w
    out = []
    for ln in lines:
        merged = []
        buf = ''; bw = 0.0
        for t in ln:
            if t[0] == 't2':
                buf += t[1]; bw += t[2]
            else:
                if buf:
                    merged.append(('t', buf, bw)); buf = ''; bw = 0.0
                merged.append(t)
        if buf:
            merged.append(('t', buf, bw))
        out.append(merged)
    return out


def snap_name(kind, pno, bbox):
    return f'snips/{kind}_{int(bbox[0])}_{int(bbox[1])}_{int(bbox[2])}_{int(bbox[3])}.png'


MATHISH = 'ˆ˙√∑∏∫±×÷≈≤≥−'


def worth_image(t):
    return len(t) >= 3 or any(ch in t for ch in MATHISH)


def build_items(unit, text, inl):
    subs = []
    for sg in unit['segs']:
        if sg['t'] != 'math' or sg.get('img'):
            continue
        if sg['id'] not in inl:
            continue
        t = clean(sg["s"]).strip()
        if len(t) < 2 or not worth_image(t):
            continue
        subs.append((t, sg))
    if not subs:
        return [('t', text)]
    subs.sort(key=lambda z: -len(z[0]))
    by_text = {}
    for t, sg in subs:
        by_text.setdefault(t, sg)
    rx = re.compile('|'.join(re.escape(t) for t, _ in subs))
    items = []
    last = 0
    for m in rx.finditer(text):
        if m.start() > last:
            items.append(('t', text[last:m.start()]))
        sg = by_text[m.group(0)]
        png, w0, h0 = inl[sg['id']]
        items.append(('img', sg, w0, h0, png))
        last = m.end()
    if last < len(text):
        items.append(('t', text[last:]))
    return items


def draw_unit(page, unit, text, avail_h, inl=None):
    x0, y0, x1, y1 = unit['bbox']
    w = max(16.0, x1 - x0)
    base = unit['size']
    fpath = font_for(unit)
    font = F.get(fpath)
    text = clean(text)
    items = build_items(unit, text, inl or {})
    has_img = any(it[0] == 'img' for it in items)
    if unit.get('toc_no'):
        txt = ''.join(it[1] for it in items if it[0] == 't')
        size = base
        while size > base * 0.55 and font.text_length(txt, size) > w:
            size -= 0.1
        top = y0 + (y1 - y0 - size) / 2 - size * 0.05
        by = top + font.ascender * size * 0.92
        page.insert_text((x0, by), txt, fontname=FNAME.get(fpath, 'cjkR'), fontfile=fpath,
                         fontsize=size, color=(0.05, 0.05, 0.05))
        return x0 + font.text_length(txt, size), by
    n_orig = max(1, unit.get('lines', 1))
    pitch = (y1 - y0) / n_orig
    oneline = (n_orig == 1 and (y1 - y0) < base * 1.9 and w < 260 and not has_img)
    if oneline:
        txt = ''.join(it[1] for it in items)
        size = base
        while size > base * 0.8 and font.text_length(txt, size) > w * 1.45:
            size -= 0.1
        top = y0 + (y1 - y0 - size) / 2 - size * 0.05
        by = top + font.ascender * size * 0.92
        page.insert_text((x0, by), txt, fontname=FNAME.get(fpath, 'cjkR'), fontfile=fpath,
                         fontsize=size, color=(0.05, 0.05, 0.05))
        return x0 + font.text_length(txt, size), by
    avail = max(pitch * n_orig, avail_h)
    size = base
    lines = None
    lh = pitch
    for k in (1.0, 0.97, 0.94, 0.91, 0.88, 0.85, 0.80, 0.75, 0.70, 0.65, 0.62):
        size = base * k
        lines = wrap_items(items, w, font, size, base)
        lh = max(pitch * k, size * 1.32)
        if len(lines) * lh <= avail + 4.0 or k <= 0.62:
            break
    n = len(lines)
    top = y0
    if n == 1:
        top = y0 + (y1 - y0 - size) / 2 - size * 0.05
    asc = font.ascender * size
    baseline0 = top + asc * 0.92
    last_x, last_by = x0, y0
    for i, line in enumerate(lines):
        if not line:
            continue
        lw = sum(it[2] for it in line)
        xx = x0
        if n == 1 and lw < w * 0.96 and unit.get('align') == 'center':
            xx = x0 + (w - lw) / 2
        if n == 1 and unit.get('align') == 'right':
            xx = x0 + (w - lw)
        by = baseline0 + i * lh
        for it in line:
            if it[0] == 'img':
                _, seg, iw, ih, png = it
                page.insert_image(pymupdf.Rect(xx, by - ih * 0.92, xx + iw, by - ih * 0.92 + ih), filename=png)
                xx += iw
            else:
                st = it[1]
                if st.strip():
                    page.insert_text((xx, by), st, fontname=FNAME.get(fpath, 'cjkR'), fontfile=fpath,
                                     fontsize=size, color=(0.05, 0.05, 0.05))
                xx += it[2]
        last_x, last_by = xx, by
    return last_x, last_by


def bg_color(pix, rect, scale):
    """Median background colour sampled just outside a text rect."""
    pts = [(rect.x0 - 2, (rect.y0 + rect.y1) / 2), (rect.x1 + 2, (rect.y0 + rect.y1) / 2),
           ((rect.x0 + rect.x1) / 2, rect.y0 - 2.5), ((rect.x0 + rect.x1) / 2, rect.y1 + 2.5)]
    cols = []
    for x, y in pts:
        xi = int(x * scale); yi = int(y * scale)
        if 0 <= xi < pix.width and 0 <= yi < pix.height:
            cols.append(pix.pixel(xi, yi))
    if not cols:
        return (1, 1, 1)
    cols.sort(key=lambda c: c[0] + c[1] + c[2])
    c = cols[len(cols) // 2]
    n = 3 if isinstance(c, (list, tuple)) else 1
    vals = c if n == 3 else [c] * 3
    return tuple(v / 255.0 for v in vals)


def snapshot(page, bbox, scale, png):
    r = pymupdf.Rect(*bbox)
    r.x0 = max(0, r.x0 - 3.0); r.y0 = max(0, r.y0 - 2.5)
    r.x1 = min(page.rect.width, r.x1 + 3.0); r.y1 = min(page.rect.height, r.y1 + 2.5)
    area = r.width * r.height
    sc = scale
    if area > 90000:
        sc = max(2.0, scale * 0.62)
    elif area > 40000:
        sc = max(2.2, scale * 0.78)
    pix = page.get_pixmap(matrix=pymupdf.Matrix(sc, sc), clip=r, alpha=False)
    pix.save(png)
    return r


def render(pages_json='pages.json', trans_json='translations.json', out='out.pdf',
           scale=3.0, only=None):
    pages = json.load(open(pages_json))
    try:
        _tasks = json.load(open('tasks.json'))
        _old = {u['id']: u['text'] for t in _tasks for u in t['units']}
    except Exception:
        _old = {}
    for pg in pages:
        pg.setdefault('header', None); pg.setdefault('toc', {})
    trans = json.load(open(trans_json))
    doc = pymupdf.open(SRC)
    book = pymupdf.open('book.pdf')
    todo = [p for p in pages if only is None or p['page'] in only]
    os.makedirs('snips', exist_ok=True)
    nreg = 0
    if only is not None:
        outdoc = pymupdf.open()
        for p in todo:
            outdoc.insert_pdf(doc, from_page=p['page'] - 1, to_page=p['page'] - 1)
        doc = outdoc
        idx = {p['page']: i for i, p in enumerate(todo)}
    else:
        idx = {p['page']: p['page'] - 1 for p in todo}
    for p in todo:
        page = doc[idx[p['page']]]
        # inline math crops from the original book (exact appearance)
        inl = {}
        bpage = book[p['page'] - 1]
        for u in p['units']:
            for sg in u['segs']:
                if sg['t'] != 'math' or sg.get('img'):
                    continue
                txt = sg['s'].strip()
                if len(txt) < 2 or not worth_image(txt):
                    continue
                r = pymupdf.Rect(sg['bbox'])
                if r.width < 0.8 or r.height < 0.8:
                    continue
                r.x0 -= 0.8; r.y0 -= 1.0; r.x1 += 0.8; r.y1 += 0.8
                png = f'snips/inl2_{sg["id"]}.png'
                pix = bpage.get_pixmap(matrix=pymupdf.Matrix(3, 3), clip=r, alpha=False)
                pix.save(png)
                inl[sg['id']] = (png, r.width, r.height)
        regions = []          # (bbox, png) images to paste back after redaction
        # 1. ruled tables -> keep whole
        tbl_boxes = [list(tb) for tb in p.get('tables', [])]
        tbl_extra = set()
        if tbl_boxes:
            for tb in tbl_boxes:
                top0 = tb[1]
                for u in p['units']:
                    ut = ''.join(sg.get('s', '') for sg in u['segs'] if sg['t'] == 'text')
                    if ut.strip().lower().startswith(('table', 'figure')):
                        continue
                    if (top0 - 46 < u['bbox'][3] <= top0 + 12 and
                            (u['bbox'][2] - u['bbox'][0]) < 0.90 * (tb[2] - tb[0]) and
                            u['bbox'][1] < top0):
                        tb[1] = min(tb[1], u['bbox'][1] - 1)
                for u in p['units']:
                    cy = (u['bbox'][1] + u['bbox'][3]) / 2
                    if tb[1] - 1 <= cy < top0:
                        tbl_extra.add(u['id'])
            tbl_boxes = [tuple(tb) for tb in tbl_boxes]

        def utext(u):
            o = ''
            for sg in u['segs']:
                o += sg['s'] if sg['t'] == 'text' else ('⟦' + sg['id'] + '⟧' if sg.get('img') else sg['s'])
            return o

        for u in p['units']:
            if u['id'] in trans and u['id'] in _old and _old[u['id']] != utext(u):
                del trans[u['id']]

        def in_table(u):
            cx = (u['bbox'][0] + u['bbox'][2]) / 2
            cy = (u['bbox'][1] + u['bbox'][3]) / 2
            return any(tb[0] <= cx <= tb[2] and tb[1] <= cy <= tb[3] for tb in tbl_boxes)

        for tb in tbl_boxes:
            png = snap_name('tbl', p['page'], tb)
            regions.append((snapshot(page, tb, scale, png), png))
        # 2. inline math fragments (single-line, appear mid-sentence) -> attach to host text
        inline = [u for u in p['units'] if u['whole_math'] and not in_table(u)
                  and (u['bbox'][3] - u['bbox'][1]) < u['size'] * 1.6]
        inl_png = {}
        for m in inline:
            png = f'snips/inl_{m["id"]}.png'
            r = snapshot(page, m['bbox'], scale, png)
            inl_png[m['id']] = (png, r.width, r.height)
        host = {}
        for m in inline:
            yc = (m['bbox'][1] + m['bbox'][3]) / 2
            xc = (m['bbox'][0] + m['bbox'][2]) / 2
            best = None
            best_area = 1e18
            for u in p['units']:
                if u['id'] not in trans or u['whole_math']:
                    continue
                uy = (u['bbox'][1] + u['bbox'][3]) / 2
                inside = (u['bbox'][0] - 3 <= xc <= u['bbox'][2] + 3 and
                          u['bbox'][1] - 3 <= yc <= u['bbox'][3] + 3)
                after = (u['bbox'][2] <= m['bbox'][0] + 12 and u['bbox'][2] >= m['bbox'][0] - 160)
                if abs(uy - yc) < max(6.0, u['size'] * 0.7) and (inside or after):
                    area = (u['bbox'][2] - u['bbox'][0]) * (u['bbox'][3] - u['bbox'][1])
                    if area < best_area:
                        best = u; best_area = area
            if best is not None:
                host.setdefault(best['id'], []).append(m['id'])
        orphans = [m for m in inline if not any(m['id'] in v for v in host.values())]
        # 2b. display-math blocks -> keep as images (merge vertically adjacent ones)
        wm = sorted([u for u in p['units'] if u['whole_math'] and not in_table(u) and u['id'] not in inl_png],
                    key=lambda u: u['bbox'][1])
        groups = []
        for u in wm:
            if groups:
                gx0, gy0, gx1, gy1 = groups[-1]['bbox']
                if abs(u['bbox'][0] - gx0) < 6 and u['bbox'][1] - gy1 < 3.0:
                    groups[-1]['bbox'] = [min(gx0, u['bbox'][0]), gy0,
                                          max(gx1, u['bbox'][2]), max(gy1, u['bbox'][3])]
                    groups[-1]['units'].append(u)
                    continue
            groups.append(dict(bbox=list(u['bbox']), units=[u]))
        for g in groups:
            png = snap_name('math', p['page'], g['bbox'])
            regions.append((snapshot(page, g['bbox'], scale, png), png))
        # 3. redaction rects: all text spans belonging to translated units or kept regions
        red = []
        red_units = [u for u in p['units'] if ((u['id'] in trans and not u['whole_math']) or u['whole_math'])
                     and not in_table(u)]
        for b in page.get_text('dict')['blocks']:
            if b['type'] != 0:
                continue
            for l in b['lines']:
                sp = [s for s in l['spans'] if s['text'].strip()]
                if not sp:
                    continue
                bx0 = min(s['bbox'][0] for s in sp); by0 = min(s['bbox'][1] for s in sp)
                bx1 = max(s['bbox'][2] for s in sp); by1 = max(s['bbox'][3] for s in sp)
                cx, cy = (bx0 + bx1) / 2, (by0 + by1) / 2
                hit = any(u['bbox'][0] - 1.5 <= cx <= u['bbox'][2] + 1.5 and
                          u['bbox'][1] - 2.0 <= cy <= u['bbox'][3] + 2.0 for u in red_units)
                if hit:
                    red.append((bx0 - 1.0, by0 - 1.4, bx1 + 1.0, by1 + 0.6))
        for r, _ in regions:
            red.append((r.x0 + 0.5, r.y0 + 0.5, r.x1 - 0.5, r.y1 - 0.5))
        hdr0 = p.get('header')
        if hdr0:
            hb = hdr0['bbox']
            red.append((84.0, hb[1] - 2.0, 511.0, hb[3] + 2.0))
        if red:
            bpix = page.get_pixmap(matrix=pymupdf.Matrix(2.0, 2.0), alpha=False)
            for r in red:
                page.add_redact_annot(pymupdf.Rect(*r), fill=bg_color(bpix, pymupdf.Rect(*r), 2.0))
        if red:
            page.apply_redactions(images=0, graphics=0, text=0)
        # 4. paste kept regions, then draw translated text
        for r, png in regions:
            page.insert_image(r, filename=png)
        # page header title (translated separately)
        hdr = p.get('header')
        hdr_unit = None
        if hdr:
            hx0, hy0, hx1, hy1 = hdr['bbox']
            right = int(hdr['page_no']) % 2 == 0   # even pages: title on the right, number on the left
            hdr_unit = dict(id=hdr['id'] + '_t', bbox=[84.6, hy0, 510.4, hy1], size=hdr['size'],
                            bold=hdr['bold'], font=hdr['font'], lines=1,
                            align='right' if right else 'left', segs=[])
        # available vertical space down to the next drawn unit
        def in_tbl(u):
            cx = (u['bbox'][0] + u['bbox'][2]) / 2
            cy = (u['bbox'][1] + u['bbox'][3]) / 2
            return any(tb[0] <= cx <= tb[2] and tb[1] <= cy <= tb[3] for tb in tbl_boxes)

        vis = sorted([u for u in p['units'] if u['id'] in trans and not in_tbl(u)],
                     key=lambda u: (u['bbox'][1], u['bbox'][0]))
        # merge heavily overlapping fragments so they don't draw on top of each other
        MERGE = False
        def area(b):
            return max(1.0, (b[2] - b[0]) * (b[3] - b[1]))
        merged_units = []
        used = set()
        for i, u in enumerate(vis if MERGE else []):
            if u['id'] in used:
                continue
            grp = [u]
            for v in vis[i + 1:]:
                if v['id'] in used:
                    continue
                a, b = u['bbox'], v['bbox']
                ox = min(a[2], b[2]) - max(a[0], b[0])
                oy = min(a[3], b[3]) - max(a[1], b[1])
                if ox <= 0 or oy <= 0:
                    continue
                inter = ox * oy
                if (inter / min(area(a), area(b)) > 0.55 and
                        (a[3] - a[1]) < 42 and (b[3] - b[1]) < 42):
                    grp.append(v)
            if len(grp) > 1:
                grp.sort(key=lambda z: (round(z['bbox'][1]), z['bbox'][0]))
                txt = ''.join((trans.get(z['id']) or '') for z in grp)
                bb = [min(z['bbox'][0] for z in grp), min(z['bbox'][1] for z in grp),
                      max(z['bbox'][2] for z in grp), max(z['bbox'][3] for z in grp)]
                mid = 'm_' + u['id']
                trans[mid] = txt
                merged_units.append(dict(id=mid, bbox=bb, size=max(z['size'] for z in grp),
                                         bold=any(z.get('bold') for z in grp), font=grp[0].get('font', ''),
                                         align='left', lines=max(z.get('lines', 1) for z in grp),
                                         segs=[sg for z in grp for sg in z['segs']]))
                for z in grp:
                    used.add(z['id'])
        if merged_units:
            vis = [u for u in vis if u['id'] not in used] + merged_units
            vis.sort(key=lambda u: (u['bbox'][1], u['bbox'][0]))
            for mu in merged_units:
                pass
        for i, u in enumerate(vis):
            limit = page.rect.height - 36
            for v in vis[i + 1:]:
                if v['bbox'][1] > u['bbox'][1] + 2:
                    limit = min(limit, v['bbox'][1])
                    break
            for bb in tbl_boxes + [g['bbox'] for g in groups]:
                if bb[1] > u['bbox'][1] + 2 and bb[1] < limit:
                    limit = bb[1]
            avail = max(u['bbox'][3] - u['bbox'][1], limit - u['bbox'][1] - 2)
            xend, by = draw_unit(page, u, trans[u['id']], avail, inl)
            for mid in host.get(u['id'], []):
                png, iw, ih = inl_png[mid]
                page.insert_image(pymupdf.Rect(xend + 0.8, by - ih * 0.92, xend + 0.8 + iw, by - ih * 0.92 + ih),
                                  filename=png)
                xend += iw + 1.2
        for m in orphans:
            png, iw, ih = inl_png[m['id']]
            page.insert_image(pymupdf.Rect(m['bbox'][0], m['bbox'][1], m['bbox'][0] + iw, m['bbox'][1] + ih),
                              filename=png)
        if hdr_unit and hdr_unit['id'] in trans:
            draw_unit(page, hdr_unit, trans[hdr_unit['id']], hdr_unit['bbox'][3] - hdr_unit['bbox'][1])
        if hdr:
            fn = F.get(F_SANS if any(hdr['font'].startswith(x) for x in SANS_PREFIX) else F_BODY)
            pno = hdr['page_no']
            sz = hdr['size']
            tw = fn.text_length(pno, sz)
            hy = hdr['bbox'][3] - sz * 0.28
            hx = (510.4 - tw) if int(pno) % 2 == 1 else 84.6
            page.insert_text((hx, hy), pno, fontname=FNAME.get(F_SANS if any(hdr['font'].startswith(x) for x in SANS_PREFIX) else F_BODY, 'cjkR'),
                             fontfile=F_SANS if any(hdr['font'].startswith(x) for x in SANS_PREFIX) else F_BODY,
                             fontsize=sz, color=(0.05, 0.05, 0.05))
        nreg += len(regions)
    doc.save(out, garbage=4, deflate=True)
    print('saved', out, 'pages', len(todo), 'kept-regions', nreg)


if __name__ == '__main__':
    args = sys.argv[1:]
    only = None
    outs = []
    for a in args:
        if a.startswith('--only='):
            only = set(int(x) for x in a[7:].split(','))
        else:
            outs.append(a)
    args = outs
    scale = 3.0
    if args and re.fullmatch(r'\d+(\.\d+)?', args[-1]):
        scale = float(args[-1]); args = args[:-1]
    render(args[0], args[1], args[2], scale=scale, only=only)
