#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Generate an Obsidian vault for studying Kalman Filter from the Ground Up."""
import os, json, re

ROOT = os.path.dirname(os.path.abspath(__file__))
CH_DIR = os.path.join(ROOT, '03 章节')
CO_DIR = os.path.join(ROOT, '04 概念')
TP_DIR = os.path.join(ROOT, '05 模板')
PDF = '卡尔曼滤波器-中文译版.pdf'

def w(path, text):
    # restore LaTeX escapes that Python interpreted as control chars
    text = (text.replace('\x08', '\\b').replace('\t', '\\t').replace('\x0b', '\\v')
                .replace('\x0c', '\\f').replace('\x07', '\\a'))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w', encoding='utf-8') as f:
        f.write(text.rstrip() + '\n')

# ------------------------------------------------------------------ resources
RES = [
 ('r1','kalmanfilter.net 官方教程站','官方','https://kalmanfilter.net','作者原版在线教程，Part 1 免费，含数值例子与交互图。读译版卡住时回来看原图。','官网 · 免费',
  '当书里的插图看不清、或想看作者原始交互示例时。'),
 ('r2','原书样章 PDF（官方）','官方','http://www.kalmanfilter.net/KF%20book%20sample.pdf','官方样章，可核对英文原句与公式编号，对照译版使用。','样章 · PDF',
  '对某个译名不放心、想回查英文原句时。'),
 ('r3','MathWorks 书目页（第 3 版）','官方','https://de.mathworks.com/academia/books/kalman-filter-from-the-ground-up-becker.html','书籍信息页：目录、作者简介、版本说明。','书目',
  '想确认版本差异或引用信息时。'),
 ('r4','rlabbe / Kalman-and-Bayesian-Filters-in-Python','GitHub','https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python','公认最好的免费交互教材（Jupyter），从高斯讲到 UKF、粒子滤波。','交互教材 · 进阶',
  '第 7、11、13、14 章想换一种讲法时，直接跑它的 notebook。'),
 ('r5','kangyuru / 中文翻译版','GitHub','https://github.com/kangyuru/Kalman-and-Bayesian-Filters-in-Python','rlabbe 教材的中文翻译，术语与本书接近。','中文 · 翻译',
  '读英文 notebook 吃力时。'),
 ('r6','HITHUghy / 中文翻译（另一版）','GitHub','https://github.com/HITHUghy/Kalman-and-Bayesian-Filters-in-Python-chinese','另一份中文翻译，仍在更新，可与 kangyuru 版互校。','中文 · 翻译',
  '两版译名不一致时，以本书术语表为准。'),
 ('r7','KF_notes：从零开始的中文笔记（镜像）','GitHub','https://raw.gitcode.com/firestrongarch/KF_notes/raw/main/doc/01_kf_notation_basics.md','只用中学代数 + 一次求导推完一维 KF，再升级到矩阵；风格与本书第 4、8 章互补。','中文笔记 · 一维推导',
  '第 4 章“为什么 K = P⁻/(P⁻+R)”没感觉时，看它的求导过程。'),
 ('r8','mfkiwl / Navigation-Learning：Kalman 滤波课程笔记','GitHub','https://github.com/mfkiwl/Navigation-Learning/tree/main/%E8%AF%BE%E7%A8%8B%E5%AD%A6%E4%B9%A0%EF%BC%9AKalman%E6%BB%A4%E6%B3%A2','导航方向研究生课程笔记，含 EKF/UKF 推导与作业。','课程笔记 · 导航',
  '第 13、14、17 章之后想系统补导航背景时。'),
 ('r9','zhoujiakai / openpaper：卡尔曼滤波器资料夹','GitHub','https://github.com/zhoujiakai/openpaper/tree/main/processing/ctrl-%E5%8D%A1%E5%B0%94%E6%9B%BC%E6%BB%A4%E6%B3%A2%E5%99%A8','中文资料合集（讲义、推导、代码索引），可当“下一步读什么”的目录。','资料合集',
  '想扩展阅读但不知道从哪找时。'),
 ('r10','IremOztimur / AI4Robotics','GitHub','https://github.com/IremOztimur/AI4Robotics','机器人方向 KF/EKF/SLAM 实现，带交互可视化。','机器人 · 代码',
  '第 9、17、20 章想把公式落到“小车定位”时。'),
 ('r11','LC-Linkous / kalman_filter（UI 示例）','GitHub','https://github.com/LC-Linkous/kalman_filter','带界面的最小 KF 示例，适合改参数观察 K、P 变化。','最小示例 · 调参',
  '第 4、5 章做数值实验时。'),
 ('r12','卡尔曼滤波器详解——从零开始（1）','知乎','https://zhuanlan.zhihu.com/p/166342719','中文长文系列，从“为什么需要滤波”讲到一维推导，符号与本书接近。','中文 · 系列',
  '第 1–4 章同步读，练中文表达。'),
 ('r13','从零学卡尔曼滤波（1）：为什么要滤波？','知乎','https://zhuanlan.zhihu.com/p/2104006878648857899','用“两个不准的秤”建立融合直觉，对应本书例 1 称金条。','直觉 · 入门',
  '第 1、3 章前热身。'),
 ('r14','从零学卡尔曼滤波（5）：极大后验视角','知乎','https://zhuanlan.zhihu.com/p/2104012256635794544','从 MAP 角度重新解释增益，把“最小方差”和“最大后验”接起来。','MAP · 进阶',
  '第 8 章推导完之后。'),
 ('r15','彻底搞懂卡尔曼滤波：预测和测量都不准，为什么融合更准？','知乎','https://zhuanlan.zhihu.com/p/2091643639852175811','用一个问题贯穿全文，把“两个不确定度相除”讲得很直观。','直觉 · 自测',
  '第 4 章学完自测：能否 3 句话讲清。'),
 ('r16','卡尔曼滤波粗浅理解','知乎','https://zhuanlan.zhihu.com/p/2101771190717125479','短文，重点是协方差椭圆与置信区间的几何解释。','几何 · 协方差',
  '第 7 章配图理解。'),
 ('r17','【夯实基础】卡尔曼滤波','知乎','https://zhuanlan.zhihu.com/p/429383120','偏工程实现的中文总结：公式、流程、参数整定。','工程 · 实现',
  '第 17–22 章实践部分。'),
 ('r18','用“代价函数”彻底讲透线性卡尔曼滤波','知乎','https://zhuanlan.zhihu.com/p/2078232255449847545','把 KF 写成最小二乘/代价函数问题，与附录 F 是一条线。','最小二乘 · 代价函数',
  '第 8 章 + 附录 F 一起看。'),
 ('r19','怎样才叫真正理解卡尔曼滤波？（问答）','知乎','https://www.zhihu.com/question/47559783/answer/2106320068237846204','高赞问答，适合检验自己是否只会套公式。','问答 · 检验',
  '第 16 章总结时读。'),
 ('r20','CSDN：线性 / 扩展 / 无迹卡尔曼滤波完整总结','博客','https://blog.csdn.net/payphone15423/article/details/134738414','覆盖 KF→EKF→UKF 的中文总结，公式齐全，可当速查表。','EKF · UKF · 速查',
  '第 13–15 章复习。'),
 ('r21','华为云：卡尔曼滤波器 1——递归算法（笔记 + 代码）','博客','https://bbs.huaweicloud.com/blogs/detail/297253','把“为什么不用保存全部历史测量”讲清楚。','递归 · 代码',
  '第 3、4 章。'),
 ('r22','阿里云：卡尔曼滤波详细推导','博客','https://developer.aliyun.com/article/1141625','从期望、方差推到矩阵形式，步骤完整。','推导 · 矩阵',
  '第 7、8 章卡住时逐行对照。'),
 ('r23','公众号：发现了宝藏 kalman filter 学习网站','博客','https://mp.weixin.qq.com/s/QGmX4ygxqpVXjpkl40MBiA','介绍 kalmanfilter.net 的使用路径与免费章节。','导航',
  '刚开始时。'),
 ('r24','NovaSolver：卡尔曼滤波器模拟器','交互','https://novasolver.jp/zh/tools/kalman-filter.html','网页可视化：拖动过程噪声/测量噪声，实时看估计与置信区间。','可视化 · 调参',
  '第 5 章“过程噪声”最直观。'),
 ('r25','西安交大：非线性系统滤波算法（课程页）','交互','http://jpkc.xjtu.edu.cn/info/4818/1273.htm','高校课程资源，EKF/UKF/粒子滤波讲义线索。','课程 · 非线性',
  '第 12–14 章之后系统补课。'),
 ('r26','知乎话题：卡尔曼滤波（持续更新）','交互','https://www.zhihu.com/topic/20016366/hot','话题页，按热度浏览最新中文讨论。','社区 · 讨论',
  '遇到具体实现问题时搜索。'),
]
RMAP = {r[0]: r for r in RES}

