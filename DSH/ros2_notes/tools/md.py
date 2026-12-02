"""Minimal markup -> HTML for the mirrored sites."""
import html as H
import re


IMAGE_GROUP = re.compile(r'([^|]*)\|([^|]*)\|(.+)')
IMG = re.compile(r'!\[\[([^|\]]*)\|([^|\]]*)\|([^\]]+)\]\]')


def image(m) -> str:
    cap, alt, fn = m.group(1).strip(), m.group(2).strip(), m.group(3).strip()
    root = image.root
    out = []
    if cap:
        out.append(f'<p class="caption"><span class="caption-text">{H.escape(cap, quote=False)}</span></p>')
    out.append(f'<p><img alt="{H.escape(alt or cap, quote=False)}" src="{root}_images/{fn}" /></p>')
    return '\n'.join(out)


def inline(t: str) -> str:
    t = H.escape(t, quote=False)
    t = IMG.sub(lambda m: m.group(0), t)
    t = re.sub(r'`([^`]+)`', r'<code class="docutils literal notranslate"><span class="pre">\1</span></code>', t)
    t = re.sub(r'\*\*([^*]+)\*\*', r'<strong>\1</strong>', t)
    root = getattr(inline, 'root', '')
    def _link(m):
        label, href = m.group(1), m.group(2)
        if href.startswith(('#', 'http')):
            return f'<a class="reference internal" href="{href}">{label}</a>'
        return f'<a class="reference internal" href="{root}{href}">{label}</a>'
    t = re.sub(r'\[\[([^|\]]+)\|([^\]]+)\]\]', _link, t)
    t = re.sub(r'\[([^\]]+)\]\((https?://[^)]+)\)', r'<a class="reference external" href="\2">\1</a>', t)
    return t


ADMON = {
    'note': ('note', 'Note'),
    'warning': ('warning', 'Warning'),
    'tip': ('hint', 'Tip'),
    'hint': ('hint', 'Hint'),
    'important': ('important', 'Important'),
    'danger': ('danger', 'Danger'),
}


