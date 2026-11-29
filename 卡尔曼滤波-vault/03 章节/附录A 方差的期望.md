---
chapter: A
part: V
title: 方差的期望
pdf_page: 379
status: 未开始
tags: [kalman/章节, kalman/附录, kalman/部分五]
---

# 附录 A　方差的期望

> [!abstract] 一句话
> $E[(X-\mu)^2]=E[X^2]-\mu^2$ 的推导。

[[卡尔曼滤波器-中文译版.pdf#page=379|📖 译版 p.379]]　·　[[00 首页]]　·　[[02 资源库]]

## 核心公式

$$\operatorname{Var}(X)=E[X^2]-\left(E[X]\right)^2$$

## 知识点

- 期望的线性性。
- 方差与二阶矩的关系。

## 关联概念

[[高斯分布]]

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

- [ ] 这个恒等式在推导协方差更新时用在哪？

## 学习清单

- [ ] 读完本章（译版对照）
- [ ] 合上书，自己推一遍核心公式
- [ ] 对照 1–2 篇外部笔记，补齐盲点
- [ ] 做一个数值/代码小实验
- [ ] 能不看书画出流程或讲给别人听

## 外部对照

- [阿里云：卡尔曼滤波详细推导](https://developer.aliyun.com/article/1141625) · 从期望、方差推到矩阵形式，步骤完整。
- [rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · 公认最好的免费交互教材（Jupyter），从高斯讲到 UKF、粒子滤波。

---
← [[第22章 卡尔曼滤波器开发流程|第 22 章 卡尔曼滤波器开发流程]] ｜ [[附录B 置信区间|附录 B 置信区间]] →