# ------------------------------------------------------------------ concepts
CONCEPTS = {
 '状态与状态向量': dict(
   en='State / State Vector',
   definition='描述系统“此刻到底怎样”的最少一组变量。一维时是一个数（如重量、位置），多维时是列向量（如位置、速度、加速度）。',
   formula=r'$$\mathbf{x} = \begin{bmatrix} x \\ \dot{x} \\ \ddot{x} \end{bmatrix}$$',
   intuition='状态是“因”，测量是“果”。滤波器估计的是状态，不是测量。',
   pitfall='把测量量当状态：雷达测的是距离，但状态里可能还有速度、加速度。',
   rel=['卡尔曼滤波','预测与更新','观测矩阵 H']),
 '估计与预测': dict(
   en='Estimate / Prediction',
   definition='估计是用带噪声的测量推断不可见状态；预测是用动态模型把上一时刻的估计外推到下一时刻。',
   formula=r'$$\hat{x}_{n,n}\ \text{（更新后）} \qquad \hat{x}_{n+1,n}\ \text{（预测）}$$',
   intuition='预测负责“往前走一步”，更新负责“被测量拉回来”。',
   pitfall='混淆下标：$\hat{x}_{n+1,n}$ 是“用 n 时刻信息预测 n+1”，不是“n+1 时刻的测量”。',
   rel=['预测与更新','卡尔曼滤波','状态转移矩阵 F']),
 '预测与更新': dict(
   en='Predict / Update Cycle',
   definition='卡尔曼滤波的每一拍固定两步：先按模型预测（先验），再用测量修正（后验）。',
   formula=r'$$\hat{x}^{-}=F\hat{x}+Bu,\quad P^{-}=FPF^{\top}+Q$$' + '\n\n' + r'$$K=P^{-}H^{\top}(HP^{-}H^{\top}+R)^{-1}$$' + '\n\n' + r'$$\hat{x}=\hat{x}^{-}+K(z-H\hat{x}^{-}),\quad P=(I-KH)P^{-}$$',
   intuition='预测让不确定度变大（Q 进来），更新让它变小（测量进来）。',
   pitfall='只写更新不写预测，或把 Q、R 混用。',
   rel=['卡尔曼滤波','卡尔曼增益','新息','过程噪声 Q','测量噪声 R']),
 '卡尔曼滤波': dict(
   en='Kalman Filter',
   definition='在线性高斯假设下，用“预测 + 测量”递推估计状态的最优（最小方差）滤波器。只需维护均值 $\hat{x}$ 与协方差 $P$。',
   formula=r'$$\hat{x}_k = \hat{x}_k^{-} + K_k\left(z_k - H_k\hat{x}_k^{-}\right)$$',
   intuition='两个不确定的信息源，按“谁更准”加权平均。',
   pitfall='以为它需要保存全部历史测量；实际上它是递归的，只需上一拍的 $\hat{x},P$。',
   rel=['预测与更新','卡尔曼增益','高斯分布','协方差矩阵']),
 '卡尔曼增益': dict(
   en='Kalman Gain',
   definition='决定“信预测还是信测量”的权重。预测越不确定（P⁻ 大）越信测量；测量越不准（R 大）越信预测。',
   formula=r'$$K=\frac{P^{-}}{P^{-}+R}\quad\text{（一维）}\qquad K=P^{-}H^{\top}\left(HP^{-}H^{\top}+R\right)^{-1}\quad\text{（多维）}$$',
   intuition='$K$ = 预测不确定度 / 总不确定度。',
   pitfall='把 $K$ 当成常数；它每一拍都随 $P$ 变化。',
   rel=['卡尔曼滤波','新息','协方差矩阵']),
 '新息': dict(
   en='Innovation / Residual',
   definition='测量值与预测测量值之差，代表“这一拍的信息量/意外程度”。',
   formula=r'$$y_k = z_k - H\hat{x}_k^{-}$$',
   intuition='如果新息很小，说明模型预测得准，几乎不用修正。',
   pitfall='把新息与测量噪声混淆：新息里同时含模型误差与测量噪声。',
   rel=['卡尔曼增益','预测与更新']),
 '过程噪声 Q': dict(
   en='Process Noise Covariance',
   definition='模型不完美（风、摩擦、未建模动态）带来的不确定度，每一拍叠加进协方差。',
   formula=r'$$P^{-}=FPF^{\top}+Q$$',
   intuition='$Q$ 越大，滤波器越“不信任模型”，会更紧跟测量。',
   pitfall='把 $Q$ 设得过大导致抖动，或过小导致滞后/发散。',
   rel=['预测与更新','测量噪声 R']),
 '测量噪声 R': dict(
   en='Measurement Noise Covariance',
   definition='传感器自身的噪声方差（或协方差矩阵），通常来自数据手册或标定。',
   formula=r'$$R=\sigma^2 \quad\text{或}\quad R=\operatorname{diag}(\sigma_1^2,\dots)$$',
   intuition='$R$ 越大，增益越小，滤波越平滑但越迟钝。',
   pitfall='用“理论精度”代替实际噪声；实际常受环境影响。',
   rel=['卡尔曼增益','过程噪声 Q']),
 '状态转移矩阵 F': dict(
   en='State Transition Matrix',
   definition='把状态从上一时刻线性外推到下一时刻的矩阵，由物理模型决定。',
   formula=r'$$\hat{x}_{n+1,n}=F\hat{x}_{n,n}+Bu_n$$',
   intuition='匀速模型里 $F$ 就是“位置 += 速度×Δt”。',
   pitfall='忘记离散化：连续模型要先转成 $F$（矩阵指数）。',
   rel=['预测与更新','观测矩阵 H']),
 '观测矩阵 H': dict(
   en='Observation / Measurement Matrix',
   definition='把状态空间映射到测量空间的矩阵：传感器只能看到状态的一部分。',
   formula=r'$$z=Hx+v$$',
   intuition='$H$ 是“选择器”：只测位置时，它把速度分量丢掉。',
   pitfall='$H$ 与 $F$ 维度不匹配；或忘记 $H$ 在 EKF 中要线性化。',
   rel=['状态与状态向量','预测与更新']),
 '协方差矩阵': dict(
   en='Covariance Matrix',
   definition='对角线是各分量方差，非对角线是分量间的相关性；描述估计的“胖瘦与倾斜”。',
   formula=r'$$P=\begin{bmatrix}\sigma_x^2 & \sigma_{xy}\\ \sigma_{xy} & \sigma_y^2\end{bmatrix}$$',
   intuition='协方差椭圆越扁，说明某个方向已经估得很准。',
   pitfall='忽略非对角线，导致两个相关状态被独立处理。',
   rel=['高斯分布','置信区间与椭圆']),
 '高斯分布': dict(
   en='Normal / Gaussian Distribution',
   definition='由均值与协方差完全确定的分布；卡尔曼滤波假设所有不确定度都是高斯的。',
   formula=r'$$\mathcal{N}(x;\mu,\sigma^2)=\frac{1}{\sqrt{2\pi\sigma^2}}e^{-\frac{(x-\mu)^2}{2\sigma^2}}$$',
   intuition='高斯进、高斯出——这是 KF 只需两个量就能递推的根本原因。',
   pitfall='强非线性 + 大不确定度时，高斯假设失效（需要 EKF/UKF/粒子滤波）。',
   rel=['协方差矩阵','扩展卡尔曼滤波 EKF','无迹卡尔曼滤波 UKF']),
 '置信区间与椭圆': dict(
   en='Confidence Interval / Ellipse',
   definition='用标准差倍数描述“真值落在多大范围”。一维是区间，二维是椭圆。',
   formula=r'$$1\sigma\approx68\%,\quad 2\sigma\approx95\%,\quad 3\sigma\approx99.7\%$$',
   intuition='滤波器输出的 $P$ 直接决定这个范围；图上的椭圆就是 $P$ 的形状。',
   pitfall='把 $1\sigma$ 当 95%；或忘记多维要用卡方分位数。',
   rel=['高斯分布','协方差矩阵']),
 'α-β-γ 滤波器': dict(
   en='Alpha-Beta-Gamma Filter',
   definition='卡尔曼滤波的“定增益”简化版：用固定 α、β、γ 修正位置、速度、加速度。',
   formula=r'$$\hat{x}=\hat{x}^{-}+\alpha(z-\hat{x}^{-}),\quad \hat{v}=\hat{v}^{-}+\frac{\beta}{\Delta t}(z-\hat{x}^{-})$$',
   intuition='把卡尔曼增益手调成常数，计算量小、易实现。',
   pitfall='增益不随不确定度自适应，噪声变化时性能差。',
   rel=['卡尔曼增益','卡尔曼滤波']),
 '扩展卡尔曼滤波 EKF': dict(
   en='Extended Kalman Filter',
   definition='用一阶泰勒展开把非线性模型局部线性化，再用 KF 公式；用雅可比矩阵代替 F、H。',
   formula=r'$$F_n=\left.\frac{\partial f}{\partial x}\right|_{\hat{x}_{n,n}},\qquad H_n=\left.\frac{\partial h}{\partial x}\right|_{\hat{x}_{n+1,n}}$$',
   intuition='在估计点附近“假装系统是线性的”。',
   pitfall='强非线性或初值差时线性化误差大，可能发散。',
   rel=['雅可比矩阵','无迹卡尔曼滤波 UKF','非线性问题']),
 '雅可比矩阵': dict(
   en='Jacobian Matrix',
   definition='多元向量函数的偏导数矩阵，EKF 用它做局部线性化。',
   formula=r'$$J_{ij}=\frac{\partial f_i}{\partial x_j}$$',
   intuition='多变量版的“斜率”。',
   pitfall='在错误的点上求导（应在当前估计处）。',
   rel=['扩展卡尔曼滤波 EKF','非线性问题']),
 '无迹变换与 sigma 点': dict(
   en='Unscented Transform / Sigma Points',
   definition='不线性化函数，而是选一组确定性采样点（sigma 点）穿过非线性函数，再加权重构均值和协方差。',
   formula=r'$$\chi^{(0)}=\hat{x},\quad \chi^{(i)}=\hat{x}\pm\left(\sqrt{(n+\lambda)P}\right)_i,\quad \hat{y}=\sum_i w_i^{(m)}g(\chi^{(i)})$$',
   intuition='“用一小组点代表整个分布”，比线性化更准。',
   pitfall='权重/尺度参数（α、β、κ）选不好会导致协方差非正定。',
   rel=['无迹卡尔曼滤波 UKF','高斯分布']),
 '无迹卡尔曼滤波 UKF': dict(
   en='Unscented Kalman Filter',
   definition='用无迹变换传播 sigma 点，避免求雅可比；精度通常高于 EKF，代价是计算量更大。',
   formula=r'$$P_{xy}=\sum_i w_i^{(c)}\left(\chi^{(i)}-\hat{x}\right)\left(\gamma^{(i)}-\hat{y}\right)^{\top},\quad K=P_{xy}P_y^{-1}$$',
   intuition='不近似函数，只近似分布。',
   pitfall='状态维数高时 sigma 点数量为 2n+1，计算量上升。',
   rel=['无迹变换与 sigma 点','扩展卡尔曼滤波 EKF','非线性问题']),
 '非线性问题': dict(
   en='Non-linearity Problem',
   definition='当 f 或 h 非线性时，高斯分布经过函数后不再高斯，KF 的两个假设同时被破坏。',
   formula=r'$$z=h(x)+v,\quad h\ \text{非线性}\ \Rightarrow\ p(z)\ \text{不再高斯}$$',
   intuition='EKF 近似函数，UKF 近似分布，粒子滤波近似任意分布。',
   pitfall='以为“多迭代几次”就能解决非线性。',
   rel=['扩展卡尔曼滤波 EKF','无迹卡尔曼滤波 UKF','高斯分布']),
 '传感器融合': dict(
   en='Sensor Fusion',
   definition='把多个传感器（雷达、GPS、IMU…）的测量统一进一个状态估计，利用互补性提升精度与鲁棒性。',
   formula=r'$$z=\begin{bmatrix}z_1\\ z_2\end{bmatrix}=\begin{bmatrix}H_1\\ H_2\end{bmatrix}x+\begin{bmatrix}v_1\\ v_2\end{bmatrix},\quad R=\begin{bmatrix}R_1&0\\0&R_2\end{bmatrix}$$',
   intuition='信息量相加：$P^{-1}=P_1^{-1}+P_2^{-1}$。',
   pitfall='忽略传感器间相关性，或时间戳未对齐。',
   rel=['测量噪声 R','卡尔曼滤波']),
 '离群值': dict(
   en='Outlier',
   definition='明显偏离预测的测量，若不处理会把估计“拽飞”。',
   formula=r'$$d^2=y^{\top}S^{-1}y,\quad S=HP^{-}H^{\top}+R$$',
   intuition='用马氏距离做门限：新息太大就丢弃或降权。',
   pitfall='门限过严会丢掉真实机动。',
   rel=['新息','鲁棒滤波']),
 '鲁棒滤波': dict(
   en='Robust Filtering',
   definition='在存在离群值/非高斯噪声时仍能稳定工作的滤波策略（门限、降权、Huber、自适应 R）。',
   formula=r'$$\text{if } d^2>\gamma:\quad K\leftarrow 0\ \text{或}\ R\leftarrow \lambda R$$',
   intuition='先判断“这条测量可不可信”，再决定信几分。',
   pitfall='把鲁棒策略当成万能药，掩盖了模型错误。',
   rel=['离群值','测量噪声 R']),
 '卡尔曼滤波初始化': dict(
   en='Initialization',
   definition='给定初始状态 $\hat{x}_0$ 与初始协方差 $P_0$；$P_0$ 太大会收敛慢，太小会拒绝测量。',
   formula=r'$$\hat{x}_0=\mathbb{E}[x_0],\quad P_0=\operatorname{Cov}(x_0)$$',
   intuition='$P_0$ 是“初始的底气”，宁大勿小。',
   pitfall='用 0 初始化 $P$，导致滤波器几乎不响应测量。',
   rel=['协方差矩阵','预测与更新']),
}
CONCEPT_ORDER = list(CONCEPTS.keys())

