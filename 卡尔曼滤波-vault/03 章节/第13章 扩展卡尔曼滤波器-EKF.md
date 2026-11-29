---
chapter: 13
part: III
title: 扩展卡尔曼滤波器（EKF）
pdf_page: 237
status: 未开始
tags: [kalman/章节, kalman/第13章, kalman/部分三]
---

# 第 13 章　扩展卡尔曼滤波器（EKF）

> [!abstract] 一句话
> 在估计点线性化：用雅可比 $F_n$、$H_n$ 替换常数矩阵。

[[卡尔曼滤波器-中文译版.pdf#page=237|📖 译版 p.237]]　·　[[00 首页]]　·　[[02 资源库]]

## 核心公式

$$F_n=\frac{\partial f}{\partial \mathbf{x}}\Big|_{\hat{\mathbf{x}}_{n,n}},\quad H_n=\frac{\partial h}{\partial \mathbf{x}}\Big|_{\hat{\mathbf{x}}_{n+1,n}}$$

$$K_n=P_n^{-}H_n^{\top}\left(H_nP_n^{-}H_n^{\top}+R_n\right)^{-1}$$

## 知识点

- EKF 五方程：外推、协方差外推、增益、更新、协方差更新。
- 例 11 雷达跟踪、例 12 车辆。
- EKF 的陷阱：初值、强非线性、协方差非正定。

## 关联概念

[[扩展卡尔曼滤波 EKF]] · [[雅可比矩阵]] · [[非线性问题]]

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

- [ ] EKF 与 KF 的方程差在哪几个矩阵？
- [ ] 为什么 EKF 可能发散？

## 学习清单

- [ ] 读完本章（译版对照）
- [ ] 合上书，自己推一遍核心公式
- [ ] 对照 1–2 篇外部笔记，补齐盲点
- [ ] 做一个数值/代码小实验
- [ ] 能不看书画出流程或讲给别人听

## 外部对照

- [rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · 公认最好的免费交互教材（Jupyter），从高斯讲到 UKF、粒子滤波。
- [CSDN：线性 / 扩展 / 无迹卡尔曼滤波完整总结](https://blog.csdn.net/payphone15423/article/details/134738414) · 覆盖 KF→EKF→UKF 的中文总结，公式齐全，可当速查表。
- [西安交大：非线性系统滤波算法（课程页）](http://jpkc.xjtu.edu.cn/info/4818/1273.htm) · 高校课程资源，EKF/UKF/粒子滤波讲义线索。

---
← [[第12章 非线性问题|第 12 章 非线性问题]] ｜ [[第14章 无迹卡尔曼滤波器-UKF|第 14 章 无迹卡尔曼滤波器（UKF）]] →
