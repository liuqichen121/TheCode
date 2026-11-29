#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Build the 'Kalman Filter' note folder inside the user's Obsidian vault."""
import os, sys, json, re, shutil

sys.path.insert(0, '/home/liuqichen121/TheCode/kalman_study')
import vault_builder as V
import chapter_bodies as CB
BODIES = CB.BODIES

TARGET = '/home/liuqichen121/Documents/Node/Node/Kalman Filter'

FIX_POINTS = {
 4: ['状态更新方程：$\\hat{x}=\\hat{x}^{-}+K(z-\\hat{x}^{-})$。',
     '增益推导：让后验方差最小，对 K 求导得 $K=P^{-}/(P^{-}+R)$。',
     '协方差更新：$P=(1-K)P^{-}$；信息量形式 $1/P=1/P^{-}+1/R$。',
     '例 5：用一维 KF 估计建筑物的高度（真值约 50 m）。'],
 5: ['过程噪声 $Q$：风、摩擦、未建模动态。',
     '预测协方差 $P^{-}=P+Q$（一维）；模型越不可信，Q 越大。',
     '例 6 储罐温度、例 7/8 加热液体：Q 对收敛与平滑的影响。'],
 13: ['EKF 五方程：外推、协方差外推、增益、更新、协方差更新。',
      '例 11 雷达车辆定位、例 12 单摆角度。',
      'EKF 的陷阱：初值、强非线性、协方差非正定。'],
 14: ['sigma 点选取与权重 $w^{(m)},w^{(c)}$。',
      '无迹变换：均值、协方差、互协方差。',
      'UKF 预测/更新；例 13 雷达车辆、例 14 单摆角度。',
      '参数 $\\alpha,\\beta,\\kappa$ 的影响。'],
}
for _c in V.CH:
    if _c['n'] in FIX_POINTS:
        _c['points'] = FIX_POINTS[_c['n']]

PDF = '卡尔曼滤波器-中文译版.pdf'
PART_CN = {'I': '一', 'II': '二', 'III': '三', 'IV': '四', 'V': '五'}
PART_NAME = {k: v[0] for k, v in V.P.items()}