# ------------------------------------------------------------------ chapters
P = {
 'I': ('卡尔曼滤波器入门', '第 1–5 章 · 无需矩阵基础'),
 'II': ('多变量卡尔曼滤波器', '第 6–9 章 · 矩阵形式'),
 'III': ('非线性卡尔曼滤波器', '第 10–16 章 · EKF / UKF'),
 'IV': ('卡尔曼滤波器实践', '第 17–22 章 · 工程落地'),
 'V': ('附录', 'A–H · 数学补丁'),
}

CH = [
 dict(n=1, part='I', page=27, title='预测的必要性', slug='第01章 预测的必要性',
  oneline='跟踪的本质是“用过去预测未来”，测量只是把预测拉回现实。',
  points=['为什么需要预测：雷达按固定周期采样，两次采样之间目标仍在运动。',
          '预测靠运动学模型：$x=x_0+v_0\\Delta t+\\frac12 a\\Delta t^2$。',
          '跟踪周期、目标运动模型、真值/测量/估计三者的区别。'],
  formulas=[r'$$x = x_0 + v_0\Delta t + \frac{1}{2}a\Delta t^2$$'],
  concepts=['状态与状态向量','估计与预测'],
  res=['r1','r12','r13'],
  q=['如果目标在两次采样之间机动，预测误差会怎样表现？','为什么“测得更勤”不等于“估得更准”？']),
 dict(n=2, part='I', page=29, title='必备背景知识 I', slug='第02章 必备背景知识 I',
  oneline='用均值描述“最可能在哪”，用方差描述“有多不确定”。',
  points=['期望/均值：加权平均；方差与标准差：波动大小。',
          '正态分布：由 $\\mu,\\sigma$ 完全确定；$1\\sigma\\approx68\\%$，$2\\sigma\\approx95\\%$。',
          '随机变量、概率密度函数；精度（accuracy）与精确度（precision）的区别。'],
  formulas=[r'$$\mu=\frac{1}{n}\sum_{i=1}^{n}x_i,\qquad \sigma^2=\frac{1}{n}\sum_{i=1}^{n}(x_i-\mu)^2$$',
            r'$$p(x)=\frac{1}{\sqrt{2\pi\sigma^2}}e^{-\frac{(x-\mu)^2}{2\sigma^2}}$$'],
  concepts=['高斯分布','置信区间与椭圆','协方差矩阵'],
  res=['r4','r17','r22'],
  q=['方差与标准差差一个什么运算？为什么要用方差做代数？','“打得准”和“打得集中”分别对应哪个词？']),
 dict(n=3, part='I', page=39, title='α–β–γ 滤波器', slug='第03章 α-β-γ 滤波器',
  oneline='卡尔曼滤波的定增益版本：用固定 α、β、γ 分别修正位置、速度、加速度。',
  points=['例 1 称金条：静态系统，多次测量求平均。',
          '例 2 匀速飞机：α 修正位置，β 修正速度。',
          '例 3 加速飞机：再加 γ 修正加速度。',
          '例 4 用 α-β-γ 跟踪：增益越大越跟手，越小越平滑。'],
  formulas=[r'$$\hat{x}_{n,n}=\hat{x}_{n,n-1}+\alpha\left(z_n-\hat{x}_{n,n-1}\right)$$',
            r'$$\hat{\dot{x}}_{n,n}=\hat{\dot{x}}_{n,n-1}+\frac{\beta}{\Delta t}\left(z_n-\hat{x}_{n,n-1}\right)$$'],
  concepts=['α-β-γ 滤波器','卡尔曼增益'],
  res=['r12','r21','r1'],
  q=['α=1 与 α=0 分别意味着什么？','为什么 β 要除以 Δt？']),
 dict(n=4, part='I', page=75, title='一维卡尔曼滤波器', slug='第04章 一维卡尔曼滤波器',
  oneline='卡尔曼增益 = 预测不确定度 /（预测不确定度 + 测量不确定度）。',
  points=['状态更新方程：$\hat{x}=\hat{x}^{-}+K(z-\hat{x}^{-})$。',
          '增益推导：让后验方差最小，对 K 求导得 $K=P^{-}/(P^{-}+R)$。',
          '协方差更新：$P=(1-K)P^{-}$；信息量形式 $1/P=1/P^{-}+1/R$。',
          '例 5：用一维 KF 估计金条重量。'],
  formulas=[r'$$K=\frac{P^{-}}{P^{-}+R},\qquad \hat{x}=\hat{x}^{-}+K\left(z-\hat{x}^{-}\right),\qquad P=(1-K)P^{-}$$'],
  concepts=['卡尔曼滤波','卡尔曼增益','新息','预测与更新'],
  res=['r7','r20','r21','r15'],
  q=['$P^{-}=4,R=1$ 时 K 是多少？估计值离谁更近？','为什么更新后方差一定小于 $P^{-}$ 和 $R$？']),
 dict(n=5, part='I', page=99, title='引入过程噪声', slug='第05章 引入过程噪声',
  oneline='模型也会骗人：把“模型的不确定度”Q 加进预测协方差。',
  points=['过程噪声 $Q$：风、摩擦、未建模动态。',
          '预测协方差 $P^{-}=P+Q$（一维）；模型越不可信，Q 越大。',
          '例 6 储罐温度、例 7 加热：Q 对收敛与平滑的影响。'],
  formulas=[r'$$P_{n,n-1}=P_{n-1,n-1}+Q$$'],
  concepts=['过程噪声 Q','预测与更新','测量噪声 R'],
  res=['r4','r22','r24'],
  q=['Q 调大，滤波器会更平滑还是更跟手？','Q=0 会带来什么风险？']),
 dict(n=6, part='II', page=125, title='前言：从一维到多维', slug='第06章 前言-从一维到多维',
  oneline='把标量换成向量、把除法换成矩阵求逆，公式结构完全不变。',
  points=['状态向量、协方差矩阵、矩阵记号。',
          '一维公式与多维公式的对应表。',
          '为什么需要矩阵：状态分量之间有相关性。'],
  formulas=[r'$$\hat{\mathbf{x}}=F\hat{\mathbf{x}}+Bu,\qquad P=FPF^{\top}+Q$$'],
  concepts=['状态与状态向量','协方差矩阵','卡尔曼滤波'],
  res=['r4','r18'],
  q=['一维中的 $P/(P+R)$ 对应多维的什么？','为什么协方差的非对角线不能忽略？']),
 dict(n=7, part='II', page=129, title='必备背景知识 II', slug='第07章 必备背景知识 II',
  oneline='矩阵运算 + 期望代数 + 多元正态 = 多变量 KF 的全部数学。',
  points=['矩阵乘法、转置、逆、单位矩阵；$E[A X B]=A E[X]B$。',
          '协方差矩阵：对角线方差、非对角线相关。',
          '多元正态、协方差椭圆、置信区间。'],
  formulas=[r'$$\operatorname{Cov}(X)=E\left[(X-\mu)(X-\mu)^{\top}\right]$$',
            r'$$p(\mathbf{x})=\frac{1}{\sqrt{(2\pi)^n|\Sigma|}}e^{-\frac12(\mathbf{x}-\mu)^{\top}\Sigma^{-1}(\mathbf{x}-\mu)}$$'],
  concepts=['协方差矩阵','高斯分布','置信区间与椭圆'],
  res=['r4','r22','r16'],
  q=['协方差矩阵为什么必须半正定？','椭圆的长短轴由什么决定？']),
 dict(n=8, part='II', page=151, title='卡尔曼滤波器方程推导', slug='第08章 卡尔曼滤波器方程推导',
  oneline='五个方程：状态外推、协方差外推、测量方程、状态更新、协方差更新。',
  points=['状态外推：$\hat{x}^{-}=F\hat{x}+Bu$。',
          '协方差外推：$P^{-}=FPF^{\top}+Q$。',
          '测量方程：$z=Hx+v$。',
          '增益：$K=P^{-}H^{\top}(HP^{-}H^{\top}+R)^{-1}$。',
          '更新：$\hat{x}=\hat{x}^{-}+K(z-H\hat{x}^{-})$，$P=(I-KH)P^{-}$。'],
  formulas=[r'$$K=P^{-}H^{\top}\left(HP^{-}H^{\top}+R\right)^{-1}$$',
            r'$$P=(I-KH)P^{-}$$'],
  concepts=['预测与更新','卡尔曼增益','状态转移矩阵 F','观测矩阵 H'],
  res=['r22','r18','r7'],
  q=['$S=HP^{-}H^{\\top}+R$ 的物理意义是什么？','为什么 $P=(I-KH)P^{-}$ 而不是 $(I-KH)P^{-}(I-KH)^{\\top}$？']),
 dict(n=9, part='II', page=187, title='多变量卡尔曼滤波器示例', slug='第09章 多变量卡尔曼滤波器示例',
  oneline='例 9 车辆定位、例 10 火箭高度：矩阵公式落到具体数值。',
  points=['例 9：位置+速度，GPS 只测位置 → $H=[1\\ 0]$。',
          '例 10：火箭高度与速度，非线性空气阻力提示后续 EKF。',
          '数值迭代表：看 K、P 如何逐拍收敛。'],
  formulas=[r'$$\mathbf{x}=\begin{bmatrix}p\\ v\end{bmatrix},\quad F=\begin{bmatrix}1&\Delta t\\0&1\end{bmatrix},\quad H=\begin{bmatrix}1&0\end{bmatrix}$$'],
  concepts=['观测矩阵 H','卡尔曼增益','协方差矩阵'],
  res=['r4','r20','r10'],
  q=['只测位置，为什么还能估出速度？','K 的第二个分量为什么比第一个小？']),
 dict(n=10, part='III', page=221, title='前言：非线性从哪来', slug='第10章 前言-非线性从哪来',
  oneline='真实系统几乎都不是线性的：雷达测距、车辆转弯、单摆。',
  points=['非线性来源：几何（角度/距离）、物理（阻力）、坐标变换。',
          'KF 的两条假设：线性模型、高斯噪声。',
          '两条路线：EKF 线性化函数，UKF 近似分布。'],
  formulas=[r'$$z=\sqrt{x^2+y^2}+v\quad\text{（雷达测距，非线性）}$$'],
  concepts=['非线性问题','扩展卡尔曼滤波 EKF','无迹卡尔曼滤波 UKF'],
  res=['r4','r17'],
  q=['举一个你熟悉的非线性测量例子。','非线性时高斯假设为什么会被破坏？']),
 dict(n=11, part='III', page=223, title='必备背景知识 III', slug='第11章 必备背景知识 III',
  oneline='一阶泰勒展开 + 雅可比矩阵 = EKF 的全部数学。',
  points=['泰勒展开：$f(x)\\approx f(x_0)+f\'(x_0)(x-x_0)$。',
          '雅可比矩阵：多元函数的偏导矩阵。',
          '在“当前估计点”处线性化。'],
  formulas=[r'$$f(\mathbf{x})\approx f(\hat{\mathbf{x}})+J(\hat{\mathbf{x}})(\mathbf{x}-\hat{\mathbf{x}})$$'],
  concepts=['雅可比矩阵','扩展卡尔曼滤波 EKF'],
  res=['r4','r17','r22'],
  q=['为什么必须在估计点而不是真值点线性化？','雅可比矩阵的维度由什么决定？']),
 dict(n=12, part='III', page=227, title='非线性问题', slug='第12章 非线性问题',
  oneline='非线性把“高斯进高斯出”打破，KF 不再最优。',
  points=['非线性函数把高斯分布“掰弯”。',
          'EKF 的线性化误差；UKF 的 sigma 点思路。',
          '什么时候必须换滤波器。'],
  formulas=[r'$$p(z)\ \text{不再高斯}\ \Rightarrow\ \text{均值/协方差不足以描述}$$'],
  concepts=['非线性问题','扩展卡尔曼滤波 EKF','无迹卡尔曼滤波 UKF'],
  res=['r17','r15'],
  q=['线性化误差在什么情况下最大？','UKF 为什么能避免求导？']),
 dict(n=13, part='III', page=237, title='扩展卡尔曼滤波器（EKF）', slug='第13章 扩展卡尔曼滤波器-EKF',
  oneline='在估计点线性化：用雅可比 $F_n$、$H_n$ 替换常数矩阵。',
  points=['EKF 五方程：外推、协方差外推、增益、更新、协方差更新。',
          '例 11 雷达跟踪、例 12 车辆。',
          'EKF 的陷阱：初值、强非线性、协方差非正定。'],
  formulas=[r'$$F_n=\frac{\partial f}{\partial \mathbf{x}}\Big|_{\hat{\mathbf{x}}_{n,n}},\quad H_n=\frac{\partial h}{\partial \mathbf{x}}\Big|_{\hat{\mathbf{x}}_{n+1,n}}$$',
            r'$$K_n=P_n^{-}H_n^{\top}\left(H_nP_n^{-}H_n^{\top}+R_n\right)^{-1}$$'],
  concepts=['扩展卡尔曼滤波 EKF','雅可比矩阵','非线性问题'],
  res=['r4','r20','r25'],
  q=['EKF 与 KF 的方程差在哪几个矩阵？','为什么 EKF 可能发散？']),
 dict(n=14, part='III', page=283, title='无迹卡尔曼滤波器（UKF）', slug='第14章 无迹卡尔曼滤波器-UKF',
  oneline='不线性化函数，而是用 2n+1 个 sigma 点穿过函数再重构分布。',
  points=['sigma 点选取与权重 $w^{(m)},w^{(c)}$。',
          '无迹变换：均值、协方差、互协方差。',
          'UKF 预测/更新；例 13 雷达、例 14。',
          '参数 $\\alpha,\\beta,\\kappa$ 的影响。'],
  formulas=[r'$$\chi^{(0)}=\hat{x},\quad \chi^{(i)}=\hat{x}\pm\left(\sqrt{(n+\lambda)P}\right)_i$$',
            r'$$K=P_{xy}P_y^{-1}$$'],
  concepts=['无迹卡尔曼滤波 UKF','无迹变换与 sigma 点','高斯分布'],
  res=['r4','r24','r20'],
  q=['sigma 点为什么能“代表”整个分布？','UKF 的计算量随状态维数如何增长？']),
 dict(n=15, part='III', page=333, title='非线性滤波器比较', slug='第15章 非线性滤波器比较',
  oneline='EKF 便宜但粗糙，UKF 更准但更贵；选型看非线性强度与算力。',
  points=['精度、计算量、实现难度、调参难度四个维度。',
          '什么时候 EKF 够用，什么时候必须 UKF。',
          '粒子滤波的适用边界。'],
  formulas=[r'$$\text{cost: KF}< \text{EKF} < \text{UKF} < \text{PF}$$'],
  concepts=['扩展卡尔曼滤波 EKF','无迹卡尔曼滤波 UKF','非线性问题'],
  res=['r20','r15'],
  q=['你的项目里，EKF 的线性化误差可以接受吗？','UKF 的 2n+1 个点在 n 很大时怎么办？']),
 dict(n=16, part='III', page=337, title='结论', slug='第16章 结论',
  oneline='KF 是一套“预测—修正”的思维方式，公式只是它的外壳。',
  points=['回看全书主线：状态 → 预测 → 测量 → 增益 → 更新。',
          '工程建议：先跑通一维，再上矩阵；先仿真，再上实车。',
          '继续深入：鲁棒滤波、粒子滤波、因子图。'],
  formulas=[],
  concepts=['卡尔曼滤波','预测与更新'],
  res=['r15','r19'],
  q=['用 3 句话向别人解释卡尔曼滤波。','你的系统里，Q 和 R 分别来自哪里？']),
 dict(n=17, part='IV', page=341, title='传感器融合', slug='第17章 传感器融合',
  oneline='多传感器 = 多组 (z,H,R)，一次更新全用上。',
  points=['测量向量拼接、块对角 R。',
          '雷达 + GPS + IMU 的互补性。',
          '时间同步与坐标统一。'],
  formulas=[r'$$\mathbf{z}=\begin{bmatrix}\mathbf{z}_1\\ \mathbf{z}_2\end{bmatrix},\quad H=\begin{bmatrix}H_1\\ H_2\end{bmatrix},\quad R=\begin{bmatrix}R_1&0\\0&R_2\end{bmatrix}$$'],
  concepts=['传感器融合','测量噪声 R','卡尔曼滤波'],
  res=['r4','r10','r8'],
  q=['两个传感器相关时，R 还能写成块对角吗？','融合后精度一定比单传感器好吗？']),
 dict(n=18, part='IV', page=351, title='变化的测量误差', slug='第18章 变化的测量误差',
  oneline='R 不是常数：距离越远、环境越差，测量越不准。',
  points=['R 随场景变化（信噪比、距离）。',
          '自适应 R：用新息统计估计。',
          'R 突变时的处理策略。'],
  formulas=[r'$$R_k=\operatorname{diag}\left(\sigma_1^2(k),\dots\right)$$'],
  concepts=['测量噪声 R','新息','鲁棒滤波'],
  res=['r4','r21'],
  q=['如何用新息判断 R 是否偏小？','R 突变时滤波器会怎样？']),
 dict(n=19, part='IV', page=353, title='处理缺失测量', slug='第19章 处理缺失测量',
  oneline='没有测量就只预测、不更新；协方差会持续变大。',
  points=['丢包/传感器故障时的策略。',
          '只做时间更新，跳过测量更新。',
          '长时间缺失后的重新捕获。'],
  formulas=[r'$$\hat{x}_{n+1,n}=F\hat{x}_{n,n},\qquad P_{n+1,n}=FP_{n,n}F^{\top}+Q$$'],
  concepts=['预测与更新','协方差矩阵'],
  res=['r4','r21'],
  q=['连续缺失 10 拍后，P 会怎样变化？','恢复测量时要不要重置 P？']),
 dict(n=20, part='IV', page=355, title='处理离群值', slug='第20章 处理离群值',
  oneline='先判断测量可不可信，再决定信几分。',
  points=['马氏距离门限：$d^2=y^{\\top}S^{-1}y$。',
          '丢弃、降权、Huber、自适应 R。',
          '门限过严会丢真实机动。'],
  formulas=[r'$$d^2=y^{\top}S^{-1}y,\qquad S=HP^{-}H^{\top}+R$$'],
  concepts=['离群值','鲁棒滤波','新息'],
  res=['r4','r10'],
  q=['门限取 3σ 还是 5σ，各有什么风险？','机动目标为什么容易触发误判？']),
 dict(n=21, part='IV', page=363, title='卡尔曼滤波器初始化', slug='第21章 卡尔曼滤波器初始化',
  oneline='初值宁大勿小：P0 太小会让滤波器“拒绝”测量。',
  points=['初始状态与初始协方差的取法。',
          '两点法/多点法初始化速度。',
          '收敛速度与 P0 的关系。'],
  formulas=[r'$$\hat{x}_0=\mathbb{E}[x_0],\qquad P_0=\operatorname{Cov}(x_0)$$'],
  concepts=['卡尔曼滤波初始化','协方差矩阵'],
  res=['r4','r25'],
  q=['P0 设成 0 会发生什么？','如何用两次测量估计初始速度？']),
 dict(n=22, part='IV', page=371, title='卡尔曼滤波器开发流程', slug='第22章 卡尔曼滤波器开发流程',
  oneline='建模 → 仿真 → 评估 → 上线，每一步都要能回退。',
  points=['设计：状态、模型、噪声参数。',
          '仿真：场景模块、测量模块、滤波器模块、分析模块。',
          '评估：RMSE、NEES、一致性检验。'],
  formulas=[r'$$\operatorname{RMSE}=\sqrt{\frac{1}{N}\sum_{k=1}^{N}\left(\hat{x}_k-x_k\right)^2}$$'],
  concepts=['卡尔曼滤波','鲁棒滤波'],
  res=['r8','r10','r4'],
  q=['如何判断滤波器“过度自信”？','仿真里最容易被忽略的环节是什么？']),
]

