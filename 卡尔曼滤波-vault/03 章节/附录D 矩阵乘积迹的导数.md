---
chapter: D
part: V
title: 矩阵乘积迹的导数
pdf_page: 407
status: 未开始
tags: [kalman/章节, kalman/附录, kalman/部分五]
---

# 附录 D　矩阵乘积迹的导数

> [!abstract] 一句话
> $\partial\operatorname{tr}(AB)/\partial A=B^{\top}$：推导增益时的关键一步。

[[卡尔曼滤波器-中文译版.pdf#page=407|📖 译版 p.407]]　·　[[00 首页]]　·　[[02 资源库]]

## 核心公式

$$\frac{\partial}{\partial A}\operatorname{tr}(AB)=B^{\top},\qquad \frac{\partial}{\partial A}\operatorname{tr}(ABA^{\top})=2AB$$

## 知识点

- 迹的定义与轮换性。
- 常用矩阵求导公式。

## 关联概念

[[协方差矩阵]]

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

- [ ] 为什么求导后会出现转置？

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
← [[附录C 线性动态系统建模|附录 C 线性动态系统建模]] ｜ [[附录E 单摆运动仿真|附录 E 单摆运动仿真]] →
