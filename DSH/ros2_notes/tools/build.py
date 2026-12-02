"""重建本站：python3 tools/build.py

源码在 site_src/（Markdown + 自定义标记），输出到 site/。
图片从 site/_images 读取（已随仓库提供）。
"""
import sys, pathlib, shutil, html

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(HERE))
import md
from shell import page

SRC = ROOT / 'site_src'
OUT = ROOT / 'site'
ASSETS = OUT   # 站点自带 _static / _images，构建时不再复制
SITE = 'ROS 2 Documentation: Humble'
LOGOTEXT = 'ROS 2 教程（中文）'
LOGOIMG = 'humble-small.png'
COPY = ('© 版权所有 2024, Open Source Robotics Foundation. '
        '中文整理版基于 ROS 2 Humble 官方文档（Apache-2.0），仅供学习使用。')

# (src_relpath, out_relpath, title)
PAGES = [
    ('index.md', 'index.html', '教程总览'),
    ('Tutorials/Beginner-CLI-Tools.md', 'Tutorials/Beginner-CLI-Tools.html', '初级: 命令行交互工具'),
    ('Tutorials/Beginner-CLI-Tools/Configuring-ROS2-Environment.md', 'Tutorials/Beginner-CLI-Tools/Configuring-ROS2-Environment.html', '配置环境'),
    ('Tutorials/Beginner-CLI-Tools/Introducing-Turtlesim.md', 'Tutorials/Beginner-CLI-Tools/Introducing-Turtlesim.html', '使用 turtlesim, ros2, rqt'),
    ('Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Nodes.md', 'Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Nodes.html', '理解节点'),
    ('Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Topics.md', 'Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Topics.html', '理解 topics'),
    ('Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Services.md', 'Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Services.html', '理解服务'),
    ('Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Parameters.md', 'Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Parameters.html', '理解参数'),
    ('Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Actions.md', 'Tutorials/Beginner-CLI-Tools/Understanding-ROS2-Actions.html', '理解 actions'),
    ('Tutorials/Beginner-CLI-Tools/Using-Rqt-Console.md', 'Tutorials/Beginner-CLI-Tools/Using-Rqt-Console.html', '使用 rqt_console 查看日志'),
    ('Tutorials/Beginner-CLI-Tools/Launching-Multiple-Nodes.md', 'Tutorials/Beginner-CLI-Tools/Launching-Multiple-Nodes.html', '启动多个节点'),
    ('Tutorials/Beginner-CLI-Tools/Recording-And-Playing-Back-Data.md', 'Tutorials/Beginner-CLI-Tools/Recording-And-Playing-Back-Data.html', '记录和回放数据'),
]

# breadcrumb trail per page
CRUMBS = {
    'index.html': [],
    'Tutorials/Beginner-CLI-Tools.html': [('教程', 'index.html')],
}
for _, out, title in PAGES[2:]:
    CRUMBS[out] = [('教程', 'index.html'),
                   ('初级: 命令行交互工具', 'Tutorials/Beginner-CLI-Tools.html')]

EXTERNAL = [
    ('初级: 客户端库', 'https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries.html'),
    ('－ 使用 colcon 构建包', 'https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Colcon-Tutorial.html'),
    ('－ 创建工作空间', 'https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Creating-A-Workspace/Creating-A-Workspace.html'),
    ('－ 创建 ROS 2 包', 'https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Creating-Your-First-ROS2-Package.html'),
    ('－ 发布者与订阅者（C++）', 'https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Writing-A-Simple-Cpp-Publisher-And-Subscriber.html'),
    ('－ 发布者与订阅者（Python）', 'https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Writing-A-Simple-Py-Publisher-And-Subscriber.html'),
    ('－ 服务与客户端（C++）', 'https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Writing-A-Simple-Cpp-Service-And-Client.html'),
    ('－ 服务与客户端（Python）', 'https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Writing-A-Simple-Py-Service-And-Client.html'),
    ('－ 自定义 msg 和 srv', 'https://docs.ros.org/en/humble/Tutorials/Beginner-Client-Libraries/Custom-ROS2-Interfaces.html'),
    ('中级教程', 'https://docs.ros.org/en/humble/Tutorials/Intermediate.html'),
    ('高级教程', 'https://docs.ros.org/en/humble/Tutorials/Advanced.html'),
]


