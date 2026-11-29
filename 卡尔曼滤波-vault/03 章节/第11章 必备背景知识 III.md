---
chapter: 11
part: III
title: 必备背景知识 III
pdf_page: 223
status: 未开始
tags: [kalman/章节, kalman/第11章, kalman/部分三]
---

# 第 11 章　必备背景知识 III

> [!abstract] 一句话
> 一阶泰勒展开 + 雅可比矩阵 = EKF 的全部数学。

[[卡尔曼滤波器-中文译版.pdf#page=223|📖 译版 p.223]]　·　[[00 首页]]　·　[[02 资源库]]

## 核心公式

$$f(\mathbf{x})\approx f(\hat{\mathbf{x}})+J(\hat{\mathbf{x}})(\mathbf{x}-\hat{\mathbf{x}})$$

## 知识点

- 泰勒展开：$f(x)\approx f(x_0)+f'(x_0)(x-x_0)$。
- 雅可比矩阵：多元函数的偏导矩阵。
- 在“当前估计点”处线性化。

## 关联概念

[[雅可比矩阵]] · [[扩展卡尔曼滤波 EKF]]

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

- [ ] 为什么必须在估计点而不是真值点线性化？
- [ ] 雅可比矩阵的维度由什么决定？

## 学习清单

- [ ] 读完本章（译版对照）
- [ ] 合上书，自己推一遍核心公式
- [ ] 对照 1–2 篇外部笔记，补齐盲点
- [ ] 做一个数值/代码小实验
- [ ] 能不看书画出流程或讲给别人听

## 外部对照

- [rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · 公认最好的免费交互教材（Jupyter），从高斯讲到 UKF、粒子滤波。
- [【夯实基础】卡尔曼滤波](https://zhuanlan.zhihu.com/p/429383120) · 偏工程实现的中文总结：公式、流程、参数整定。
- [阿里云：卡尔曼滤波详细推导](https://developer.aliyun.com/article/1141625) · 从期望、方差推到矩阵形式，步骤完整。

---
← [[第10章 前言-非线性从哪来|第 10 章 前言：非线性从哪来]] ｜ [[第12章 非线性问题|第 12 章 非线性问题]] →