EXAMPLES = [
 dict(n=1, ch=3, page=41, title='称量金条', tag='静态系统',
      scene='用一台有噪声的秤反复称同一根金条，估计它的真实重量。',
      model='状态只有重量（静态）：$x_{n+1}=x_n$，无过程噪声。',
      steps=['每次称重得到一个测量 $z_n$；',
             '用加权平均更新：$\\hat{x}_{n,n}=\\hat{x}_{n,n-1}+\\frac{1}{n}(z_n-\\hat{x}_{n,n-1})$；',
             '测量越多，权重 $1/n$ 越小，估计越稳。'],
      takeaway='静态系统的“卡尔曼滤波”退化成递推平均；它说明“新息 × 小权重”就是修正。'),
 dict(n=2, ch=3, page=51, title='跟踪匀速飞行的飞机', tag='α-β',
      scene='雷达每隔 $\Delta t$ 测一次飞机距离，飞机近似匀速。',
      model='状态 $[x,\ \dot{x}]$；匀速模型 $x_{n+1}=x_n+\dot{x}_n\Delta t$。',
      steps=['用 α 修正位置：$\\hat{x}=\\hat{x}^{-}+\\alpha(z-\\hat{x}^{-})$；',
             '用 β 修正速度：$\\hat{\\dot{x}}=\\hat{\\dot{x}}^{-}+\\frac{\\beta}{\Delta t}(z-\\hat{x}^{-})$；',
             'α、β 越大越跟手，越小越平滑。'],
      takeaway='位置的新息同时修正速度——这是“用测量反推导数”的最小实现。'),
 dict(n=3, ch=3, page=60, title='跟踪加速飞行的飞机', tag='α-β-γ',
      scene='飞机在加速，匀速模型不够用。',
      model='状态 $[x,\\ \\dot{x},\\ \\ddot{x}]$；$x_{n+1}=x_n+\\dot{x}_n\\Delta t+\\frac12\\ddot{x}_n\\Delta t^2$。',
      steps=['加入 γ 修正加速度；',
             '预测时把加速度项带进位置与速度；',
             '观察“模型阶数不够”时滞后如何出现。'],
      takeaway='模型缺什么状态，滤波器就补不回来；先想清楚状态里该有哪几阶。'),
 dict(n=4, ch=3, page=66, title='使用 α-β-γ 滤波器跟踪加速飞行的飞机', tag='综合',
      scene='把 α-β-γ 用在一段完整的加速飞行轨迹上，画真值/测量/估计三条曲线。',
      model='同例 3，但走完整的 10 次迭代并做结果分析。',
      steps=['初始化位置/速度/加速度；', '逐拍预测 + 修正；', '比较不同 α、β、γ 的平滑度与滞后。'],
      takeaway='调参的本质是“信模型还是信测量”，没有一组参数对所有机动都最优。'),
 dict(n=5, ch=4, page=90, title='估计建筑物的高度', tag='一维 KF',
      scene='用不精确的高度计估计楼高（真值约 50 m），楼高不随时间变化。',
      model='静态模型：$x_{n+1}=x_n$，$p_{n+1,n}=p_{n,n}+q$（无过程噪声时 $q=0$）。',
      steps=['给一个粗略初值（如 60 m）和很大的 $p_0$；',
             '每测一次，按 $K=p/(p+r)$ 更新；',
             '观察 $p$ 逐次变小、估计收敛到 50 m 附近。'],
      takeaway='$p_0$ 宁大勿小：初始“没底”，滤波器才愿意听测量。'),
 dict(n=6, ch=5, page=105, title='估计罐中液体的温度', tag='过程噪声',
      scene='罐中液体温度基本恒定，但测量有噪声，模型也不完美。',
      model='静态模型 + 过程噪声 $q$：$p_{n+1,n}=p_{n,n}+q$。',
      steps=['先令 $q=0$，看估计“太自信”；', '加入 $q$，看滤波器重新愿意听测量；', '比较不同 $q$ 的曲线。'],
      takeaway='$q$ 是“模型不靠谱”的度量；$q$ 太小会让滤波器对变化反应迟钝。'),
 dict(n=7, ch=5, page=111, title='估计加热液体的温度 I', tag='线性动态',
      scene='液体被稳定加热，温度近似匀速上升。',
      model='状态 $[T,\\ \\dot{T}]$，匀速模型；测量为温度。',
      steps=['把“升温速率”放进状态；', '用测量同时修正温度和速率；', '观察速率估计的收敛。'],
      takeaway='把“导数”纳入状态，是卡尔曼滤波比滑动平均强的地方。'),
 dict(n=8, ch=5, page=116, title='估计加热液体的温度 II', tag='模型误差',
      scene='加热功率变化，升温速率不再恒定。',
      model='在例 7 基础上加大 $q$（或让速率缓慢变化）。',
      steps=['先用小 $q$，看模型失配导致的滞后；', '增大 $q$，看跟踪改善但噪声变大；', '找平滑与跟手的平衡点。'],
      takeaway='$q$ 的物理含义：你有多不相信“速率恒定”这个假设。'),
 dict(n=9, ch=9, page=187, title='车辆位置估计', tag='多变量',
      scene='GPS 只测位置，想同时估计位置与速度。',
      model='$\\mathbf{x}=[p\\ v]^{\\top}$，$F=\\begin{bmatrix}1&\\Delta t\\\\0&1\\end{bmatrix}$，$H=[1\\ 0]$。',
      steps=['初始化 $\\mathbf{x}_0,P_0$；', '预测：$\\hat{\\mathbf{x}}^{-}=F\\hat{\\mathbf{x}}$，$P^{-}=FPF^{\\top}+Q$；', '更新：$K=P^{-}H^{\\top}(HP^{-}H^{\\top}+R)^{-1}$。'],
      takeaway='只测位置也能估速度：协方差的非对角线把信息传过去。'),
 dict(n=10, ch=9, page=205, title='火箭高度估计', tag='多变量',
      scene='用高度测量估计火箭的高度与速度（上升段）。',
      model='状态 $[h\\ v]^{\\top}$，$F$ 含 $\\Delta t$；测量为高度。',
      steps=['按匀速模型预测；', '用高度测量更新；', '观察速度估计的滞后与噪声。'],
      takeaway='真实系统常有加速度/阻力；模型不够时，后面就要上 EKF。'),
 dict(n=11, ch=13, page=252, title='使用雷达的车辆位置估计', tag='EKF',
      scene='雷达测“距离 + 方位角”，二者都是非线性函数。',
      model='$\\mathbf{z}=[r\\ \\theta]^{\\top}=h(\\mathbf{x})+\\mathbf{v}$，$r=\\sqrt{x^2+y^2}$，$\\theta=\\arctan(y/x)$。',
      steps=['写出 $h(\\mathbf{x})$；', '求雅可比 $H=\\partial h/\\partial\\mathbf{x}$；', '在估计点线性化后套五方程。'],
      takeaway='EKF 的全部难点在“求雅可比”；求错一个符号就会发散。'),
 dict(n=12, ch=13, page=268, title='估计单摆角度', tag='EKF',
      scene='单摆是非线性系统：$\\ddot{\\theta}=-\\frac{g}{L}\\sin\\theta$。',
      model='状态 $[\\theta\\ \\omega]^{\\top}$，$f$ 含 $\\sin\\theta$。',
      steps=['离散化连续方程；', '求 $F=\\partial f/\\partial\\mathbf{x}$；', '用角度测量做 EKF。'],
      takeaway='小角度时 $\\sin\\theta\\approx\\theta$，退化成线性 KF；摆幅大时 EKF 才体现价值。'),
 dict(n=13, ch=14, page=306, title='使用雷达的车辆位置估计', tag='UKF',
      scene='同例 11，但改用 UKF，不做雅可比。',
      model='sigma 点穿过 $h(\\cdot)$，再加权重构均值/协方差。',
      steps=['由 $\\hat{\\mathbf{x}},P$ 生成 $2n+1$ 个 sigma 点；', '每个点算 $h(\\chi^{(i)})$；', '加权求 $\\hat{\\mathbf{z}},P_z,P_{xz}$，再算 $K$。'],
      takeaway='同一组数据下，UKF 通常比 EKF 更准，代价是计算量。'),
 dict(n=14, ch=14, page=324, title='估计单摆角度', tag='UKF',
      scene='同例 12，用 UKF 处理单摆的非线性。',
      model='sigma 点传播单摆方程，无需雅可比。',
      steps=['注意 sigma 点要覆盖 $\\theta$ 的周期；', '比较 UKF/EKF 在大摆幅下的误差；', '调整 $\\alpha,\\beta,\\kappa$ 观察稳定性。'],
      takeaway='强非线性 + 大不确定度时，UKF 的优势最明显。'),
]
EX_BY_CH = {}
for e in EXAMPLES:
    EX_BY_CH.setdefault(e['ch'], []).append(e)

