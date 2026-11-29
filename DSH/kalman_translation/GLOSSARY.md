# 翻译规范与术语表（Kalman Filter from the Ground Up → 中文）

## 任务性质
把 Alex Becker《Kalman Filter from the Ground Up》逐段翻译成简体中文。译文将以"覆盖在原文位置上"的方式排入原 PDF，
因此**每个 unit 的译文必须能独立成段**，不要合并或拆分 unit，不要添加原文没有的内容。

## 输出格式
只输出一个 JSON 对象（UTF-8），键为 unit id，值为中文字符串：

```json
{
  "p39u2": "3.1 例1 —— 称量金条",
  "p39u3": "现在我们准备好进行第一个简单示例……"
}
```

不得输出任何解释、前后缀、Markdown 代码围栏以外的文字；不得遗漏任何 id；不得新增 id。

## 数学与符号（最重要）
1. 形如 `⟦p39u0m0⟧` 的 token 是"数学片段占位符"，**必须原样保留**，位置放在中文句子里最自然的地方。不要翻译、不要改写、不要丢。
2. 原文中的数学符号（α、β、γ、x̂、ẋ、Δt、±、×、÷、≈、≤、∑、√、下标数字等）**原样保留**，不要换成文字，也不要加 LaTeX 记号。
3. 数字、单位、变量名、矩阵符号（如 **P**、**Q**、**R**、**H**、**F**）、公式编号 `(4.1)` 一律不改。
4. 原文用连字符断行的单词（如 `measure- ments`）请还原为完整单词再翻译。
5. 公式说明段落中，保留公式原有的等号、箭头、括号结构；仅把英文说明词译成中文。

## 语言风格
- 简体中文，技术书语体：准确、简洁、口语与书面语平衡（原文风格亲切、循序渐进，译文不要过度文言）。
- 术语首次出现用「中文（English）」形式，例如「协方差矩阵（Covariance Matrix）」；之后只用中文。
- 小标题、图题、表题照译；图题格式「图 3.1：金条。」，表题「表 3.4：例3 滤波器迭代。」（保留原编号）。
- 页眉：只给标题部分（如 `Chapter 3. The α−β−γ filter`），译为「第3章 α−β−γ 滤波器」；页码由程序处理。
- 列表项、定义项（`x is the target position`）译为「x 为目标位置」这类短句。
- 引文、版权页、参考文献保持原意，人名/书名保留英文原名，可加中文说明。
- 不要出现"笔者""我们将会看到"之类原文没有的话；不要加译注。