APX = [
 dict(n='A', part='V', page=379, title='方差的期望', slug='附录A 方差的期望',
  oneline='$E[(X-\\mu)^2]=E[X^2]-\\mu^2$ 的推导。',
  points=['期望的线性性。','方差与二阶矩的关系。'], formulas=[r'$$\operatorname{Var}(X)=E[X^2]-\left(E[X]\right)^2$$'],
  concepts=['高斯分布'], res=['r22','r4'], q=['这个恒等式在推导协方差更新时用在哪？']),
 dict(n='B', part='V', page=383, title='置信区间', slug='附录B 置信区间',
  oneline='z 分数与正态表：$1\\sigma,2\\sigma,3\\sigma$ 对应的概率。',
  points=['标准正态与 z 分数。','单尾/双尾。','多维的卡方分位数。'], formulas=[r'$$z=\frac{x-\mu}{\sigma}$$'],
  concepts=['置信区间与椭圆','高斯分布'], res=['r4','r16'], q=['95% 置信区间对应几个 σ？']),
 dict(n='C', part='V', page=391, title='线性动态系统建模', slug='附录C 线性动态系统建模',
  oneline='从微分方程到状态空间：$\\dot{x}=Ax+Bu$ 离散化为 $x_{k+1}=Fx_k+Bu_k$。',
  points=['状态空间表示。','连续→离散（矩阵指数）。','单摆/弹簧-阻尼例子。'], 
  formulas=[r'$$\dot{\mathbf{x}}=A\mathbf{x}+Bu\ \Rightarrow\ \mathbf{x}_{k+1}=F\mathbf{x}_k+Bu_k,\quad F=e^{A\Delta t}$$'],
  concepts=['状态转移矩阵 F','状态与状态向量'], res=['r4','r22'], q=['为什么 F 是矩阵指数而不是 $I+A\\Delta t$？']),
 dict(n='D', part='V', page=407, title='矩阵乘积迹的导数', slug='附录D 矩阵乘积迹的导数',
  oneline='$\\partial\\operatorname{tr}(AB)/\\partial A=B^{\\top}$：推导增益时的关键一步。',
  points=['迹的定义与轮换性。','常用矩阵求导公式。'], formulas=[r'$$\frac{\partial}{\partial A}\operatorname{tr}(AB)=B^{\top},\qquad \frac{\partial}{\partial A}\operatorname{tr}(ABA^{\top})=2AB$$'],
  concepts=['协方差矩阵'], res=['r22','r4'], q=['为什么求导后会出现转置？']),
 dict(n='E', part='V', page=411, title='单摆运动仿真', slug='附录E 单摆运动仿真',
  oneline='非线性单摆：$\\ddot{\\theta}=-\\frac{g}{L}\\sin\\theta$，用作 EKF/UKF 的试验台。',
  points=['非线性状态方程。','数值积分（欧拉/RK4）。','线性化与 sigma 点对比。'], formulas=[r'$$\ddot{\theta}=-\frac{g}{L}\sin\theta-\frac{b}{mL^2}\dot{\theta}$$'],
  concepts=['非线性问题','扩展卡尔曼滤波 EKF','无迹卡尔曼滤波 UKF'], res=['r4','r10'], q=['小角度近似下它退化成什么？']),
 dict(n='F', part='V', page=415, title='统计线性回归', slug='附录F 统计线性回归',
  oneline='用“最小均方误差”把非线性函数近似成线性：$y\\approx a+bx$，这就是 UKF/线性化的统计视角。',
  points=['线性回归与最小二乘。','统计线性化（SLR）。','与 EKF 线性化的区别。'], 
  formulas=[r'$$\hat{y}=a+b\hat{x},\quad b=\frac{\operatorname{Cov}(x,y)}{\operatorname{Var}(x)}$$'],
  concepts=['雅可比矩阵','无迹变换与 sigma 点','卡尔曼增益'], res=['r18','r4'], q=['SLR 与泰勒一阶展开的本质区别？']),
 dict(n='G', part='V', page=421, title='一元高斯 PDF 之积', slug='附录G 一元高斯PDF之积',
  oneline='两个高斯相乘还是高斯：均值按精度加权，方差取倒数相加。',
  points=['配方推导。','信息量形式。'], formulas=[r'$$\frac{1}{\sigma^2}=\frac{1}{\sigma_1^2}+\frac{1}{\sigma_2^2},\qquad \mu=\sigma^2\left(\frac{\mu_1}{\sigma_1^2}+\frac{\mu_2}{\sigma_2^2}\right)$$'],
  concepts=['高斯分布','卡尔曼增益'], res=['r4','r22'], q=['这解释了 KF 的哪一步？']),
 dict(n='H', part='V', page=427, title='多元高斯 PDF 之积', slug='附录H 多元高斯PDF之积',
  oneline='矩阵版配方：协方差取逆相加，均值按信息矩阵加权。',
  points=['矩阵配方。','与卡尔曼更新的等价性。'], formulas=[r'$$\Sigma^{-1}=\Sigma_1^{-1}+\Sigma_2^{-1},\qquad \mu=\Sigma\left(\Sigma_1^{-1}\mu_1+\Sigma_2^{-1}\mu_2\right)$$'],
  concepts=['高斯分布','协方差矩阵','卡尔曼滤波'], res=['r4','r22'], q=['信息滤波与协方差滤波为什么等价？']),
]