CHARTS = {
 '卡尔曼滤波循环': dict(file='卡尔曼滤波循环', desc='预测—更新一步的完整流程'),
 '全书结构': dict(file='全书结构', desc='五部分与章节依赖'),
 '滤波器选型': dict(file='滤波器选型', desc='KF / EKF / UKF 怎么选'),
 '参数调优': dict(file='参数调优', desc='Q、R、P0 的手感与顺序'),
 '传感器融合架构': dict(file='传感器融合架构', desc='多传感器拼接与块对角 R'),
 'EKF与UKF对比': dict(file='EKF与UKF对比', desc='近似对象、计算量、调参'),
}
CH_CHART = {}
for n in list(range(1, 10)):
    CH_CHART[n] = ['卡尔曼滤波循环']
for n in range(10, 17):
    CH_CHART[n] = ['滤波器选型', 'EKF与UKF对比']
for n in range(17, 23):
    CH_CHART[n] = ['参数调优', '传感器融合架构']

def w(path, text):
    text = (text.replace('\x08', '\\b').replace('\t', '\\t').replace('\x0b', '\\v')
                .replace('\x0c', '\\f').replace('\x07', '\\a'))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w', encoding='utf-8') as f:
        f.write(text.rstrip() + '\n')

def pdf_link(page):
    return f'[[{PDF}#page={page}|📖 译版 p.{page}]]'

def ex_link(e):
    return f'[[例{e["n"]} {e["title"]}]]'

