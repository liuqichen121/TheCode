---
chapter: G
part: V
title: 一元高斯 PDF 之积
pdf_page: 421
status: 未开始
tags: [kalman/章节, kalman/附录, kalman/部分五]
---

# 附录 G　一元高斯 PDF 之积

> [!abstract] 一句话
> 两个高斯相乘还是高斯：均值按精度加权，方差取倒数相加。

[[卡尔曼滤波器-中文译版.pdf#page=421|📖 译版 p.421]]　·　[[00 首页]]　·　[[02 资源库]]

## 核心公式

$$\frac{1}{\sigma^2}=\frac{1}{\sigma_1^2}+\frac{1}{\sigma_2^2},\qquad \mu=\sigma^2\left(\frac{\mu_1}{\sigma_1^2}+\frac{\mu_2}{\sigma_2^2}\right)$$

## 知识点

- 配方推导。
- 信息量形式。

## 关联概念

[[高斯分布]] · [[卡尔曼增益]]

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

- [ ] 这解释了 KF 的哪一步？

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
← [[附录F 统计线性回归|附录 F 统计线性回归]] ｜ [[附录H 多元高斯PDF之积|附录 H 多元高斯 PDF 之积]] →