ALL = CH + APX
SLUG = {c['n']: c['slug'] for c in ALL}

# ------------------------------------------------------------------ page helpers
def pdf_link(page):
    return f'[[{PDF}#page={page}|📖 译版 p.{page}]]'

def concept_link(name):
    return f'[[{name}]]'

def res_lines(ids):
    out = []
    for i in ids:
        r = RMAP[i]
        out.append(f'- [{r[1]}]({r[3]}) · {r[4]}')
    return '\n'.join(out)

def nav(n):
    idx = [c['n'] for c in ALL].index(n)
    prev = ALL[idx-1] if idx > 0 else None
    nxt = ALL[idx+1] if idx < len(ALL)-1 else None
    bits = []
    if prev: bits.append(f'← [[{prev["slug"]}|{("第 %s 章 " % prev["n"]) if isinstance(prev["n"],int) else ("附录 %s " % prev["n"])}{prev["title"]}]]')
    if nxt: bits.append(f'[[{nxt["slug"]}|{("第 %s 章 " % nxt["n"]) if isinstance(nxt["n"],int) else ("附录 %s " % nxt["n"])}{nxt["title"]}]] →')
    return ' ｜ '.join(bits)

def chapter_note(c):
    n = c['n']
    is_ch = isinstance(n, int)
    label = f'第 {n:02d} 章' if is_ch else f'附录 {n}'
    tags = ['kalman/章节', f'kalman/第{n:02d}章' if is_ch else 'kalman/附录', f'kalman/部分{PART_CN[c["part"]]}']
    fm = [
        '---',
        f'chapter: {n}',
        f'part: {c["part"]}',
        f'title: {c["title"]}',
        f'pdf_page: {c["page"]}',
        'status: 未开始',
        f'tags: [{", ".join(tags)}]',
        '---',
        '',
    ]
    body = [f'# {label}　{c["title"]}', '', f'> [!abstract] 一句话\n> {c["oneline"]}', '',
            f'{pdf_link(c["page"])}　·　[[00 首页]]　·　[[02 资源库]]', '']
    if c['formulas']:
        body += ['## 核心公式', '']
        for f in c['formulas']:
            body += [f, '']
    body += ['## 知识点', '']
    body += [f'- {p}' for p in c['points']]
    body += ['', '## 关联概念', '']
    body += [' · '.join(concept_link(x) for x in c['concepts'])]
    body += ['', '## 我的笔记（手写/推导）', '',
             '### 一句话结论', '', '> ', '',
             '### 推导 / 图示', '', '> 手写推导拍照拖进来，或在这里写 LaTeX。', '',
             '### 数值例子', '', '> ', '',
             '### 还没懂的问题', '', '- [ ] ', '']
    body += ['## 自测', '']
    body += [f'- [ ] {q}' for q in c['q']]
    body += ['', '## 学习清单', '',
             '- [ ] 读完本章（译版对照）',
             '- [ ] 合上书，自己推一遍核心公式',
             '- [ ] 对照 1–2 篇外部笔记，补齐盲点',
             '- [ ] 做一个数值/代码小实验',
             '- [ ] 能不看书画出流程或讲给别人听', '']
    body += ['## 外部对照', '', res_lines(c['res']), '']
    body += ['---', nav(n), '']
    return '\n'.join(fm + body)

