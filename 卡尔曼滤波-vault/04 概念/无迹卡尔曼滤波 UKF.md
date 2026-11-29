---
title: 无迹卡尔曼滤波 UKF
english: Unscented Kalman Filter
tags: [kalman/概念]
---

# 无迹卡尔曼滤波 UKF

> [!definition] 定义
> 用无迹变换传播 sigma 点，避免求雅可比；精度通常高于 EKF，代价是计算量更大。

## 公式

$$P_{xy}=\sum_i w_i^{(c)}\left(\chi^{(i)}-\hat{x}\right)\left(\gamma^{(i)}-\hat{y}\right)^{\top},\quad K=P_{xy}P_y^{-1}$$

## 直觉

不近似函数，只近似分布。

## 常见误区

> [!warning] 注意
> 状态维数高时 sigma 点数量为 2n+1，计算量上升。

## 相关

[[无迹变换与 sigma 点]] · [[扩展卡尔曼滤波 EKF]] · [[非线性问题]]

## 出现章节

[[第10章 前言-非线性从哪来|10]] · [[第12章 非线性问题|12]] · [[第14章 无迹卡尔曼滤波器-UKF|14]] · [[第15章 非线性滤波器比较|15]] · [[附录E 单摆运动仿真|E]]