def chapter_note(c):
    n = c['n']
    is_ch = isinstance(n, int)
    label = f'第 {n} 章' if is_ch else f'附录 {n}'
    tags = ['kalman/章节', f'kalman/第{n:02d}章' if is_ch else 'kalman/附录', f'kalman/部分{PART_CN[c["part"]]}']
    L = ['---', f'chapter: {n}', f'part: {c["part"]}', f'title: {c["title"]}',
         'status: 未开始', f'pdf_page: {c["page"]}', f'tags: [{", ".join(tags)}]', '---', '',
         f'# {label}　{c["title"]}', '', '> [!abstract] 一句话', f'> {c["oneline"]}', '',
         f'{pdf_link(c["page"])}　·　[[00 首页]]　·　[[02 学习路线]]', '']
    body = BODIES.get(n, '')
    if body:
        L += [body.strip(), '']
    exs = EX_BY_CH.get(n, [])
    if exs:
        L += ['## 本章例题', '']
        L += [f'- {ex_link(e)} — {e["scene"]}' for e in exs]
        L += ['']
    L += ['## 关联概念', '', ' · '.join(f'[[{x}]]' for x in c['concepts']), '']
    chs = CH_CHART.get(n)
    if chs:
        L += ['## 相关图表', '', ' · '.join(f'[[{x}]]' for x in chs), '']
    L += ['## 我的补充', '', '> 手写推导、代码片段、和上面不同的理解，都写在这里。', '',
          '- ', '', '## 自测', '']
    L += [f'- [ ] {q}' for q in c['q']]
    L += ['', '## 导航', '', nav(n), '']
    return '\n'.join(L)

def nav(n):
    idx = [c['n'] for c in V.ALL].index(n)
    bits = []
    if idx > 0:
        p = V.ALL[idx - 1]
        bits.append(f'← [[{p["slug"]}|{("第 %s 章 " % p["n"]) if isinstance(p["n"], int) else ("附录 %s " % p["n"])}{p["title"]}]]')
    if idx < len(V.ALL) - 1:
        q = V.ALL[idx + 1]
        bits.append(f'[[{q["slug"]}|{("第 %s 章 " % q["n"]) if isinstance(q["n"], int) else ("附录 %s " % q["n"])}{q["title"]}]] →')
    return ' ｜ '.join(bits)

def concept_note(name, d):
    where = [c for c in V.ALL if name in c['concepts']]
    L = ['---', f'title: {name}', f'english: {d["en"]}', 'tags: [kalman/概念]', '---', '',
         f'# {name}', '', '> [!definition] 定义', f'> {d["definition"]}', '']
    if d['formula']:
        L += ['## 公式', '', d['formula'], '']
    L += ['## 直觉', '', d['intuition'], '', '## 常见误区', '', '> [!warning] 注意', f'> {d["pitfall"]}', '',
          '## 相关', '', ' · '.join(f'[[{x}]]' for x in d['rel']), '',
          '## 出现章节', '', ' · '.join(f'[[{c["slug"]}|{c["n"]}]]' for c in where) if where else '—', '']
    return '\n'.join(L)

def example_note(e):
    L = ['---', f'example: {e["n"]}', f'chapter: {e["ch"]}', f'title: {e["title"]}',
         f'pdf_page: {e["page"]}', 'tags: [kalman/例题]', '---', '',
         f'# 例{e["n"]}　{e["title"]}', '', '> [!info] 场景', f'> {e["scene"]}', '',
         f'{pdf_link(e["page"])}　·　[[{V.SLUG[e["ch"]]}]]　·　[[00 首页]]', '',
         '## 模型', '', e['model'], '', '## 关键步骤', '']
    L += [f'{i+1}. {s}' for i, s in enumerate(e['steps'])]
    L += ['', '## 结论 / 启示', '', e['takeaway'], '',
          '## 相关', '', f'[[{V.SLUG[e["ch"]]}]] · ' + ' · '.join(f'[[{x}]]' for x in
          next(c for c in V.ALL if c['n'] == e['ch'])['concepts']), '']
    return '\n'.join(L)

