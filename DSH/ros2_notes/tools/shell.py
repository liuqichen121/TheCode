"""Render a page in the sphinx_rtd_theme shell."""

HEAD = """<!DOCTYPE html>
<html class="writer-html5" lang="zh-CN" data-content_root="{root}">
<head>
  <meta charset="utf-8" /><meta name="viewport" content="width=device-width, initial-scale=1" />
  <meta name="viewport" content="width=device-width, initial-scale=1.0" />
  <title>{title} &mdash; {sitename} 文档</title>
      <link rel="stylesheet" type="text/css" href="{root}_static/pygments.css" />
      <link rel="stylesheet" type="text/css" href="{root}_static/css/theme.css" />
      <link rel="stylesheet" type="text/css" href="{root}_static/copybutton.css" />
      <link rel="stylesheet" type="text/css" href="{root}_static/tabs.css" />
    <link rel="shortcut icon" href="{root}_static/favicon.ico"/>
        <script src="{root}_static/jquery.js"></script>
        <script src="{root}_static/_sphinx_javascript_frameworks_compat.js"></script>
        <script src="{root}_static/documentation_options.js"></script>
        <script src="{root}_static/doctools.js"></script>
        <script src="{root}_static/sphinx_highlight.js"></script>
        <script src="{root}_static/clipboard.min.js"></script>
        <script src="{root}_static/copybutton.js"></script>
    <script src="{root}_static/js/theme.js"></script>
    <style>
      .zh-banner {{ background: #f3f6f8; border-left: 4px solid #2980b9; padding: .6em .9em;
                   margin: 0 0 1.2em; font-size: 90%; color: #404040; }}
      .rst-content .highlight pre {{ font-size: 13px; }}
      /* 让表格单元格换行，避免中文长句被 nowrap 截断 */
      .rst-content .wy-table-responsive table td,
      .rst-content .wy-table-responsive table th {{ white-space: normal; word-break: break-word; }}
      .rst-content table.docutils {{ width: 100%; }}
      .rst-content table.docutils td p,
      .rst-content table.docutils th p {{ margin-bottom: 0; }}
    </style>
</head>

<body class="wy-body-for-nav">
  <div class="wy-grid-for-nav">
    <nav data-toggle="wy-nav-shift" class="wy-nav-side">
      <div class="wy-side-scroll">
        <div class="wy-side-nav-search" >
          <a href="{root}index.html" class="icon icon-home">
            {logotext}
{logoimg_tag}          </a>
        </div><div class="wy-menu wy-menu-vertical" data-spy="affix" role="navigation" aria-label="Navigation menu">
{nav}
        </div>
      </div>
    </nav>

    <section data-toggle="wy-nav-shift" class="wy-nav-content-wrap"><nav class="wy-nav-top" aria-label="Mobile navigation menu" >
          <i data-toggle="wy-nav-top" class="fa fa-bars"></i>
          <a href="{root}index.html">{logotext}</a>
      </nav>

      <div class="wy-nav-content">
        <div class="rst-content">
          <div role="navigation" aria-label="Page navigation">
  <ul class="wy-breadcrumbs">
      <li><a href="{root}index.html" class="icon icon-home" aria-label="Home"></a></li>
{breadcrumbs}
      <li class="wy-breadcrumbs-aside">
              <a href="{source}" class="fa fa-github"> 查看原文</a>
      </li>
  </ul>
  <hr/>
</div>
          <div role="main" class="document" itemscope="itemscope" itemtype="http://schema.org/Article">
           <div itemprop="articleBody">
{banner}
{content}
           </div>
          </div>
          <footer><div class="rst-footer-buttons" role="navigation" aria-label="Footer">
{prev}{next}
  </div>
  <hr/>
  <div role="contentinfo">
    <p>{copyright}</p>
  </div>
</div>
        </div>
      </div>
    </section>
  </div>
  <script>jQuery(function () {{ SphinxRtdTheme.Navigation.enable(true); }});</script>
</body>
</html>
"""


def nav_html(items, current):
    """items: list of (level, text, href)"""
    out = []
    for lvl, text, href in items:
        cls = f'toctree-l{lvl}'
        if href == current:
            cls += ' current'
        a = f'<a class="reference internal" href="{href}">{text}</a>' if href else f'<span>{text}</span>'
        out.append(f'<li class="{cls}">{a}</li>')
    return '\n'.join(out)


def page(path, title, sitename, logotext, logoimg, root, source, nav, breadcrumbs,
         content, prev=('', ''), nxt=('', ''), banner='', copyright_=''):
    prev_html = (f'        <a href="{prev[1]}" class="btn btn-neutral float-left" title="{prev[0]}" '
                 f'rel="prev"><span class="fa fa-arrow-circle-left" aria-hidden="true"></span> 上一页</a>\n'
                 if prev[0] else '')
    next_html = (f'        <a href="{nxt[1]}" class="btn btn-neutral float-right" title="{nxt[0]}" '
                 f'rel="next">下一页 <span class="fa fa-arrow-circle-right" aria-hidden="true"></span></a>\n'
                 if nxt[0] else '')
    logoimg_tag = (f'              <img src="{root}_static/{logoimg}" class="logo" alt="Logo"/>\n'
                   if logoimg else '')
    return HEAD.format(root=root, title=title, sitename=sitename, nav=nav,
                       logoimg_tag=logoimg_tag,
                       logotext=logotext, logoimg=logoimg,
                       breadcrumbs=breadcrumbs, source=source, content=content,
                       prev=prev_html, next=next_html, banner=banner,
                       copyright=copyright_)