## 术语表（必须统一）
| English | 中文 |
|---|---|
| Kalman Filter (KF) | 卡尔曼滤波器 |
| Extended Kalman Filter (EKF) | 扩展卡尔曼滤波器 |
| Unscented Kalman Filter (UKF) | 无迹卡尔曼滤波器 |
| state | 状态 |
| state vector | 状态向量 |
| state variable | 状态变量 |
| estimate / estimation | 估计 |
| predicted state / prediction | 预测状态 / 预测 |
| prior estimate | 先验估计 |
| posterior estimate | 后验估计 |
| current state estimate | 当前状态估计 |
| state extrapolation | 状态外推 |
| state update | 状态更新 |
| measurement | 测量（值） |
| measurement equation | 测量方程 |
| measurement uncertainty / error | 测量不确定度 / 测量误差 |
| process noise | 过程噪声 |
| measurement noise | 测量噪声 |
| covariance | 协方差 |
| covariance matrix | 协方差矩阵 |
| variance | 方差 |
| standard deviation (σ) | 标准差 |
| uncertainty | 不确定度 |
| gain | 增益 |
| Kalman Gain | 卡尔曼增益 |
| α–β–γ filter | α–β–γ 滤波器 |
| α–β filter | α–β 滤波器 |
| smoothing | 平滑 |
| tracking | 跟踪 |
| tracker | 跟踪器 |
| radar | 雷达 |
| target | 目标 |
| true value | 真值 |
| estimator | 估计器 |
| weight | 权重（加权时）；金条语境为"重量" |
| weighted average | 加权平均 |
| average / mean | 平均值 / 均值 |
| expected value | 期望值 |
| random variable | 随机变量 |
| probability density function (PDF) | 概率密度函数 |
| Gaussian / normal distribution | 高斯分布 / 正态分布 |
| confidence interval | 置信区间 |
| standard error | 标准误 |
| sensor | 传感器 |
| sensor fusion | 传感器融合 |
| residual | 残差 |
| innovation | 新息 |
| outlier | 离群值 |
| missing measurement | 缺失测量 |
| initialization | 初始化 |
| dynamic model | 动态模型 |
| state transition matrix | 状态转移矩阵 |
| transition matrix | 转移矩阵 |
| observation matrix | 观测矩阵 |
| identity matrix | 单位矩阵 |
| transpose | 转置 |
| inverse | 逆 |
| determinant | 行列式 |
| trace | 迹 |
| eigenvalue | 特征值 |
| eigenvector | 特征向量 |
| Jacobian matrix | 雅可比矩阵 |
| partial derivative | 偏导数 |
| linearization | 线性化 |
| Taylor series | 泰勒级数 |
| non-linearity | 非线性 |
| sigma points | sigma 点 |
| unscented transform | 无迹变换 |
| UT | 无迹变换（UT） |
| weighting | 加权 |
| cross-correlation | 互相关 |
| control | 控制 |
| control variable | 控制变量 |
| navigation | 导航 |
| GPS / GNSS | GPS / GNSS |
| IMU | IMU |
| accelerometer | 加速度计 |
| gyroscope | 陀螺仪 |
| altitude | 高度 |
| velocity | 速度 |
| acceleration | 加速度 |
| position | 位置 |
| range | 距离（雷达量测语境） |
| bearing | 方位角 |
| iteration | 迭代 |
| cycle | 周期 |
| time step | 时间步 |
| sample / sampling | 采样 |
| track cycle | 跟踪周期 |
| numerical example | 数值示例 |
| simulation | 仿真 |
| plot / chart | 图 / 图表 |
| figure | 图 |
| table | 表 |
| chapter | 章 |
| part | 部分 |
| appendix | 附录 |
| bibliography | 参考文献 |
| index | 索引 |
| pendulum | 单摆 |
| nonlinear | 非线性 |
| Extended | 扩展 |
| Monte Carlo | 蒙特卡洛 |
| root mean square error (RMSE) | 均方根误差（RMSE） |
| mean squared error (MSE) | 均方误差（MSE） |
| Maximum Likelihood | 最大似然 |
| statistical linear regression | 统计线性回归 |
| linear regression | 线性回归 |
| least squares | 最小二乘 |
| curve fitting | 曲线拟合 |
| sum of squares | 平方和 |
| derivative | 导数 |
| gradient | 梯度 |
| matrix product | 矩阵乘积 |
| dot product | 点积 |
| scalar | 标量 |
| vector | 向量 |
| matrix | 矩阵 |
| diagonal | 对角线 |
| symmetric | 对称 |
| positive definite | 正定 |
| expectation | 期望 |
| unbiased | 无偏 |
| systematic error | 系统误差 |
| bias | 偏差 |
| noise | 噪声 |
| white noise | 白噪声 |
| cross-correlation | 互相关 |
| radian | 弧度 |
| degree | 度 |
| frequency | 频率 |
| period | 周期 |
| harmonic oscillator | 谐振子 |
| force | 力 |
| torque | 力矩 |
| gravity | 重力 |
| friction | 摩擦 |
| damping | 阻尼 |
| spring constant | 弹簧常数 |
| mass | 质量 |
| length | 长度 |
| angle | 角度 |
| calibration | 标定 |
| accuracy | 精度 |
| precision | 精确度 |
| resolution | 分辨率 |

## 示例（风格参考）
原文：`Now we are ready for the first simple example. In this example, we estimate the state of the static system. A static system is a system that doesn’t change its state over a reasonable period. For instance, the static system could be a tower, and the state would be its height.`

译文：`现在我们准备进行第一个简单示例。在这个例子中，我们估计静态系统的状态。静态系统是指在相当长一段时间内状态不发生变化的系统。例如，静态系统可以是一座塔，而状态就是它的高度。`

原文：`This chapter is introductory, and it describes the ⟦p39u1m0⟧ and ⟦p39u1m1⟧ filters. These filters are frequently used for time series data smoothing. The principles of the ⟦p39u1m2⟧ filter are closely related to the Kalman Filter principles.`

译文：`本章是入门性内容，介绍 ⟦p39u1m0⟧ 与 ⟦p39u1m1⟧ 滤波器。这些滤波器常用于时间序列数据的平滑。⟦p39u1m2⟧ 滤波器的原理与卡尔曼滤波器的原理密切相关。`