def home():
    L = ['---', 'title: 卡尔曼滤波 · 总览', 'tags: [kalman/MOC]', '---', '',
         '# 卡尔曼滤波 · 学习库', '',
         '> [!important] 操作约定',
         '> 每次改动这个库之前，先读 [[操作前必读]] 与 [[操作日志]] 的第一条；改完把操作追加到日志。', '',
         '> 主线：《Kalman Filter from the Ground Up》中文译版（436 页）  ',
         '> 原稿：[[01 我的原始笔记]]　·　路线：[[02 学习路线]]　·　手册：[[操作前必读]]', '',
         '## 从这里开始', '',
         '- 新手：[[第01章 预测的必要性]] → [[第02章 必备背景知识 I]] → [[第03章 α-β-γ 滤波器]]',
         '- 只想背公式：[[第08章 卡尔曼滤波器方程推导]] + [[卡尔曼增益]] + [[预测与更新]]',
         '- 要上非线性：[[第13章 扩展卡尔曼滤波器-EKF]] → [[第14章 无迹卡尔曼滤波器-UKF]]',
         '- 工程落地：[[第17章 传感器融合]] → [[第22章 卡尔曼滤波器开发流程]]', '',
         '## 全书结构', '', '```mermaid', 'flowchart LR',
         '  A["I 入门<br/>1-5 章"] --> B["II 多变量<br/>6-9 章"]',
         '  B --> C["III 非线性<br/>10-16 章"]',
         '  C --> D["IV 实践<br/>17-22 章"]',
         '  D --> E["V 附录<br/>A-H"]', '```', '',
         '更完整的图见 [[全书结构]]，白板见 [[全书地图.canvas]]。', '',
         '## 章节', '']
    for part in ['I', 'II', 'III', 'IV']:
        L += [f'### {part}　{PART_NAME[part]}', '']
        for c in [x for x in V.CH if x['part'] == part]:
            L.append(f'- [[{c["slug"]}|第 {c["n"]:02d} 章 {c["title"]}]] — {c["oneline"]}')
        L.append('')
    L += ['### V　附录', '']
    for c in V.APX:
        L.append(f'- [[{c["slug"]}|附录 {c["n"]} {c["title"]}]] — {c["oneline"]}')
    L += ['', '## 例题', '']
    L.append(' · '.join(ex_link(e) for e in EXAMPLES))
    L += ['', '## 概念', '']
    L.append(' · '.join(f'[[{k}]]' for k in V.CONCEPT_ORDER))
    L += ['', '## 图表', '']
    L.append(' · '.join(f'[[{k}]]' for k in CHARTS))
    L += ['', '## 资源与手册', '',
          '- [[外部资源]]：官网、GitHub、知乎、交互演示',
          '- [[学习记录]]：Obsidian 操作学习（来源 + 结论）',
          '- [[操作前必读]]：每次动手前先读',
          '- [[操作日志]]：每次操作后追加', '']
    return '\n'.join(L)

def route():
    return '''---
title: 学习路线
tags: [kalman/路线]
---

# 学习路线（6 周）

| 周 | 章节 | 产出 |
| --- | --- | --- |
| 1 | [[第01章 预测的必要性]] · [[第02章 必备背景知识 I]] | 用一句话解释“为什么需要预测” |
| 2 | [[第03章 α-β-γ 滤波器]] · [[第04章 一维卡尔曼滤波器]] · [[第05章 引入过程噪声]] | 手推 $K=P^-/(P^-+R)$，做一遍 [[例5 估计建筑物的高度]] |
| 3 | [[第07章 必备背景知识 II]] · [[第08章 卡尔曼滤波器方程推导]] · [[第09章 多变量卡尔曼滤波器示例]] | 默写矩阵五方程 |
| 4 | [[第11章 必备背景知识 III]] · [[第12章 非线性问题]] · [[第13章 扩展卡尔曼滤波器-EKF]] | 写出雷达的雅可比 |
| 5 | [[第14章 无迹卡尔曼滤波器-UKF]] · [[第15章 非线性滤波器比较]] · [[第16章 结论]] | 同数据跑 EKF vs UKF |
| 6 | [[第17章 传感器融合]] → [[第22章 卡尔曼滤波器开发流程]] | 四模块仿真 |

## 每周复盘
1. 哪个公式合上书推不出来？
2. 哪个参数（Q/R/P0）还在靠猜？
3. 哪个“以为懂了”的点？记到对应章节的「还没懂的问题」。
'''

def external_res():
    L = ['---', 'title: 外部资源', 'tags: [kalman/资源]', '---', '',
         '# 外部资源', '', f'> 共 {len(V.RES)} 条；★ 为优先。', '']
    for cat in ['官方', 'GitHub', '知乎', '博客', '交互']:
        L += [f'## {cat}', '']
        for r in V.RES:
            if r[2] != cat:
                continue
            star = '★ ' if r[0] in ('r1', 'r4', 'r7', 'r12', 'r15', 'r20', 'r24') else ''
            L.append(f'- {star}[{r[1]}]({r[3]}) — {r[4]}（{r[6]}）')
        L.append('')
    return '\n'.join(L)

