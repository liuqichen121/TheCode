---
chapter: F
part: V
title: 统计线性回归
pdf_page: 415
status: 未开始
tags: [kalman/章节, kalman/附录, kalman/部分五]
---

# 附录 F　统计线性回归

> [!abstract] 一句话
> 用“最小均方误差”把非线性函数近似成线性：$y\approx a+bx$，这就是 UKF/线性化的统计视角。

[[卡尔曼滤波器-中文译版.pdf#page=415|📖 译版 p.415]]　·　[[00 首页]]　·　[[02 资源库]]

## 核心公式

$$\hat{y}=a+b\hat{x},\quad b=\frac{\operatorname{Cov}(x,y)}{\operatorname{Var}(x)}$$

## 知识点

- 线性回归与最小二乘。
- 统计线性化（SLR）。
- 与 EKF 线性化的区别。

## 关联概念

[[雅可比矩阵]] · [[无迹变换与 sigma 点]] · [[卡尔曼增益]]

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

- [ ] SLR 与泰勒一阶展开的本质区别？

## 学习清单

- [ ] 读完本章（译版对照）
- [ ] 合上书，自己推一遍核心公式
- [ ] 对照 1–2 篇外部笔记，补齐盲点
- [ ] 做一个数值/代码小实验
- [ ] 能不看书画出流程或讲给别人听

## 外部对照

- [用“代价函数”彻底讲透线性卡尔曼滤波](https://zhuanlan.zhihu.com/p/2078232255449847545) · 把 KF 写成最小二乘/代价函数问题，与附录 F 是一条线。
- [rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · 公认最好的免费交互教材（Jupyter），从高斯讲到 UKF、粒子滤波。

---
← [[附录E 单摆运动仿真|附录 E 单摆运动仿真]] ｜ [[附录G 一元高斯PDF之积|附录 G 一元高斯 PDF 之积]] →