def concept_note(name, d):
    fm = ['---', f'title: {name}', f'english: {d["en"]}', 'tags: [kalman/概念]', '---', '']
    body = [f'# {name}', '', f'> [!definition] 定义\n> {d["definition"]}', '']
    if d['formula']:
        body += ['## 公式', '', d['formula'], '']
    body += ['## 直觉', '', d['intuition'], '',
             '## 常见误区', '', f'> [!warning] 注意\n> {d["pitfall"]}', '',
             '## 相关', '', ' · '.join(f'[[{x}]]' for x in d['rel']), '',
             '## 出现章节', '', d.get('where', ''), '']
    return '\n'.join(fm + body)

PART_CN = {'I': '一', 'II': '二', 'III': '三', 'IV': '四', 'V': '五'}

# ------------------------------------------------------------------ home page
def home():
    lines = ['---', 'title: 卡尔曼滤波 · 学习中枢', 'tags: [kalman/MOC]', '---', '',
             '# 卡尔曼滤波 · 学习中枢', '',
             '> 主线：《Kalman Filter from the Ground Up》中文译版（436 页）  ',
             f'> 译版：[[{PDF}|打开 PDF]]　·　资源：[[02 资源库]]　·　路线：[[01 学习路线]]', '',
             '## 现在从哪开始', '',
             '- 完全新手 → [[第01章 预测的必要性]] → [[第02章 必备背景知识 I]] → [[第03章 α-β-γ 滤波器]]',
             '- 只想要公式 → [[第08章 卡尔曼滤波器方程推导]] + [[卡尔曼增益]] + [[预测与更新]]',
             '- 要上非线性 → [[第13章 扩展卡尔曼滤波器-EKF]] + [[第14章 无迹卡尔曼滤波器-UKF]]', '',
             '## 进度总览', '',
             '| 部分 | 章节 | 状态 |', '| --- | --- | --- |']
    for part, (name, rng) in P.items():
        chs = [c for c in CH if c['part'] == part]
        if not chs:
            continue
        links = ' · '.join(f'[[{c["slug"]}\\|{c["n"]}]]' for c in chs)
        lines.append(f'| {part} {name} | {links} | ⬜ 未开始 |')
    apx = ' · '.join(f'[[{c["slug"]}\\|{c["n"]}]]' for c in APX)
    lines.append(f'| V 附录 | {apx} | ⬜ 未开始 |')
    lines += ['', '> 状态可手动改成 ✅ 已掌握 / 🟡 学习中；也可以在每个章节笔记的 frontmatter 里改 `status`。', '',
              '## 章节地图', '']
    for part, (name, rng) in P.items():
        lines += [f'### {part}　{name}', '', f'*{rng}*', '']
        for c in [x for x in CH if x['part'] == part]:
            lines.append(f'- [[{c["slug"]}|第 {c["n"]:02d} 章 {c["title"]}]] — {c["oneline"]}')
        lines.append('')
    lines += ['### V　附录', '', '*A–H · 数学补丁*', '']
    for c in APX:
        lines.append(f'- [[{c["slug"]}|附录 {c["n"]} {c["title"]}]] — {c["oneline"]}')
    lines += ['', '## 概念索引', '']
    lines.append(' · '.join(f'[[{k}]]' for k in CONCEPT_ORDER))
    lines += ['', '## 模板', '', '- [[章节模板]]：新建章节笔记时复制', '- [[概念卡模板]]：新建概念时复制', '']
    return '\n'.join(lines)