def chart_cycle():
    return '''---
title: 卡尔曼滤波循环
tags: [kalman/图表]
---

# 卡尔曼滤波循环

```mermaid
flowchart TD
  S["上一拍：x̂, P"] --> P1["预测<br/>x̂⁻ = F x̂ + B u<br/>P⁻ = F P Fᵀ + Q"]
  P1 --> Z["拿到测量 z"]
  Z --> Y["新息<br/>y = z − H x̂⁻"]
  Y --> K["增益<br/>K = P⁻Hᵀ(HP⁻Hᵀ+R)⁻¹"]
  K --> U["更新<br/>x̂ = x̂⁻ + K y<br/>P = (I−KH)P⁻"]
  U --> S
```

## 读图要点

- 预测让 $P$ 变大（加 $Q$），更新让 $P$ 变小（乘 $I-KH$）。
- 只有测量到来时才走“新息→增益→更新”；测量缺失时只走预测。
- 一维时把矩阵换成标量：$K=P^-/(P^-+R)$，其余结构一样。

## 相关

[[第04章 一维卡尔曼滤波器]] · [[第08章 卡尔曼滤波器方程推导]] · [[预测与更新]]
'''

def chart_structure():
    L = ['---', 'title: 全书结构', 'tags: [kalman/图表]', '---', '',
         '# 全书结构', '', '```mermaid', 'flowchart TB']
    L += ['  subgraph P1["I 入门（1–5）"]',
          '    C1["1 预测"] --> C2["2 背景 I"] --> C3["3 α-β-γ"] --> C4["4 一维 KF"] --> C5["5 过程噪声"]',
          '  end',
          '  subgraph P2["II 多变量（6–9）"]',
          '    C6["6 前言"] --> C7["7 背景 II"] --> C8["8 方程推导"] --> C9["9 多变量示例"]',
          '  end',
          '  subgraph P3["III 非线性（10–16）"]',
          '    C10["10 前言"] --> C11["11 背景 III"] --> C12["12 非线性问题"] --> C13["13 EKF"] --> C14["14 UKF"] --> C15["15 比较"] --> C16["16 结论"]',
          '  end',
          '  subgraph P4["IV 实践（17–22）"]',
          '    C17["17 融合"] --> C18["18 R 变化"] --> C19["19 缺失"] --> C20["20 离群值"] --> C21["21 初始化"] --> C22["22 开发流程"]',
          '  end',
          '  C5 --> C6', '  C9 --> C10', '  C16 --> C17', '  C11 --> C13', '  C13 --> C14', '']
    L += ['```', '', '## 怎么读这张图', '',
          '- 主线：1→5 建立一维直觉，6→9 换成矩阵，10→16 处理非线性，17→22 落地。',
          '- 虚线式依赖：11（雅可比/泰勒）是 13（EKF）的前置；[[第14章 无迹卡尔曼滤波器-UKF]] 可以跳过 11 直接读。',
          '- 附录按需查：[[附录C 线性动态系统建模]] 配合第 8 章，[[附录F 统计线性回归]] 配合 UKF。', '',
          '## 相关', '', '[[00 首页]] · [[卡尔曼滤波循环]] · [[滤波器选型]]', '']
    return '\n'.join(L)

def chart_select():
    return '''---
title: 滤波器选型
tags: [kalman/图表]
---

# 滤波器选型：KF / EKF / UKF

```mermaid
flowchart TD
  A["模型和测量是线性的吗？"] -->|是| B["用 KF<br/>（矩阵形式）"]
  A -->|否| C["非线性强吗？"]
  C -->|弱 / 工作点附近| D["EKF<br/>求雅可比，一阶线性化"]
  C -->|强 / 大不确定度| E["UKF<br/>sigma 点，不需求导"]
  E --> F["状态维数很高 / 多峰？"]
  F -->|是| G["粒子滤波 / 因子图"]
  F -->|否| E
  B --> H["先跑通一维，再上矩阵"]
  D --> I["检查 P 是否正定、是否发散"]
  E --> J["调 α、β、κ，检查 sigma 点覆盖"]
```

## 一句话判断

- 能写成 $z=Hx+v$、$x_{k+1}=Fx+Bu$ → KF；
- 只能写成 $z=h(x)$、$x_{k+1}=f(x)$，但工作点附近近似线性 → EKF；
- 非线性强、雅可比难求、或 EKF 发散 → UKF。

## 代价

| | KF | EKF | UKF |
| --- | --- | --- | --- |
| 求导 | 不需要 | 需要 | 不需要 |
| 计算量 | 最小 | 小 | 约 $2n+1$ 次函数调用 |
| 强非线性 | 不适用 | 易发散 | 较稳 |

## 相关

[[第13章 扩展卡尔曼滤波器-EKF]] · [[第14章 无迹卡尔曼滤波器-UKF]] · [[EKF与UKF对比]]
'''