def build_nav(current, root=''):
    rows = []
    rows.append('<ul class="current">')
    rows.append(f'<li class="toctree-l1 current"><a class="reference internal" href="{root}index.html">教程</a>')
    rows.append('<ul>')
    cli = 'Tutorials/Beginner-CLI-Tools.html'
    cls = 'toctree-l2 current' if current.startswith('Tutorials/') else 'toctree-l2'
    rows.append(f'<li class="{cls}"><a class="reference internal" href="{root}{cli}">初级: 命令行交互工具</a>')
    if current.startswith('Tutorials/'):
        rows.append('<ul>')
        for _, out, title in PAGES[2:]:
            c = 'toctree-l3 current' if out == current else 'toctree-l3'
            rows.append(f'<li class="{c}"><a class="reference internal" href="{root}{out}">{title}</a></li>')
        rows.append('</ul>')
    rows.append('</li>')
    for text, url in EXTERNAL:
        label = text.replace('－ ', '')
        prefix = '&nbsp;&nbsp;&nbsp;' if text.startswith('－') else ''
        rows.append(f'<li class="toctree-l2"><a class="reference external" href="{url}">{prefix}{html.escape(label)}</a></li>')
    rows.append('</ul>')
    rows.append('</li>')
    rows.append('</ul>')
    return '\n'.join(rows)


def build():
    if not (OUT / '_static').exists():
        raise SystemExit('缺少 site/_static（主题资源）。请从官方站复制后再构建。')
    for old in OUT.rglob('*.html'):
        old.unlink()

    for i, (src, out, title) in enumerate(PAGES):
        depth = out.count('/')
        root = '../' * depth
        content = md.render((SRC / src).read_text(encoding='utf-8'), root)
        base = out.rsplit('/', 1)[-1]
        if depth:
            crumbs = [f'      <li class="breadcrumb-item"><a href="{root}{href}">{t}</a></li>' for t, href in CRUMBS[out]]
            crumbs.append(f'      <li class="breadcrumb-item active">{title}</li>')
        else:
            crumbs = [f'      <li class="breadcrumb-item active">{title}</li>']
        prev = ('', '')
        nxt = ('', '')
        if i > 0:
            p_out = PAGES[i - 1][1]
            prev = (PAGES[i - 1][2], ('../' * depth) + p_out)
        if i < len(PAGES) - 1:
            n_out = PAGES[i + 1][1]
            nxt = (PAGES[i + 1][2], ('../' * depth) + n_out)
        banner = ('<div class="zh-banner">本页为中文整理版，内容基于 ROS 2 Humble 官方文档'
                  '（Apache-2.0）。原文：'
                  f'<a href="https://docs.ros.org/en/humble/Tutorials.html" target="_blank" rel="noopener">docs.ros.org</a></div>')
        html_out = page(out, title, SITE, LOGOTEXT, LOGOIMG, root,
                        'https://docs.ros.org/en/humble/Tutorials.html',
                        build_nav(out, root), '\n'.join(crumbs), content,
                        prev=prev, nxt=nxt, banner=banner, copyright_=COPY)
        dst = OUT / out
        dst.parent.mkdir(parents=True, exist_ok=True)
        dst.write_text(html_out, encoding='utf-8')
        print('wrote', dst.relative_to(OUT))

    (OUT / 'Tutorials.html').write_text((OUT / 'index.html').read_text(encoding='utf-8'), encoding='utf-8')
    print('wrote Tutorials.html')


if __name__ == '__main__':
    build()
