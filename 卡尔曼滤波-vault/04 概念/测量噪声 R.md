---
title: 测量噪声 R
english: Measurement Noise Covariance
tags: [kalman/概念]
---

# 测量噪声 R

> [!definition] 定义
> 传感器自身的噪声方差（或协方差矩阵），通常来自数据手册或标定。

## 公式

$$R=\sigma^2 \quad\text{或}\quad R=\operatorname{diag}(\sigma_1^2,\dots)$$

## 直觉

$R$ 越大，增益越小，滤波越平滑但越迟钝。

## 常见误区

> [!warning] 注意
> 用“理论精度”代替实际噪声；实际常受环境影响。

## 相关

[[卡尔曼增益]] · [[过程噪声 Q]]

## 出现章节

[[第05章 引入过程噪声|5]] · [[第17章 传感器融合|17]] · [[第18章 变化的测量误差|18]]
