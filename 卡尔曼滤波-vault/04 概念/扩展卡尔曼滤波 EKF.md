---
title: 扩展卡尔曼滤波 EKF
english: Extended Kalman Filter
tags: [kalman/概念]
---

# 扩展卡尔曼滤波 EKF

> [!definition] 定义
> 用一阶泰勒展开把非线性模型局部线性化，再用 KF 公式；用雅可比矩阵代替 F、H。

## 公式

$$F_n=\left.\frac{\partial f}{\partial x}\right|_{\hat{x}_{n,n}},\qquad H_n=\left.\frac{\partial h}{\partial x}\right|_{\hat{x}_{n+1,n}}$$

## 直觉

在估计点附近“假装系统是线性的”。

## 常见误区

> [!warning] 注意
> 强非线性或初值差时线性化误差大，可能发散。

## 相关

[[雅可比矩阵]] · [[无迹卡尔曼滤波 UKF]] · [[非线性问题]]

## 出现章节

[[第10章 前言-非线性从哪来|10]] · [[第11章 必备背景知识 III|11]] · [[第12章 非线性问题|12]] · [[第13章 扩展卡尔曼滤波器-EKF|13]] · [[第15章 非线性滤波器比较|15]] · [[附录E 单摆运动仿真|E]]
