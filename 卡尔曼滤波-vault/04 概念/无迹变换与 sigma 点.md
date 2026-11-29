---
title: 无迹变换与 sigma 点
english: Unscented Transform / Sigma Points
tags: [kalman/概念]
---

# 无迹变换与 sigma 点

> [!definition] 定义
> 不线性化函数，而是选一组确定性采样点（sigma 点）穿过非线性函数，再加权重构均值和协方差。

## 公式

$$\chi^{(0)}=\hat{x},\quad \chi^{(i)}=\hat{x}\pm\left(\sqrt{(n+\lambda)P}\right)_i,\quad \hat{y}=\sum_i w_i^{(m)}g(\chi^{(i)})$$

## 直觉

“用一小组点代表整个分布”，比线性化更准。

## 常见误区

> [!warning] 注意
> 权重/尺度参数（α、β、κ）选不好会导致协方差非正定。

## 相关

[[无迹卡尔曼滤波 UKF]] · [[高斯分布]]

## 出现章节

[[第14章 无迹卡尔曼滤波器-UKF|14]] · [[附录F 统计线性回归|F]]
