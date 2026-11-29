---
chapter: E
part: V
title: 单摆运动仿真
pdf_page: 411
status: 未开始
tags: [kalman/章节, kalman/附录, kalman/部分五]
---

# 附录 E　单摆运动仿真

> [!abstract] 一句话
> 非线性单摆：$\ddot{\theta}=-\frac{g}{L}\sin\theta$，用作 EKF/UKF 的试验台。

[[卡尔曼滤波器-中文译版.pdf#page=411|📖 译版 p.411]]　·　[[00 首页]]　·　[[02 资源库]]

## 核心公式

$$\ddot{\theta}=-\frac{g}{L}\sin\theta-\frac{b}{mL^2}\dot{\theta}$$

## 知识点

- 非线性状态方程。
- 数值积分（欧拉/RK4）。
- 线性化与 sigma 点对比。

## 关联概念

[[非线性问题]] · [[扩展卡尔曼滤波 EKF]] · [[无迹卡尔曼滤波 UKF]]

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

- [ ] 小角度近似下它退化成什么？

## 学习清单

- [ ] 读完本章（译版对照）
- [ ] 合上书，自己推一遍核心公式
- [ ] 对照 1–2 篇外部笔记，补齐盲点
- [ ] 做一个数值/代码小实验
- [ ] 能不看书画出流程或讲给别人听

## 外部对照

- [rlabbe / Kalman-and-Bayesian-Filters-in-Python](https://github.com/rlabbe/Kalman-and-Bayesian-Filters-in-Python) · 公认最好的免费交互教材（Jupyter），从高斯讲到 UKF、粒子滤波。
- [IremOztimur / AI4Robotics](https://github.com/IremOztimur/AI4Robotics) · 机器人方向 KF/EKF/SLAM 实现，带交互可视化。

---
← [[附录D 矩阵乘积迹的导数|附录 D 矩阵乘积迹的导数]] ｜ [[附录F 统计线性回归|附录 F 统计线性回归]] →