# ------------------------------------------------------------------ route
def route():
    return f'''---
title: 学习路线
tags: [kalman/路线]
---

# 学习路线（6 周版）

> 目标不是“读完”，而是每章留下**一页自己的推导 + 一个跑过的数值例子**。

## 第 1 周 · 建立直觉
- [ ] [[第01章 预测的必要性]] → [[第02章 必备背景知识 I]]
- [ ] 产出：用自己的话写“为什么需要预测”，配一张跟踪雷达示意
- [ ] 对照：[知乎·从零开始（1）](https://zhuanlan.zhihu.com/p/166342719)、[rlabbe 第 1–2 章](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python)

## 第 2 周 · 一维 KF 推到底
- [ ] [[第03章 α-β-γ 滤波器]] → [[第04章 一维卡尔曼滤波器]] → [[第05章 引入过程噪声]]
- [ ] 产出：手推 $K=P^-/(P^-+R)$，并做金条例子的表格
- [ ] 对照：[KF_notes 一维推导](https://raw.gitcode.com/firestrongarch/KF_notes/raw/main/doc/01_kf_notation_basics.md)（见 [[02 资源库]]）

## 第 3 周 · 矩阵形式
- [ ] [[第07章 必备背景知识 II]] → [[第08章 卡尔曼滤波器方程推导]] → [[第09章 多变量卡尔曼滤波器示例]]
- [ ] 产出：默写五方程；用 2×2 例子手算一轮
- [ ] 对照：[阿里云推导](https://developer.aliyun.com/article/1141625)

## 第 4 周 · 非线性
- [ ] [[第11章 必备背景知识 III]] → [[第12章 非线性问题]] → [[第13章 扩展卡尔曼滤波器-EKF]]
- [ ] 产出：写出雷达测距的雅可比矩阵
- [ ] 对照：[CSDN 总结](https://blog.csdn.net/payphone15423/article/details/134738414)

## 第 5 周 · UKF 与比较
- [ ] [[第14章 无迹卡尔曼滤波器-UKF]] → [[第15章 非线性滤波器比较]] → [[第16章 结论]]
- [ ] 产出：同一组数据跑 EKF vs UKF，画对比图

## 第 6 周 · 工程化
- [ ] [[第17章 传感器融合]] → [[第18章 变化的测量误差]] → [[第19章 处理缺失测量]] → [[第20章 处理离群值]] → [[第21章 卡尔曼滤波器初始化]] → [[第22章 卡尔曼滤波器开发流程]]
- [ ] 产出：一个可运行的仿真（场景/测量/滤波/评估四模块）

## 每周复盘三问
1. 这周哪个公式我合上书推不出来？
2. 哪个参数（Q/R/P0）我还是靠猜？
3. 有没有一个“我以为懂了、其实没懂”的点？写进对应章节的“还没懂的问题”。
'''

