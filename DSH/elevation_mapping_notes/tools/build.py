"""重建本站：python3 tools/build.py

源码在 site_src/（Markdown + 自定义标记），输出到 site/。
"""
import sys, pathlib, shutil

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(HERE))
import md
from shell import page

SRC = ROOT / 'site_src'
OUT = ROOT / 'site'
BASE = 'https://leggedrobotics.github.io/elevation_mapping_cupy/'
SITE = 'elevation_mapping_cupy'
LOGOTEXT = 'elevation_mapping_cupy（中文）'
COPY = ('© Copyright 2022, Takahiro Miki, Gian Erni. '
        '中文整理版基于官方文档，仅供学习使用。')

PAGES = [
    ('index.md', 'index.html', 'Elevation Mapping CuPy', None),
    ('getting_started/introduction.md', 'getting_started/introduction.html', 'Introduction', 'getting_started/introduction.html'),
    ('getting_started/installation.md', 'getting_started/installation.html', 'Installation', 'getting_started/installation.html'),
    ('getting_started/tutorial.md', 'getting_started/tutorial.html', 'Tutorial', 'getting_started/tutorial.html'),
    ('usage/plugins.md', 'usage/plugins.html', 'Plugins', 'usage/plugins.html'),
    ('usage/parameters.md', 'usage/parameters.html', 'Parameters', 'usage/parameters.html'),
    ('usage/semantics.md', 'usage/semantics.html', 'Semantics', 'usage/semantics.html'),
    ('python/index.md', 'python/index.html', 'Python software', 'python/index.html'),
    ('release_notes/jazzy_release.md', 'release_notes/jazzy_release.html', 'Jazzy Release', 'release_notes/jazzy_release.html'),
]

GROUPS = [
    ('Getting Started', [
        ('Introduction', 'getting_started/introduction.html'),
        ('Installation', 'getting_started/installation.html'),
        ('Tutorial', 'getting_started/tutorial.html'),
    ]),
    ('Usage', [
        ('Plugins', 'usage/plugins.html'),
        ('Parameters', 'usage/parameters.html'),
        ('Semantics', 'usage/semantics.html'),
    ]),
    ('Library', [
        ('Python', 'python/index.html'),
    ]),
    ('Release Notes', [
        ('Jazzy Release', 'release_notes/jazzy_release.html'),
    ]),
]

TITLES_ZH = {
    'getting_started/introduction.html': '简介',
    'getting_started/installation.html': '安装',
    'getting_started/tutorial.html': '教程',
    'usage/plugins.html': '插件',
    'usage/parameters.html': '参数',
    'usage/semantics.html': '语义',
    'python/index.html': 'Python 接口',
    'release_notes/jazzy_release.html': 'Jazzy 发布说明',
}


def build_nav(current, root):
    rows = ['<ul class="current">']
    for group, items in GROUPS:
        rows.append(f'<p class="caption" role="heading"><span class="caption-text">{group}</span></p>')
        rows.append('<ul>')
        for label, href in items:
            cls = 'toctree-l1 current' if href == current else 'toctree-l1'
            zh = TITLES_ZH.get(href, '')
            text = f'{label} <span style="opacity:.7">/ {zh}</span>' if zh else label
            rows.append(f'<li class="{cls}"><a class="reference internal" href="{root}{href}">{text}</a></li>')
        rows.append('</ul>')
    rows.append('</ul>')
    return '\n'.join(rows)


def build():
    if not (OUT / '_static').exists():
        raise SystemExit('缺少 site/_static（主题资源）。请从官方站复制后再构建。')
    for old in OUT.rglob('*.html'):
        old.unlink()

    for i, (src, out, title, orig) in enumerate(PAGES):
        depth = out.count('/')
        root = '../' * depth
        content = md.render((SRC / src).read_text(encoding='utf-8'), root)
        zh = TITLES_ZH.get(out, '')
        crumb_items = []
        if depth:
            crumb_items.append(f'      <li class="breadcrumb-item active">{zh} ({title})</li>')
        else:
            crumb_items.append(f'      <li class="breadcrumb-item active">{title}</li>')
        prev = ('', '')
        nxt = ('', '')
        if i > 0:
            prev = (PAGES[i - 1][2], root + PAGES[i - 1][1])
        if i < len(PAGES) - 1:
            nxt = (PAGES[i + 1][2], root + PAGES[i + 1][1])
        source = BASE + (orig or 'index.html')
        banner = ('<div class="zh-banner">本页为中文整理版，内容基于 '
                  f'<a href="{BASE}" target="_blank" rel="noopener">elevation_mapping_cupy 官方文档</a>。</div>')
        html_out = page(out, f'{title}', SITE, LOGOTEXT, '', root, source,
                        build_nav(out, root), '\n'.join(crumb_items), content,
                        prev=prev, nxt=nxt, banner=banner, copyright_=COPY)
        dst = OUT / out
        dst.parent.mkdir(parents=True, exist_ok=True)
        dst.write_text(html_out, encoding='utf-8')
        print('wrote', dst.relative_to(OUT))


if __name__ == '__main__':
    build()
