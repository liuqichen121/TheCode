---
chapter: C
part: V
title: 线性动态系统建模
pdf_page: 391
status: 未开始
tags: [kalman/章节, kalman/附录, kalman/部分五]
---

# 附录 C　线性动态系统建模

> [!abstract] 一句话
> 从微分方程到状态空间：$\dot{x}=Ax+Bu$ 离散化为 $x_{k+1}=Fx_k+Bu_k$。

[[卡尔曼滤波器-中文译版.pdf#page=391|📖 译版 p.391]]　·　[[00 首页]]　·　[[02 资源库]]

## 核心公式

$$\dot{\mathbf{x}}=A\mathbf{x}+Bu\ \Rightarrow\ \mathbf{x}_{k+1}=F\mathbf{x}_k+Bu_k,\quad F=e^{A\Delta t}$$

## 知识点

- 状态空间表示。
- 连续→离散（矩阵指数）。
- 单摆/弹簧-阻尼例子。

## 关联概念

[[状态转移矩阵 F]] · [[状态与状态向量]]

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

- [ ] 为什么 F 是矩阵指数而不是 $I+A\Delta t$？

## 学习清单

- [ ] 读完本章（译版对照）
- [ ] 合上书，自己推一遍核心公式
- [ ] 对照 1–2 篇外部笔记，补齐盲点
- [ ] 做一个数值/代码小实验
- [ ] 能不看书画出流程或讲给别人听

## 外部对照

- [rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · 公认最好的免费交互教材（Jupyter），从高斯讲到 UKF、粒子滤波。
- [阿里云：卡尔曼滤波详细推导](https://developer.aliyun.com/article/1141625) · 从期望、方差推到矩阵形式，步骤完整。

---
← [[附录B 置信区间|附录 B 置信区间]] ｜ [[附录D 矩阵乘积迹的导数|附录 D 矩阵乘积迹的导数]] →