# ------------------------------------------------------------------ resources page
def resources():
    lines = ['---', 'title: 资源库', 'tags: [kalman/资源]', '---', '',
             '# 资源库', '',
             f'> 共 {len(RES)} 个链接，按来源分组；★ 为优先推荐。配合 [[00 首页]] 使用。', '']
    for cat in ['官方','GitHub','知乎','博客','交互']:
        lines += [f'## {cat}', '', '| 资源 | 类型 | 什么时候看 |', '| --- | --- | --- |']
        for r in RES:
            if r[2] != cat: continue
            star = '★ ' if r[0] in ('r1','r4','r7','r12','r15','r20','r24') else ''
            lines.append(f'| {star}[{r[1]}]({r[3]}) | {r[5]} | {r[6]} |')
        lines.append('')
    lines += ['## 使用原则', '',
              '1. **一章只配 1–2 个外部来源**，多了会稀释注意力。',
              '2. 外部笔记只用来看“卡住的那一步”，不要重头读第二本书。',
              '3. 译名不一致时，以本书术语表为准（见 `README_译版说明.md`）。',
              '4. 链接失效时，用标题去 GitHub / 知乎站内搜，通常有镜像。', '']
    return '\n'.join(lines)

# ------------------------------------------------------------------ templates
def tpl_chapter():
    return '''---
chapter: 
part: 
title: 
pdf_page: 
status: 未开始
tags: [kalman/章节]
---

# 第 XX 章　标题

> [!abstract] 一句话
> 

[[卡尔曼滤波器-中文译版.pdf#page=1|📖 译版]]　·　[[00 首页]]

## 核心公式


## 知识点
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

## 学习清单
- [ ] 读完本章
- [ ] 合上书推一遍
- [ ] 对照外部笔记
- [ ] 做数值实验
- [ ] 能讲给别人听

## 外部对照
- 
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

# ------------------------------------------------------------------ usage
def usage():
    return '''---
title: 使用说明
tags: [kalman/说明]
---

# 使用说明（30 秒上手）

## 1. 打开
Obsidian → **打开文件夹作为仓库** → 选择 `卡尔曼滤波-vault`。首页会自动打开 [[00 首页]]。

## 2. 每天怎么用
1. 在 [[00 首页]] 点开今天要学的一章；
2. 读译版（笔记顶部有 `📖 译版 p.xx` 直达该章首页）；
3. 在 **我的笔记** 里写：一句话结论 / 推导 / 数值例子 / 还没懂的问题；
4. 把 frontmatter 的 `status` 改成 `学习中` 或 `已掌握`。

## 3. 手写笔记怎么进来
- iPad（GoodNotes/Notability）导出 PDF → 拖进笔记，Obsidian 会存到 `06 附件/`；
- 或拍照 → 拖入，配合 **Excalidraw** 插件直接在图上标注；
- 推荐插件：`Excalidraw`（手绘）、`Templater`（模板）、`Dataview`（进度统计）、`Latex Suite`（公式速输）。

## 4. 链接约定
- 章节之间用 `[[第04章 一维卡尔曼滤波器]]`；
- 概念用 `[[卡尔曼增益]]`，所有概念在 [[00 首页]] 有索引；
- PDF 页码链接：`[[卡尔曼滤波器-中文译版.pdf#page=75]]`。

## 5. 备份
整个 vault 就是一个文件夹：直接放进 iCloud/OneDrive/Git 即可。`.obsidian/` 里是配置，建议一起备份。

## 6. 文件结构
```
00 首页.md            ← 总入口
01 学习路线.md        ← 6 周计划
02 资源库.md          ← 26 个外部链接
03 章节/              ← 22 章 + 8 附录
04 概念/              ← 22 张概念卡
05 模板/              ← 章节/概念模板
06 附件/              ← 中文译版 PDF 等
```
'''

# ------------------------------------------------------------------ write all
def main():
    w(os.path.join(ROOT, '00 首页.md'), home())
    w(os.path.join(ROOT, '01 学习路线.md'), route())
    w(os.path.join(ROOT, '02 资源库.md'), resources())
    w(os.path.join(ROOT, '使用说明.md'), usage())
    for c in ALL:
        w(os.path.join(CH_DIR, c['slug'] + '.md'), chapter_note(c))
    for name in CONCEPT_ORDER:
        d = dict(CONCEPTS[name])
        # where: chapters mentioning this concept
        where = [c for c in ALL if name in c['concepts']]
        d['where'] = ' · '.join(f'[[{c["slug"]}|{c["n"]}]]' for c in where) if where else '—'
        w(os.path.join(CO_DIR, name + '.md'), concept_note(name, d))
    w(os.path.join(TP_DIR, '章节模板.md'), tpl_chapter())
    w(os.path.join(TP_DIR, '概念卡模板.md'), tpl_concept())
    w(os.path.join(ROOT, '.obsidian', 'app.json'), json.dumps({
        'alwaysUpdateLinks': True,
        'newLinkFormat': 'shortest',
        'attachmentFolderPath': '06 附件',
        'showUnsupportedFiles': True,
        'defaultViewMode': 'preview',
    }, ensure_ascii=False, indent=2))
    print('chapters', len(ALL), 'concepts', len(CONCEPTS), 'resources', len(RES))

if __name__ == '__main__':
    main()
