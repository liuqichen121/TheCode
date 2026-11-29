---
chapter: 14
part: III
title: 无迹卡尔曼滤波器（UKF）
pdf_page: 283
status: 未开始
tags: [kalman/章节, kalman/第14章, kalman/部分三]
---

# 第 14 章　无迹卡尔曼滤波器（UKF）

> [!abstract] 一句话
> 不线性化函数，而是用 2n+1 个 sigma 点穿过函数再重构分布。

[[卡尔曼滤波器-中文译版.pdf#page=283|📖 译版 p.283]]　·　[[00 首页]]　·　[[02 资源库]]

## 核心公式

$$\chi^{(0)}=\hat{x},\quad \chi^{(i)}=\hat{x}\pm\left(\sqrt{(n+\lambda)P}\right)_i$$

$$K=P_{xy}P_y^{-1}$$

## 知识点

- sigma 点选取与权重 $w^{(m)},w^{(c)}$。
- 无迹变换：均值、协方差、互协方差。
- UKF 预测/更新；例 13 雷达、例 14。
- 参数 $\alpha,\beta,\kappa$ 的影响。

## 关联概念

[[无迹卡尔曼滤波 UKF]] · [[无迹变换与 sigma 点]] · [[高斯分布]]

## 我的笔记（手写/推导）

### 一句话结论

> 

### 推导 / 图示

> 手写推导拍照拖进来，或在这里写 LaTeX。

### 数值例子

> 

### 还没懂的问题

- [ ] 

## 自测

- [ ] sigma 点为什么能“代表”整个分布？
- [ ] UKF 的计算量随状态维数如何增长？

## 学习清单

- [ ] 读完本章（译版对照）
- [ ] 合上书，自己推一遍核心公式
- [ ] 对照 1–2 篇外部笔记，补齐盲点
- [ ] 做一个数值/代码小实验
- [ ] 能不看书画出流程或讲给别人听

## 外部对照

- [rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · 公认最好的免费交互教材（Jupyter），从高斯讲到 UKF、粒子滤波。
- [NovaSolver：卡尔曼滤波器模拟器](https://novasolver.jp/zh/tools/kalman-filter.html) · 网页可视化：拖动过程噪声/测量噪声，实时看估计与置信区间。
- [CSDN：线性 / 扩展 / 无迹卡尔曼滤波完整总结](https://blog.csdn.net/payphone15423/article/details/134738414) · 覆盖 KF→EKF→UKF 的中文总结，公式齐全，可当速查表。

---
← [[第13章 扩展卡尔曼滤波器-EKF|第 13 章 扩展卡尔曼滤波器（EKF）]] ｜ [[第15章 非线性滤波器比较|第 15 章 非线性滤波器比较]] →