def chart_tuning():
    return '''---
title: 参数调优
tags: [kalman/图表]
---

# 参数调优：Q、R、P0

```mermaid
flowchart LR
  A["先定 R<br/>查手册 / 标定"] --> B["再调 Q<br/>看新息是否白"]
  B --> C["最后 P0<br/>宁大勿小"]
  C --> D["用 RMSE / NEES 验证"]
  D -->|"新息有偏"| B
  D -->|"过度自信"| A
```

## 手感表

| 参数 | 调大 | 调小 |
| --- | --- | --- |
| $Q$ | 更信测量，跟手、抖 | 更信模型，平滑、滞后 |
| $R$ | 更信预测，平滑、迟钝 | 更信测量，跟手、噪声大 |
| $P_0$ | 初期更信测量，收敛快 | 初期更信模型，可能拒绝测量 |

## 三个经验

1. $R$ 用“实际噪声”而不是“理论精度”；距离远、环境差时要变大。
2. $Q$ 与采样周期有关：$\Delta t$ 越大，$Q$ 应越大。
3. 调参一次只动一个；每次记录 RMSE，别凭感觉。

## 相关

[[第05章 引入过程噪声]] · [[第18章 变化的测量误差]] · [[第21章 卡尔曼滤波器初始化]]
'''

def chart_fusion():
    return '''---
title: 传感器融合架构
tags: [kalman/图表]
---

# 传感器融合架构

```mermaid
flowchart LR
  S1["雷达<br/>z₁, H₁, R₁"] --> M["测量拼接<br/>z=[z₁;z₂]<br/>H=[H₁;H₂]<br/>R=blkdiag(R₁,R₂)"]
  S2["GPS<br/>z₂, H₂, R₂"] --> M
  S3["IMU<br/>u（控制量）"] --> P["预测"]
  M --> U["更新"]
  P --> U
  U --> O["x̂, P"]
  O --> P
```

## 要点

- 融合的本质是“信息量相加”：$P^{-1}=P_1^{-1}+P_2^{-1}$。
- 传感器之间相关时，$R$ 不能写成块对角，需要完整互协方差。
- 工程上最难的是**时间同步**与**坐标系统一**，不是公式。

## 相关

[[第17章 传感器融合]] · [[测量噪声 R]] · [[第22章 卡尔曼滤波器开发流程]]
'''

def chart_ekf_ukf():
    return '''---
title: EKF与UKF对比
tags: [kalman/图表]
---

# EKF 与 UKF 对比

| 维度 | EKF | UKF |
| --- | --- | --- |
| 近似对象 | 近似函数（一阶泰勒） | 近似分布（sigma 点） |
| 是否求雅可比 | 要 | 不要 |
| 计算量 | 小 | 约 $2n+1$ 次函数调用 |
| 强非线性 | 易发散 | 通常更稳 |
| 调参 | 少 | $\\alpha,\\beta,\\kappa$ |
| 典型失败 | 初值差、$P$ 非正定 | sigma 点越界、权重为负 |

```mermaid
flowchart LR
  X["x̂, P"] --> E["EKF：线性化 f/h"]
  X --> U["UKF：生成 2n+1 个 sigma 点"]
  E --> R1["五方程"]
  U --> R2["加权重构 → 五方程"]
```

## 选择建议

- 有现成雅可比、算力紧 → EKF；
- 雅可比难推、非线性强、EKF 发过散 → UKF；
- 多峰/强遮挡 → 粒子滤波。

## 相关

[[第13章 扩展卡尔曼滤波器-EKF]] · [[第14章 无迹卡尔曼滤波器-UKF]] · [[滤波器选型]]
'''

