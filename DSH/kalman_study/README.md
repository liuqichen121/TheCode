# 卡尔曼滤波 · 学习资源与章节对照

> 配套页面：`卡尔曼滤波-学习中枢.html`（直接双击打开）· 中文译版：`../kalman_translation/卡尔曼滤波器：从零开始（中文译版）.pdf`

## 官方

- **★** [kalmanfilter.net 官方教程站](https://kalmanfilter.net) — 作者 Alex Becker 的原始在线教程，Part 1 免费，含一维到多变量的数值示例与交互图。读译版卡住时回这里看原图。
- [原书样章 PDF（官方）](http://www.kalmanfilter.net/KF%20book%20sample.pdf) — 官方放出的样章，可用来核对英文原句与公式编号；配合译版对照阅读。
- [MathWorks 书目页（第 3 版）](https://de.mathworks.com/academia/books/kalman-filter-from-the-ground-up-becker.html) — 出版社/ MathWorks 的书籍信息页，含目录、作者简介与版本说明。

## GitHub

- **★** [rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) — 公认最好的免费交互教材（Jupyter）。从高斯讲到 UKF、粒子滤波，代码可跑、图可交互，是本书之外最值得通读的一本。
- [kangyuru / 中文翻译版](https://github.com/kangyuru/Kalman-and-Bayesian-Filters-in-Python) — 上面那本交互教材的中文翻译，术语与本书基本一致，适合对照第 2、7、11 章的背景知识。
- [HITHUghy / 中文翻译（另一版）](https://github.com/HITHUghy/Kalman-and-Bayesian-Filters-in-Python-chinese) — 另一份中文翻译，仍在更新；可与 kangyuru 版互校，遇到译名不一致时以本书术语表为准。
- **★** [KF_notes：从零开始的中文笔记（镜像）](https://raw.gitcode.com/firestrongarch/KF_notes/raw/main/doc/01_kf_notation_basics.md) — “先把每个符号讲清楚”系列，只用中学代数 + 一次求导推完一维 KF，再升级到矩阵；行文风格与本书第 4、8 章高度互补。
- [mfkiwl / Navigation-Learning：Kalman 滤波课程笔记](https://github.com/mfkiwl/Navigation-Learning/tree/main/%E8%AF%BE%E7%A8%8B%E5%AD%A6%E4%B9%A0%EF%BC%9AKalman%E6%BB%A4%E6%B3%A2) — 导航方向的研究生课程笔记，含 EKF/UKF 推导与作业，适合第 13、14、17 章之后扩展。
- [zhoujiakai / openpaper：卡尔曼滤波器资料夹](https://github.com/zhoujiakai/openpaper/tree/main/processing/ctrl-%E5%8D%A1%E5%B0%94%E6%9B%BC%E6%BB%A4%E6%B3%A2%E5%99%A8) — 中文资料合集（讲义、推导、代码索引），适合当“下一步读什么”的目录。
- [IremOztimur / AI4Robotics](https://github.com/IremOztimur/AI4Robotics) — 机器人方向的 KF/EKF/SLAM 实现，带交互可视化；把公式落到“小车定位”场景时很好用。
- [LC-Linkous / kalman_filter（UI 示例）](https://github.com/LC-Linkous/kalman_filter) — 带界面的最小 KF 示例，适合改参数观察 K、P 的变化，配合第 4、5 章做数值实验。

## 知乎

- **★** [卡尔曼滤波器详解——从零开始（1）](https://zhuanlan.zhihu.com/p/166342719) — 中文长文系列，从“为什么需要滤波”讲到一维推导，符号与本书接近，适合第 1–4 章同步读。
- [从零学卡尔曼滤波（1）：为什么要滤波？](https://zhuanlan.zhihu.com/p/2104006878648857899) — 新系列的开篇，用“两个不准的秤”建立融合直觉，正好对应本书例 1 称金条。
- [从零学卡尔曼滤波（5）：极大后验视角](https://zhuanlan.zhihu.com/p/2104012256635794544) — 从 MAP 角度重新解释增益，读完第 8 章再看，能把“最小方差”和“最大后验”两条线接起来。
- **★** [彻底搞懂卡尔曼滤波：预测和测量都不准，为什么融合更准？](https://zhuanlan.zhihu.com/p/2091643639852175811) — 用一个问题贯穿全文，把“两个不确定度相除”讲得非常直观；适合学完第 4 章后自测。
- [卡尔曼滤波粗浅理解](https://zhuanlan.zhihu.com/p/2101771190717125479) — 短文，重点在“协方差椭圆”和“置信区间”的几何解释，对应第 7 章。
- [【夯实基础】卡尔曼滤波](https://zhuanlan.zhihu.com/p/429383120) — 偏工程实现的中文总结，公式、流程、参数整定都有，适合第 17–22 章的实践部分。
- [用“代价函数”彻底讲透线性卡尔曼滤波](https://zhuanlan.zhihu.com/p/2078232255449847545) — 把 KF 写成最小二乘/代价函数问题，和本书附录 F（统计线性回归）是一条线。
- [怎样才叫真正理解卡尔曼滤波？（问答）](https://www.zhihu.com/question/47559783/answer/2106320068237846204) — 高赞问答，适合检验自己是否只会套公式；碎片时间读。

## 博客

- **★** [CSDN：线性 / 扩展 / 无迹卡尔曼滤波完整总结](https://blog.csdn.net/payphone15423/article/details/134738414) — 一篇覆盖 KF→EKF→UKF 的中文总结，公式齐全，可当第 13–15 章的速查表。
- [华为云：卡尔曼滤波器 1——递归算法（笔记 + 代码）](https://bbs.huaweicloud.com/blogs/detail/297253) — 把“递归”讲得很清楚：为什么不用保存全部历史测量。对应第 3、4 章的 α-β-γ 与一维 KF。
- [阿里云：卡尔曼滤波详细推导](https://developer.aliyun.com/article/1141625) — 从期望、方差推到矩阵形式，推导步骤完整，适合第 7、8 章卡住时逐行对照。
- [公众号：发现了宝藏 kalman filter 学习网站](https://mp.weixin.qq.com/s/QGmX4ygxqpVXjpkl40MBiA) — 介绍 kalmanfilter.net 的使用路径，顺带说明哪些章节免费。

## 交互

- **★** [NovaSolver：卡尔曼滤波器模拟器](https://novasolver.jp/zh/tools/kalman-filter.html) — 网页版可视化：拖动过程噪声/测量噪声，实时看估计曲线与置信区间收缩。学第 5 章“过程噪声”时最直观。
- [西安交大：非线性系统滤波算法（课程页）](http://jpkc.xjtu.edu.cn/info/4818/1273.htm) — 高校课程资源页，EKF/UKF/粒子滤波的讲义线索，适合第 12–14 章之后系统补课。
- [知乎话题：卡尔曼滤波（持续更新）](https://www.zhihu.com/topic/20016366/hot) — 话题页，按热度浏览最新中文讨论；遇到具体实现问题时适合搜索。

## 章节 → 资源对照

### I 卡尔曼滤波器入门（第 1–5 章 · 无需矩阵基础）

- **第 1 章 预测的必要性** — 关键词：跟踪雷达、预测 vs 测量、牛顿运动方程  
  对照：[kalmanfilter.net 官方教程站](https://kalmanfilter.net) · [卡尔曼滤波器详解——从零开始（1）](https://zhuanlan.zhihu.com/p/166342719) · [从零学卡尔曼滤波（1）：为什么要滤波？](https://zhuanlan.zhihu.com/p/2104006878648857899)
- **第 2 章 必备背景知识 I** — 关键词：均值/期望、方差/标准差、正态分布、随机变量  
  对照：[rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · [【夯实基础】卡尔曼滤波](https://zhuanlan.zhihu.com/p/429383120) · [阿里云：卡尔曼滤波详细推导](https://developer.aliyun.com/article/1141625)
- **第 3 章 α–β–γ 滤波器** — 关键词：例1 称金条、例2 匀速飞机、例3 加速飞机、例4 跟踪  
  对照：[卡尔曼滤波器详解——从零开始（1）](https://zhuanlan.zhihu.com/p/166342719) · [华为云：卡尔曼滤波器 1——递归算法（笔记 + 代码）](https://bbs.huaweicloud.com/blogs/detail/297253) · [kalmanfilter.net 官方教程站](https://kalmanfilter.net)
- **第 4 章 一维卡尔曼滤波器** — 关键词：卡尔曼增益、状态更新、协方差更新、例5  
  对照：[KF_notes：从零开始的中文笔记（镜像）](https://raw.gitcode.com/firestrongarch/KF_notes/raw/main/doc/01_kf_notation_basics.md) · [CSDN：线性 / 扩展 / 无迹卡尔曼滤波完整总结](https://blog.csdn.net/payphone15423/article/details/134738414) · [华为云：卡尔曼滤波器 1——递归算法（笔记 + 代码）](https://bbs.huaweicloud.com/blogs/detail/297253)
- **第 5 章 引入过程噪声** — 关键词：过程噪声 Q、预测方差、例6 储罐、例7 加热  
  对照：[rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · [阿里云：卡尔曼滤波详细推导](https://developer.aliyun.com/article/1141625) · [NovaSolver：卡尔曼滤波器模拟器](https://novasolver.jp/zh/tools/kalman-filter.html)

### II 多变量卡尔曼滤波器（第 6–9 章 · 矩阵形式）

- **第 6 章 前言：从一维到多维** — 关键词：状态向量、矩阵记号  
  对照：[rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · [用“代价函数”彻底讲透线性卡尔曼滤波](https://zhuanlan.zhihu.com/p/2078232255449847545)
- **第 7 章 必备背景知识 II** — 关键词：矩阵运算、期望代数、多元正态、协方差椭圆  
  对照：[rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · [阿里云：卡尔曼滤波详细推导](https://developer.aliyun.com/article/1141625) · [卡尔曼滤波粗浅理解](https://zhuanlan.zhihu.com/p/2101771190717125479)
- **第 8 章 卡尔曼滤波器方程推导** — 关键词：状态外推、协方差外推、卡尔曼增益、更新方程  
  对照：[阿里云：卡尔曼滤波详细推导](https://developer.aliyun.com/article/1141625) · [用“代价函数”彻底讲透线性卡尔曼滤波](https://zhuanlan.zhihu.com/p/2078232255449847545) · [KF_notes：从零开始的中文笔记（镜像）](https://raw.gitcode.com/firestrongarch/KF_notes/raw/main/doc/01_kf_notation_basics.md)
- **第 9 章 多变量卡尔曼滤波器示例** — 关键词：例9 车辆位置、例10 火箭高度、数值示例  
  对照：[rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · [CSDN：线性 / 扩展 / 无迹卡尔曼滤波完整总结](https://blog.csdn.net/payphone15423/article/details/134738414) · [IremOztimur / AI4Robotics](https://github.com/IremOztimur/AI4Robotics)

### III 非线性卡尔曼滤波器（第 10–16 章 · EKF / UKF）

- **第 10 章 前言：非线性从哪来** — 关键词：非线性系统、高斯假设  
  对照：[rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · [【夯实基础】卡尔曼滤波](https://zhuanlan.zhihu.com/p/429383120)
- **第 11 章 必备背景知识 III** — 关键词：雅可比矩阵、泰勒展开、线性化  
  对照：[rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · [【夯实基础】卡尔曼滤波](https://zhuanlan.zhihu.com/p/429383120) · [阿里云：卡尔曼滤波详细推导](https://developer.aliyun.com/article/1141625)
- **第 12 章 非线性问题** — 关键词：非线性函数传播、分布变形  
  对照：[【夯实基础】卡尔曼滤波](https://zhuanlan.zhihu.com/p/429383120) · [彻底搞懂卡尔曼滤波：预测和测量都不准，为什么融合更准？](https://zhuanlan.zhihu.com/p/2091643639852175811)
- **第 13 章 扩展卡尔曼滤波器（EKF）** — 关键词：雅可比 F/H、例11 雷达、例12 车辆  
  对照：[rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · [CSDN：线性 / 扩展 / 无迹卡尔曼滤波完整总结](https://blog.csdn.net/payphone15423/article/details/134738414) · [西安交大：非线性系统滤波算法（课程页）](http://jpkc.xjtu.edu.cn/info/4818/1273.htm)
- **第 14 章 无迹卡尔曼滤波器（UKF）** — 关键词：sigma 点、无迹变换、例13/14  
  对照：[rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · [NovaSolver：卡尔曼滤波器模拟器](https://novasolver.jp/zh/tools/kalman-filter.html) · [CSDN：线性 / 扩展 / 无迹卡尔曼滤波完整总结](https://blog.csdn.net/payphone15423/article/details/134738414)
- **第 15 章 非线性滤波器比较** — 关键词：EKF vs UKF、精度/代价  
  对照：[CSDN：线性 / 扩展 / 无迹卡尔曼滤波完整总结](https://blog.csdn.net/payphone15423/article/details/134738414) · [彻底搞懂卡尔曼滤波：预测和测量都不准，为什么融合更准？](https://zhuanlan.zhihu.com/p/2091643639852175811)
- **第 16 章 结论** — 关键词：选型、实践建议  
  对照：[彻底搞懂卡尔曼滤波：预测和测量都不准，为什么融合更准？](https://zhuanlan.zhihu.com/p/2091643639852175811) · [怎样才叫真正理解卡尔曼滤波？（问答）](https://www.zhihu.com/question/47559783/answer/2106320068237846204)

### IV 卡尔曼滤波器实践（第 17–22 章 · 工程落地）

- **第 17 章 传感器融合** — 关键词：多传感器、融合架构  
  对照：[rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · [IremOztimur / AI4Robotics](https://github.com/IremOztimur/AI4Robotics) · [mfkiwl / Navigation-Learning：Kalman 滤波课程笔记](https://github.com/mfkiwl/Navigation-Learning/tree/main/%E8%AF%BE%E7%A8%8B%E5%AD%A6%E4%B9%A0%EF%BC%9AKalman%E6%BB%A4%E6%B3%A2)
- **第 18 章 变化的测量误差** — 关键词：R 随场景变化、自适应  
  对照：[rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · [华为云：卡尔曼滤波器 1——递归算法（笔记 + 代码）](https://bbs.huaweicloud.com/blogs/detail/297253)
- **第 19 章 处理缺失测量** — 关键词：丢包、只预测不更新  
  对照：[rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · [华为云：卡尔曼滤波器 1——递归算法（笔记 + 代码）](https://bbs.huaweicloud.com/blogs/detail/297253)
- **第 20 章 处理离群值** — 关键词：异常检测、门限/鲁棒  
  对照：[rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · [IremOztimur / AI4Robotics](https://github.com/IremOztimur/AI4Robotics)
- **第 21 章 卡尔曼滤波器初始化** — 关键词：P0 选取、收敛速度  
  对照：[rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · [西安交大：非线性系统滤波算法（课程页）](http://jpkc.xjtu.edu.cn/info/4818/1273.htm)
- **第 22 章 卡尔曼滤波器开发流程** — 关键词：建模、仿真、评估  
  对照：[mfkiwl / Navigation-Learning：Kalman 滤波课程笔记](https://github.com/mfkiwl/Navigation-Learning/tree/main/%E8%AF%BE%E7%A8%8B%E5%AD%A6%E4%B9%A0%EF%BC%9AKalman%E6%BB%A4%E6%B3%A2) · [IremOztimur / AI4Robotics](https://github.com/IremOztimur/AI4Robotics) · [rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python)

### V 附录（A–H · 数学补丁）

- **第 A 章 方差的期望** — 关键词：E[(X−μ)²]  
  对照：[阿里云：卡尔曼滤波详细推导](https://developer.aliyun.com/article/1141625) · [rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python)
- **第 B 章 置信区间** — 关键词：z 分数、正态表  
  对照：[rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · [卡尔曼滤波粗浅理解](https://zhuanlan.zhihu.com/p/2101771190717125479)
- **第 C 章 线性动态系统建模** — 关键词：状态空间、微分方程、单摆  
  对照：[rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · [阿里云：卡尔曼滤波详细推导](https://developer.aliyun.com/article/1141625)
- **第 D 章 矩阵乘积迹的导数** — 关键词：矩阵微积分  
  对照：[阿里云：卡尔曼滤波详细推导](https://developer.aliyun.com/article/1141625) · [rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python)
- **第 E 章 单摆运动仿真** — 关键词：非线性模型、仿真  
  对照：[rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · [IremOztimur / AI4Robotics](https://github.com/IremOztimur/AI4Robotics)
- **第 F 章 统计线性回归** — 关键词：最小二乘、拟合  
  对照：[用“代价函数”彻底讲透线性卡尔曼滤波](https://zhuanlan.zhihu.com/p/2078232255449847545) · [rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python)
- **第 G 章 一元高斯 PDF 之积** — 关键词：配方、信息量  
  对照：[rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · [阿里云：卡尔曼滤波详细推导](https://developer.aliyun.com/article/1141625)
- **第 H 章 多元高斯 PDF 之积** — 关键词：矩阵配方  
  对照：[rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · [阿里云：卡尔曼滤波详细推导](https://developer.aliyun.com/article/1141625)

---

*链接均为公开资源，版权归原作者；如遇知乎/公众号需登录，属正常现象。*