def render(src: str, root: str = '') -> str:
    """root: relative prefix to site root (e.g. '../')."""
    image.root = root
    inline.root = root
    out = []
    lines = src.split('\n')
    i = 0
    n = len(lines)
    list_stack = []   # list of 'ul'/'ol'

    def close_lists(to=0):
        while len(list_stack) > to:
            out.append(f'</{list_stack.pop()}>')

    while i < n:
        ln = lines[i]
        s = ln.rstrip()

        if not s.strip():
            i += 1
            continue

        m = re.match(r'^```(\w*)\s*$', s)
        if m:
            lang = m.group(1) or 'none'
            i += 1
            buf = []
            while i < n and not re.match(r'^```\s*$', lines[i]):
                buf.append(lines[i])
                i += 1
            i += 1
            close_lists()
            code = H.escape('\n'.join(buf))
            out.append(f'<div class="highlight-{lang} notranslate"><div class="highlight"><pre>'
                       f'<span></span>{code}</pre></div></div>')
            continue

        m = re.match(r'^:::(note|warning|tip|hint|important|danger)\s*(.*)$', s.strip())
        if m:
            kind, title = m.group(1), m.group(2).strip()
            cls, default = ADMON[kind]
            i += 1
            buf = []
            while i < n and lines[i].strip() != ':::':
                buf.append(lines[i])
                i += 1
            i += 1
            close_lists()
            inner = render('\n'.join(buf), root)
            head = f'<p class="admonition-title">{inline(title) if title else default}</p>'
            out.append(f'<div class="admonition {cls}">{head}{inner}</div>')
            continue

        m = re.match(r'^(#{1,6})\s+(.*)$', s)
        if m:
            lvl, txt = len(m.group(1)), m.group(2).strip()
            anchor = re.sub(r'[^\w\u4e00-\u9fff-]+', '-', txt).strip('-').lower() or f'section-{i}'
            close_lists()
            if lvl == 1:
                out.append(f'<section id="{anchor}">')
                out.append(f'<h1>{inline(txt)}<a class="headerlink" href="#{anchor}" title="Link to this heading"></a></h1>')
            else:
                tag = f'h{min(lvl,6)}'
                out.append(f'<{tag}>{inline(txt)}<a class="headerlink" href="#{anchor}" title="Link to this heading"></a></{tag}>')
            i += 1
            continue

        if s.strip().startswith('|') and i + 1 < n and re.match(r'^\|[\s:|-]+\|$', lines[i + 1].strip()):
            close_lists()
            def split_row(line):
                body = line.strip()
                if body.startswith('|'):
                    body = body[1:]
                if body.endswith('|') and not body.endswith('\\|'):
                    body = body[:-1]
                cells = re.split(r'(?<!\\)\|', body)
                return [c.strip().replace('\\|', '|') for c in cells]

            rows = []
            rows.append(split_row(s))
            i += 2
            while i < n and lines[i].strip().startswith('|'):
                rows.append(split_row(lines[i]))
                i += 1
            t = ['<div class="wy-table-responsive"><table class="docutils align-default"><thead><tr>']
            t += [f'<th class="head"><p>{inline(c)}</p></th>' for c in rows[0]]
            t.append('</tr></thead><tbody>')
            for r in rows[1:]:
                t.append('<tr>')
                t += [f'<td><p>{inline(c)}</p></td>' for c in r]
                t.append('</tr>')
            t.append('</tbody></table></div>')
            out.append('\n'.join(t))
            continue

        m = re.match(r'^(\s*)([-*])\s+(.*)$', ln)
        if m:
            indent = len(m.group(1))
            level = indent // 2 + 1
            while len(list_stack) < level:
                out.append('<ul>')
                list_stack.append('ul')
            while len(list_stack) > level:
                out.append(f'</{list_stack.pop()}>')
            item = m.group(3)
            box = ''
            if item.startswith('[ ] '):
                box, item = '@@BOX0@@ ', item[4:]
            elif item.lower().startswith('[x] '):
                box, item = '@@BOX1@@ ', item[4:]
            i += 1
            sub = []
            while i < n and re.match(r'^\s{2,}([-*]|\d+\.)\s+', lines[i]):
                sub.append(lines[i])
                i += 1
            li_html = (box + inline(item)).replace('@@BOX0@@', '&#9744;').replace('@@BOX1@@', '&#9745;')
            out.append(f'<li><p>{li_html}</p>')
            if sub:
                ded = [l[2:] for l in sub]
                out.append(render('\n'.join(ded), root))
            out.append('</li>')
            continue

        m = re.match(r'^(\s*)(\d+)\.\s+(.*)$', ln)
        if m:
            indent = len(m.group(1))
            level = indent // 2 + 1
            while len(list_stack) < level:
                out.append('<ol>')
                list_stack.append('ol')
            while len(list_stack) > level:
                out.append(f'</{list_stack.pop()}>')
            item = m.group(3)
            i += 1
            sub = []
            while i < n and re.match(r'^\s{2,}([-*]|\d+\.)\s+', lines[i]):
                sub.append(lines[i])
                i += 1
            out.append(f'<li><p>{inline(item)}</p>')
            if sub:
                out.append(render('\n'.join(l[2:] for l in sub), root))
            out.append('</li>')
            continue

        if re.fullmatch(r'!\[\[[^\]]+\]\]', s.strip()):
            close_lists()
            ms = re.fullmatch(r'!\[\[([^\]]+)\]\]', s.strip())
            out.append('<div class="figure">' + image(IMAGE_GROUP.match(ms.group(1))) + '</div>')
            i += 1
            continue

        if s.startswith('>'):
            close_lists()
            buf = []
            while i < n and lines[i].startswith('>'):
                buf.append(lines[i].lstrip('> ').rstrip())
                i += 1
            out.append('<blockquote><div>' + render('\n'.join(buf), root) + '</div></blockquote>')
            continue

        # paragraph: gather until blank / structural
        close_lists()
        buf = [s.strip()]
        i += 1
        while i < n and lines[i].strip() and not re.match(r'^(#{1,6}\s|```|:::|>\s?|\s*[-*]\s|\s*\d+\.\s|\|)', lines[i]):
            buf.append(lines[i].strip())
            i += 1
        out.append(f'<p>{" ".join(inline(x) for x in buf)}</p>')

    close_lists()
    out.append('</section>' if any(x.startswith('<section id=') for x in out) else '')
    return '\n'.join(x for x in out if x != '')