def tpl_chapter():
    return '''---
chapter: 
part: 
title: 
status: 未开始
pdf_page: 
tags: [kalman/章节]
---

# 第 XX 章　标题

> [!abstract] 一句话
> 

[[卡尔曼滤波器-中文译版.pdf#page=1|📖 译版]]　·　[[00 首页]]

## 核心公式


## 知识点
- 

## 本章例题
- 

## 关联概念
- 

## 我的笔记
### 一句话结论
> 

### 推导 / 图示
> 

### 数值例子
> 

### 还没懂的问题
- [ ] 

## 自测
- [ ] 

## 导航
'''

def tpl_concept():
    return '''---
title: 
english: 
tags: [kalman/概念]
---

# 概念名

> [!definition] 定义
> 

## 公式


## 直觉


## 常见误区
> [!warning]
> 

## 相关
- 

## 出现章节
- 
'''

def canvas():
    nodes, edges = [], []
    cols = {'I': 0, 'II': 760, 'III': 1520, 'IV': 2280, 'V': 3040}
    row = {'I': 0, 'II': 0, 'III': 0, 'IV': 0, 'V': 0}
    ids = {}
    nodes.append(dict(id='title', type='text', x=-40, y=-320, width=620, height=200,
                      text='# 卡尔曼滤波 · 全书地图\n\n按部分从左到右；连线是学习顺序。\n点卡片直接打开对应章节。',
                      color='5'))
    for c in V.ALL:
        part = c['part']
        nid = f'n{c["n"]}'
        ids[c['n']] = nid
        nodes.append(dict(id=nid, type='file', file=f'Kalman Filter/03 章节/{c["slug"]}.md',
                          x=cols[part], y=row[part], width=420, height=190))
        row[part] += 240
    for part in ['I', 'II', 'III', 'IV', 'V']:
        label = {'I': 'I 入门（1–5 章）', 'II': 'II 多变量（6–9 章）',
                 'III': 'III 非线性（10–16 章）', 'IV': 'IV 实践（17–22 章）',
                 'V': 'V 附录（A–H）'}[part]
        nodes.append(dict(id=f'part_{part}', type='text', x=cols[part], y=-110,
                          width=420, height=70, text=f'## {label}', color='4'))
    order = [c['n'] for c in V.ALL]
    for a, b in zip(order, order[1:]):
        pa, pb = next(c['part'] for c in V.ALL if c['n'] == a), next(c['part'] for c in V.ALL if c['n'] == b)
        edges.append(dict(id=f'e{a}_{b}', fromNode=ids[a], fromSide='bottom' if pa == pb else 'right',
                          toNode=ids[b], toSide='top' if pa == pb else 'left'))
    return json.dumps(dict(nodes=nodes, edges=edges), ensure_ascii=False, indent=1)

def main():
    base = TARGET
    w(os.path.join(base, '00 首页.md'), home())
    w(os.path.join(base, '02 学习路线.md'), route())
    for c in V.ALL:
        w(os.path.join(base, '03 章节', c['slug'] + '.md'), chapter_note(c))
    for name in V.CONCEPT_ORDER:
        w(os.path.join(base, '04 概念', name + '.md'), concept_note(name, V.CONCEPTS[name]))
    for e in EXAMPLES:
        w(os.path.join(base, '05 例题', f'例{e["n"]} {e["title"]}.md'), example_note(e))
    charts = {'卡尔曼滤波循环': chart_cycle(), '全书结构': chart_structure(),
              '滤波器选型': chart_select(), '参数调优': chart_tuning(),
              '传感器融合架构': chart_fusion(), 'EKF与UKF对比': chart_ekf_ukf()}
    for k, txt in charts.items():
        w(os.path.join(base, '06 图表', k + '.md'), txt)
    w(os.path.join(base, '07 资源', '外部资源.md'), external_res())
    w(os.path.join(base, '99 模板', '章节模板.md'), tpl_chapter())
    w(os.path.join(base, '99 模板', '概念模板.md'), tpl_concept())
    w(os.path.join(base, '全书地图.canvas'), canvas())
    print('chapters', len(V.ALL), 'concepts', len(V.CONCEPT_ORDER), 'examples', len(EXAMPLES))

if __name__ == '__main__':
    main()
