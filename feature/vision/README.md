# feature/vision —— 智能车视觉：全局定位 + 目标识别

比赛：第二十二届全国大学生智能汽车竞赛「协作方舟」主控车视觉模块。

本工程的目标：**从摄像头取帧，估计相机在场地的绝对位姿，识别目标玩偶并估计其场地坐标，把结果按 JSON Lines 发出一行一条**。当前是 C++17 可运行原型，已补充独立几何、配置、仿真、目标关联、流水线及定位调度测试；尚未完成实车全局定位、玩偶分类和抓取精度验收。输出的 `confidence` 是启发式质量分数，不是经过标定的正确概率。
地图样式、玩偶样式、接收端口都未定，因此三者全部做成"配置驱动 + 接口抽象"，换实现不动主流程。本目录是本地算法原型；后续按 Cooperative-Ark-Vision 的工程结构集成，并与 Cooperative-Ark 的电控接口对齐，当前 JSON Lines 不是双方已确认的通信协议。

## 0. 规则依据与当前阶段

依据用户提供的[协作方舟比赛任务细则](https://zhuoqing.blog.csdn.net/article/details/171080441)（2026-12-03 阅读，页面标注“编辑状态”）：

| 规则已说明的条件 | 对视觉模块的影响 |
| --- | --- |
| 室内平面场地 3.2 m × 2.4 m，外围蓝布、边界为 5 cm 黄色胶带 | 优先采用已知平面地图定位；边界作为辅助约束，不能单凭颜色确定全局位置 |
| 背景图案在比赛前一个月公布 | 现在用多种代理背景开发，公布后替换地图并采集实拍数据；不可自行修改正式场地图案 |
| 主控车搜索、识别动物种类并抓取 | 最终需要多类别检测/分类，当前统一 `doll` 标签只用于联调 |
| 可以融合背景图像、里程计与 IMU 定位 | 视觉提供绝对位置约束，后续融合补充短时连续性 |
| 主控平台限定 NXP MPU i.MX95 系列 | 桌面端先验证算法，最终在目标板测延迟、内存、温升与推理兼容性 |
| 具体搬运物体种类及放置区域待确定 | 保留类别表、模型和任务区域配置，暂不承诺最终识别率 |

规则未授权在正式场地额外铺设 ArUco/AprilTag；标签后端仅用于实验标定和联调，正式使用需依据后续规则确认。正式地图边界与黄胶带的尺寸口径也应在实测时核对。

**推荐路线：已知背景地图匹配 + LK 跟踪 + 后续里程计/IMU 融合；玩偶采用待训练的轻量多类别检测模型，颜色与模板作为调试基线。** 没有官方背景和玩偶仍然可以完成标定、接口、部署基准及抗干扰测试，但无法提前证明对未知样式的泛化能力。

### 0.1 仓库依据与快照范围

2026-12-03 已读取用户下载的两个 `develop` 分支 ZIP。以下依据归档内实际内容，不代表远端后续提交；归档中的提交标识可用于后续核对版本。

| 仓库 | 本次资料与版本 | 已读取的约定来源 |
| --- | --- | --- |
| [Cooperative-Ark-Vision](https://github.com/deeplatitude/Cooperative-Ark-Vision) | [本地 ZIP](../../../Downloads/Cooperative-Ark-Vision-develop.zip)，`60a42403153591114c71bc495a35edf8a07a16ed` | README、CMakeLists、`.clang-format`、`.gitignore`、`shell/build.sh`、`src/main.cpp` 及完整目录清单 |
| [Cooperative-Ark](https://github.com/deeplatitude/Cooperative-Ark) | [本地 ZIP](../../../Downloads/Cooperative-Ark-develop.zip)，`319089f60a8e95d52bebf659f24652c6441d2f05` | README、`.gitignore` 及完整目录清单 |

两个快照均未包含 AGENTS、CONTRIBUTING、具体协议、消息结构或坐标系定义文档。视觉入口目前只打印工程名称与 OpenCV 版本，大部分模块目录仅有 `.gitkeep`；电控也主要是目录骨架。因此必须区分“仓库明确要求”“本地迁移方案”和“仍待双方确定的接口”，不能把目录占位当成已有实现。

### 0.2 已明确的要求与本地差异

| 来源 | 仓库要求或已有约定 | 本地计划 |
| --- | --- | --- |
| 视觉 README / CMake | Ubuntu、VSCode、C++17、OpenCV 4、CMake、Git/GitHub；CMake 最低 3.10，禁用编译器扩展，默认 Release，开启 `-Wall -Wextra` | 本地已切换 C++17，保留 CMake ≥3.16，因 ArUco API 要求 OpenCV ≥4.7；目录迁移与目标板集成仍待完成 |
| 视觉 `.clang-format` | Google 风格，C++，缩进 2 空格，行宽 100 | 集成代码遵循该配置；当前原型尚未统一格式。补全继续使用 clangd，仓库未要求 Microsoft C/C++ 扩展 |
| 视觉 README | 图像采集、预处理、检测与分类、六自由度位姿估计、视觉全局定位、坐标转换、视觉与电控通信 | 保留全局定位和识别核心，同时补齐预处理、分类、6DoF 输出与通信适配；6DoF 的估计对象需明确，不能把当前二维 pose 当作满足要求 |
| 视觉构建脚本 / CMake | `bash shell/build.sh`，输出 `build/cooperative_ark_vision` | 迁入视觉仓库后保留该入口与产物名称，脚本从自身位置定位仓库根目录；本地仍按第 1 节运行 `vision_node` |
| 电控 README | 主车 NXP i.MX95、从车 NXP MCU；主从车独立开发、独立编译 | 视觉在主车端提供感知结果，主从车不依赖同一个可执行程序；独立维护构建和部署步骤 |
| 电控 README | 算法层与硬件接口层解耦；统一双车通信协议、坐标系、单位和接口规范 | 算法不直接依赖板级串口/UWB 驱动；协议与坐标约定先形成文档，再实现两侧适配 |
| 两个 README | `main` 稳定、`develop` 集成、`feature/*` 开发、`fix/*` 修复；电控还列出 `release/*` | 通过功能/修复分支集成，不能因本地目录名为 `feature/vision` 就认为已经使用功能分支；视觉快照未规定 release 分支 |
| 电控 README | 通过 Pull Request 审查，禁止直接向 main 提交日常开发代码 | 电控变更遵守此要求；本计划同时将 PR 作为跨仓库视觉集成的协作流程，视觉 README 本身仅明确了分支用途 |
| 两个 `.gitignore` | 忽略构建产物、编译数据库、环境和密钥、日志等；视觉另外忽略 datasets/runs/checkpoints | 数据集、训练产物和运行日志不混入源代码提交；模型位于 models，但具体权重分发与版本策略仍需制定 |

视觉骨架目前只链接 OpenCV 的 core/imgproc/imgcodecs/highgui/videoio/calib3d；本地 SIFT、FLANN、光流和 ArUco 还使用 features2d/flann/video/objdetect。集成构建时需要补齐依赖，并明确 ArUco API 对应的最低 OpenCV 版本，不能仅复制源文件后沿用骨架依赖清单。

### 0.3 目录迁移与模块边界（本地计划，尚未迁移）

下表中的目标路径是两个仓库快照内已有的目录；文件分配是本计划提出的迁移方案。各视觉模块按现有 `inc/` 与 `src/` 分开组织头文件和实现。

| 本地能力 | 视觉仓库目标位置 | 职责边界 |
| --- | --- | --- |
| FrameSource | `src/camera/` | 实时相机、回放、输入帧与采集时间 |
| 待补预处理 | `src/image_process/` | 去畸变、缩放、图像质量及掩膜；同步维护内参 |
| Localizer 的地图匹配与光流 | `src/visual_localization/` | 地图定位、跟踪、重定位与质量状态 |
| CameraPose / 位姿求解 | `src/pose_estimation/` | 输出 R/t 或明确定义的 6DoF 位姿；具体对象和表达形式待约定 |
| Geometry / 反投影 | `src/coordinate_transform/` | 相机、车体、场地坐标转换及外参 |
| TargetDetector | `src/object_detection/` | 多实例框、分数和候选类别 |
| 待补类别确认 | `src/object_classification/` | 动物类别确认和不确定性；可复用联合检测模型，不强制使用第二个网络 |
| ResultPublisher 的通信适配 | `src/communication/` | 协议编解码、传输、时序及失效处理；保留日志输出用于调试 |
| Pipeline / 程序启动 | `src/main.cpp` 及后续明确的编排代码 | 组织模块调用；不将底盘控制和搬运任务决策混入检测器 |
| 运行配置 / 标定 / 模型 | `config/`、`calibration/`、`models/` | 分开管理参数、标定版本与模型元信息 |
| 测试 / 构建 / 文档 | `tests/`、`shell/`、`docs/` | 独立几何测试、回放、构建脚本、视觉接口说明 |

电控仓库的 `Main_Robot/`、`Slave_Robot/` 各自包含 APP、Algorithm、BSP、Core、Task、Config 层；本计划将上层感知消费接入主车应用/任务，将硬件收发留在 BSP，公共协议及共享类型放入 `Common/Inc`、`Common/Src`。协议文档优先维护在电控 `docs/shared_docs/`，视觉 `docs/` 引用其版本；电控工程内部设计放在 `docs/project_docs/`。这些文件职责与权威文档位置是拟议对接方案，快照中尚无对应实现。

### 0.4 联调前必须形成的共同约定

电控仓库要求统一接口，但尚未提供具体值。下列内容进入联调前置清单，不能把本地默认值直接视为双方约定：

- **坐标与变换**：场地原点、轴方向、左右手系、车体原点/前向、相机坐标、各外参变换方向；长度、角度、6DoF 旋转表示、角度范围及协方差单位。本地现状见第 6 节，接入时由适配层转换。
- **消息定义**：协议版本、帧号/序号、采集时间、坐标系标识、位姿有效状态、目标 ID、类别表及未知类别、检测与定位质量。需要区分图像检测、目标世界坐标与抓取点，不能用一个 `confidence` 代替全部有效性。
- **传输与时序**：视觉到主车电控采用何种进程/物理链路、是否使用 JSON 或二进制、字段类型/字节序/帧边界、校验、频率、带宽、时钟同步、超时和断连恢复。主从车协议与视觉输入的关系也需明确；不预设视觉直接控制从车。
- **任务归属**：视觉负责观测和估计，电控负责运动、抓取与搬运决策；由任务侧确认抓取/搬运状态，并明确视觉账本如何接收反馈。
- **验收样例**：两仓库固定同一协议版本与样例数据，验证编码/解码往返、单位/坐标转换、过期位姿、未知类别、重复消息和重启行为。只跑通本地 stdout/UDP 不代表跨仓库通信验收完成。

当前二维定位不替代仓库要求的六自由度位姿估计。相机的 6DoF、车体平面位姿与玩偶抓取位姿分别描述；对柔性毛绒玩偶，在目标模型和姿态定义未定前，不承诺由单个检测框恢复其完整 6DoF。

以下目录树描述**当前原型**，并非视觉仓库的最终工程结构。

```text
feature/vision
├── CMakeLists.txt
├── config/vision.json      所有可调参数（含待定项）
├── h/                      头文件
│   ├── VisionConfig.h      配置结构 + JSON 读取
│   ├── Geometry.h          位姿/内参/平面单应分解
│   ├── FrameSource.h       取帧抽象（摄像头 / 视频 / 合成）
│   ├── Localizer.h         定位模块接口 + 两个后端
│   ├── TargetDetector.h    识别模块接口 + 两个后端
│   ├── ResultPublisher.h   结果发放抽象（stdout / 文件 / UDP）
│   ├── Pipeline.h          取帧→定位→识别→账本→发放
│   ├── SyntheticScene.h    合成场景（无摄像头自测）
│   └── Log.h
├── cpp/                    与 h/ 一一对应的实现 + main.cpp
└── tests/vision_tests.cpp   独立几何与运行行为回归测试
```

## 1. 编译与自测

```bash
cd feature/vision
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j8

# 无摄像头、无显示器即可验证整条链路（合成场地 + 已知真值）
./build/vision_node --selftest 20
ctest --test-dir build --output-on-failure
```

原 README 记录的合成自测结果（OpenCV 4.10，1280×720，2 mm/px 地图；以下保留历史记录，新一次干净构建与自测见第 1.1 节）：

```text
定位成功  : 30/30 (100%)，误差中位 0.67 mm / 朝向 0.09 deg，最差 1.39 mm
识别命中  : 30/30 (100%)
SELFTEST PASS
```

原 README 记录的其他实验（尚缺完整命令、数据版本与原始日志，以下仅作为历史记录）：

| 场景 | 结果 |
| --- | --- |
| 视频回放（60 帧，2 cm/帧，含模糊/噪声/遮挡） | 60/60 帧有输出，位置中位 2.9 mm / p90 7.2 mm，跟踪态 1.8 ms/帧 |
| ArUco 后端（40 cm 标签，0.9 m 相机高） | (0.5994, 0.5889, −0.17°) vs 真值 (0.6, 0.6, 0°)，即 1.1 cm |
| 模板后端（已知物体） | 10 帧内 5 次命中并产出 4 条目标坐标 |
| 颜色后端 + 账本（合成玩偶） | 7 次观测收敛到 (1.20, 1.40)，真值 (1.2, 1.4) |

合成渲染与求解共享相机和地图模型，不能覆盖真实畸变、印刷伸缩、反光、滚动快门和安装误差。`--selftest` 将全局定位周期设为 0，不能据此验证默认周期的光流漂移；识别命中检查也不等价于多类别检测的 precision/recall。真实测试方案见第 9 节。

依赖：C++17、CMake ≥3.16、OpenCV ≥4.7（本机验证版本 4.10）。定位需要 features2d/flann/video，标签后端需要 objdetect 中的 ArucoDetector。clangd 使用构建数据库，并在本模块覆盖为 C++17，不依赖 Microsoft C/C++ 扩展。

### 1.1 重构前的构建核验记录（2026-12-03，历史）

环境：Linux x86-64，CMake 4.5.0-rc1、GNU C++ 15.2.0、OpenCV 4.10.0。两个 ZIP 解压到独立临时目录，本地原型使用新的构建目录，未复用旧目标文件；未修改下载包或本地 CMake 标准设置。

| 对象 | 实际验证 | 结果与边界 |
| --- | --- | --- |
| Cooperative-Ark-Vision 快照 `60a4240` | 原样执行 `bash shell/build.sh`，运行 `build/cooperative_ark_vision`，检查 CMake 缓存与编译选项 | 成功；本机链路为 CMake → Unix Makefiles → `/usr/bin/c++`（GCC），实际包含 `-std=c++17 -O3 -DNDEBUG -Wall -Wextra`。程序输出工程名及 OpenCV 4.10.0，只验证骨架构建/启动 |
| Cooperative-Ark 快照 `319089f` | 检查全部归档文件与 README | 除 `.gitkeep` 外仅 README 和 `.gitignore`，没有 CMakeLists、源程序或构建脚本；“CMake（计划采用）”属实，目前不能实际编译主/从车 |
| 重构前的本地原型 | CMake Release 干净构建，实际编译选项 `-std=c++20`，运行 CTest | 构建成功，`vision_selftest` 1/1 通过（30 帧，约 5.24 s） |
| 本地原型 C++17 兼容性试验 | 复制 CMakeLists、cpp、h、config 到临时目录，仅将副本的 `CMAKE_CXX_STANDARD` 从 20 改为 17，重新配置/构建并运行 CTest | 实际使用 `-std=c++17`，构建成功，自测 1/1 通过（约 5.31 s）；说明当前代码在本机具备迁移基础，尚未完成仓库迁移或正式更改语言标准 |

本次 C++20 原型合成测试：定位 30/30、检测命中 30/30，位置误差中位 1.46 mm、最差 5.21 mm，朝向误差中位 0.10°，`SELFTEST PASS`。与历史数值不同，不将合成结果当作实车精度保证。

视觉仓库原始入口的复现方法（ZIP 解压后，在视觉仓库根目录执行）：

```bash
bash shell/build.sh
./build/cooperative_ark_vision
```

本地原型干净构建的复现方法（在本地仓库根目录执行）：

```bash
cmake -S feature/vision -B feature/vision/build-verify \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build feature/vision/build-verify --parallel 4
ctest --test-dir feature/vision/build-verify --output-on-failure
```

本次生成的是 **x86-64 Linux 可执行文件**。两个快照未提供交叉编译 toolchain、sysroot、MCU 工具链、ROS 2/ament/colcon 配置或具体目标板部署入口；不能据此证明 i.MX95/NXP MCU 可直接运行。本次也没有验证最低 CMake 3.10/3.16 版本或其他编译器。clangd 仅用于编辑器分析，不参与程序编译。

### 1.2 本轮重构的验证范围

当前工程正式采用 C++17。CTest 包含 7 组：`vision_geometry`、`vision_config`、`vision_synthetic`、`vision_ledger`、`vision_pipeline`、`vision_localization` 与 `vision_selftest`。前六组检查具体错误场景，最后一组检查 30 帧端到端合成输入。旋转测试由独立解析矩阵构造，覆盖不同 yaw/pitch/roll，而非仅依赖同一个合成器。

本轮实测：常规构建 7/7 通过，约 6.63 s；Debug 构建开启 AddressSanitizer 与 UndefinedBehaviorSanitizer 后 7/7 通过，约 9.66 s，测试过程未报告内存或未定义行为问题。clangd 对合成源检查为 0 errors，读取的是 C++17 编译参数。以上只覆盖已执行路径，不代表完整安全审计。

合成器已修正世界到相机旋转、相机右轴方向、地平线上方伪地面及目标尺寸除零问题；历史测试数值与重构后的图像不再直接可比。生成地图和逐帧噪声可重复，临时地图按进程独立创建并在退出时清理。几何测试不等于真实镜头、相机外参、硬件或竞赛场地验收。

## 2. 两个模块

### 2.1 全局定位 `h/Localizer.h`

| 后端 | 说明 | 何时用 |
| --- | --- | --- |
| `floor_pattern`（默认） | 地面印刷图案当"已知地图"：SIFT + FLANN + 比率测试 → RANSAC 单应 → 平面位姿分解；随后用 LK 光流做帧间跟踪 | 与规则中背景图像匹配定位的思路一致 |
| `aruco` | 场地平面上的 ArUco 标签：多标签联合 `solvePnP` | 实验场联调，正式场地使用权限未确认 |
| `none` | 关闭定位 | 只调识别 |

要点：

- 当前地面后端使用 `cv::findHomography` + `poseFromPlaneHomography()`，要求地面近似平坦、地图尺度正确、输入满足针孔模型。**共面点可以用合适的 PnP 方法求解**，例如 IPPE；平面位姿在噪声、近正视或小视野时可能出现歧义，单应分解也不保证实际观测中总能得到唯一可靠解，仍需正深度、重投影和运动约束校验。
- 三道几何校验过滤错误解：相机高度必须接近标定值、解必须落在场地范围内、与先验朝向偏差过大则降权。
- **两档工作模式**：`periodMs` 调度全局重定位；光流逐帧跟踪，历史耗时不作为当前性能保证。
  全局周期使用输入帧时间，因此加速回放与实时相机遵守相同时间逻辑。失败时可以短时跟踪，但超过 `maxTrackAgeMs` 未获得全局校准后必须重新定位或输出无效。跟踪断开会在当帧尝试恢复；局部先验搜索失败会退回全图。
  跟踪单帧跳变超过 0.5 m / 25° 直接丢弃（交给全局重定位），避免跟丢后输出错误位姿。
- 全局 `confidence` 由内点数量、重投影 RMS、高度偏差加权得到；跟踪分数仍用内点数和高度偏差乘 0.9，但 RMS 已实际计算。匹配由当前帧查询地图并去除重复地图对应，候选 H 在全集验证，仅最优候选更新跟踪种子。
- 匹配不足 / 无一致解时会打 WARN 并提示可能原因（地图太素、`cameraHeightM` 或 mm/px 与地图不符），便于地图未定阶段排查。

### 2.2 目标识别 `h/TargetDetector.h`

| 后端 | 说明 | 何时用 |
| --- | --- | --- |
| `color` | HSV 多区间分割 + 形态学 + 轮廓面积/凸度过滤 | 联调基线；同色背景容易误检，不能承担最终动物分类 |
| `template` | 模板图 SIFT + 比率测试 + 单应性，投影模板四角得到框 | 适合纹理稳定、近似平面目标；三维柔性毛绒玩偶跨视角表现需实测 |
| `none` | 空实现 | 先跑定位 |

接口 `ITargetDetector::detect(bgr, out)` 只要求返回 `box / center / confidence / label`，
接 YOLO/ONNX 时新增一个后端即可，`Pipeline` 不用改。

这里指保持现有“框/中心/标签”接口时可复用主流程；模型配置、运行时依赖、预处理、输出解析、坐标还原和 NMS 仍需实现。若增加分割、接地点或位姿不确定度，需同步扩展接口和主流程。当前没有可通过配置开启的 YOLO/ONNX 后端。

### 2.3 多帧账本 `ObjectLedger`

识别框中心与水平面 `z = ledger.targetHeightM` 求交，取交点的 x/y 作为**近似场地坐标**；框中心未必对应固定高度的真实物理点，因此不能直接用作机械臂抓取点。
10 cm 内同标签合并，按命中次数加权平均位置，`hits >= minVotes` 才发布。
当前按历史命中次数做等权位置平均，并不提高近处观测权重；分数保留历史最大值，未融合定位误差。已增加同帧一对一关联，避免同帧多个框给同一个对象重复投票；尚无全局最优关联、抓取/搬运状态管理，仍不能保证相邻目标始终不串 ID 或避免重复抓取。

## 3. 当前原型输出（双方正式协议待约定）

JSON Lines，一行一个事件，stdout / 文件 / UDP 三选多（配置组合）。

```json
{"type":"pose","stamp_ns":1,"frame":12,"valid":true,"x":1.2340,"y":0.9870,"yaw_deg":12.5,"confidence":0.912,"inliers":187,"tracked":false,"backend":"floor_pattern","latency_ms":18.4}
{"type":"target","stamp_ns":1,"frame":12,"label":"doll","u":912.0,"v":601.5,"confidence":0.734,"pose_valid":true}
{"type":"object","stamp_ns":1,"frame":12,"id":3,"label":"doll","x":1.1600,"y":1.3600,"confidence":0.734,"hits":2}
{"type":"pose","stamp_ns":2,"frame":13,"valid":false,"backend":"floor_pattern"}
```

| 字段 | 含义 |
| --- | --- |
| `x, y` | 场地坐标，米；按 `GroundMapper` 实现原点在地图**左下角**，x 向右、y 向地图上方 |
| `yaw_deg` | 相机光轴在地面上的投影朝向，逆时针为正；不是经过外参校正后的车体航向 |
| `confidence` | 0–1 启发式质量分数，依后端而异，不是正确概率；object 当前沿用检测分数 |
| `tracked` | `false` 表示全局重定位，`true` 表示光流跟踪 |
| `hits` | 该目标累计被观测到的帧数 |

**传输与端口待定**：`publisher.udpPort = 0` 时不启用 UDP，默认只走 stdout。
若双方最终选择兼容此格式的 UDP，配置 `udpHost` / `udpPort` 即可启用现有发送端；若选择其他协议或链路，还需实现适配。`--record out.jsonl` 可供离线联调，不代表从属 MCU 已支持读取 JSONL 文件。

现在每次处理都会发送一条 pose，有效时包含位置，无效/关闭定位/输入尺寸不符时发送 `valid=false` 且不附带旧坐标。接收端仍需处理断流超时。`target.pose_valid=true` 只表示本帧有定位，不保证目标世界坐标可靠。实时摄像头时间来自单调时钟，回放与合成来自帧号/帧率，均非 Unix 时间；跨设备仍需同步。target 的像素坐标属于去畸变后图像，标注图也使用相同图像，不能与原始畸变像素混用。

## 4. 待定项怎么填

| 待定项 | 改哪里 | 说明 |
| --- | --- | --- |
| 地图图案 | `localizer.mapImage` | 放一张**正射**图案图；`fieldWidthM / 图宽` 自动算尺度，当前假设 x/y 等比例；图像宽高比须匹配场地，默认 4:3，不应含外侧蓝布或留白 |
| 场地尺寸 | `localizer.fieldWidthM/fieldHeightM` | 与黄胶带内沿一致 |
| 相机内参 | `camera.fx/fy/cx/cy/dist` | 标定后填；不填按 `hfovDeg` 估算（会告警） |
| 相机高度 | `localizer.cameraHeightM` | 用于几何校验；不配置俯仰角，俯仰由位姿求解；相机与车体的安装外参仍需单独标定 |
| 玩偶颜色 | `detector.hsv` | 扁平写 `hmin,hmax,smin,vmin`，可写多组 |
| 玩偶样式 | `detector.templateImage` 或新增 DNN 后端 | 模板图需包含目标本体 |
| 接收端口 | `publisher.*` | 见第 3 节 |

## 5. 命令行

```text
vision_node --config config/vision.json [--source 0|video.mp4|synthetic]
           [--map map.png] [--localizer floor_pattern|aruco|none]
           [--detector color|template|none] [--max-frames N]
           [--record out.jsonl] [--dump dir] [--verbose 0|1|2]
           [--selftest [N]]
```

## 6. 设计约定（改代码前先看）

1. **当前原型单位**：场内长度一律米，角度对外用度、内部用弧度，时间用纳秒时间戳。跨仓库统一规范尚未确定，正式通信按双方确认的协议进行显式转换。
2. **坐标系**：以实现为准：`x = u * metersPerPixel`，`y = fieldHeightM - v * metersPerPixel`，场地原点在地图左下角，z 向上。相机采用 OpenCV 的 x 向右、y 向下、z 向前。
   旋转矩阵约定 `p_cam = R * p_world + t`，相机中心为 `C = -R^T * t`；相机光轴在世界系为 `R^T * (0,0,1)`，对应 **R 的第三行**，其地面朝向应为 `atan2(R(2,1), R(2,0))`。
   `pose2DFromCamera()` 及合成相机已按上述约定修正。光轴垂直地面时平面朝向标记为无效；将来需要通过相机到车体外参定义车体前向。未完成外参前，x/y 仍是相机中心投影，不能当作车体中心。
3. **两个模块互不依赖**：定位只输出位姿，识别只输出框；两者在 `Pipeline` 里通过
   `backProjectToPlane()` 关联。关闭定位时识别照样工作（`pose_valid=false`）。
4. **待定项一律走配置**：新增后端只需实现接口 + 在工厂里加一行，`Pipeline` 不动。
5. **每帧输出**：`pose` 每帧最多一条；`target` 每个检测框一条；`object` 是账本合并后的
   场地坐标，同一目标会随观测次数重复发布（`hits` 递增），便于下游用最新值。

## 7. 已验证/未覆盖

已有原型与历史测试记录：合成源自测、视频回放、ArUco 后端、颜色后端、模板后端、结果三路发放（stdout/文件/UDP 配置）。这些记录不构成真实复杂背景下的验收结果。

未覆盖（需要真实数据后补）：

- 实车相机内参标定与手眼外参（`T_cam_base`）；当前假设相机即车体原点。
- 真实印刷地垫的重复纹理/反光测试（脚本 `tools/make_map.py` 可先生成地图，再用真实视频回放调参）。
- 玩偶检测的深度学习后端（接口已留，`makeDetector()` 加分支即可）。

## 8. 实现改进顺序与完成状态

### P0：先对齐仓库规范与集成契约

1. 记录并核对第 0.1 节快照版本；在功能/修复分支准备集成，通过 PR 审查，不直接提交稳定分支。
2. 按第 0.3 节规划目录迁移，保持 camera、定位、检测、分类、位姿、坐标转换与通信边界；集成时采用视觉仓库 `.clang-format`。本轮保留本地目录布局，便于对照阅读和回归，目录搬迁与格式统一仍待集成时完成。
3. 本地已完成 C++17 构建和编译数据库配置，明确 OpenCV ≥4.7；迁入视觉仓库后仍需保持 `shell/build.sh` 与 `cooperative_ark_vision` 入口，并验证目标板工具链。第 1.1 节保留重构前的兼容性实验。
4. 完成第 0.4 节的坐标/单位/时间/消息规范、传输选择与接口样例；明确 6DoF 的估计对象及验收方法。未确定的项目保留为待办，不自行写成团队已定方案。
5. 在两仓库间完成固定样例的编解码与失效处理检查，再进入目标板实车联调；主从车独立构建，算法测试不依赖硬件驱动。

### P0：几何与结果有效性

1. **已完成**：修正旋转行列和合成器右手系，独立测试覆盖多种 yaw/pitch/roll；**待完成**：标定车体外参，输出车体中心与前向。
2. **已完成**：流水线缓存去畸变映射，同一校正图像用于定位、检测、反投影与标注；独立反投影也支持畸变。运行分辨率不匹配时拒绝处理；**待完成**：实车内参及裁剪配置验收。
3. **已完成**：每帧有效性、最大跟踪时长、失效时禁止账本更新、时间倒退时重置；**待完成**：与电控约定更完整的故障原因、恢复状态和心跳。
4. **已完成**：多假设实际参与全集内点筛选，只有最优解提交种子；跟踪 RMS 实际计算；**待完成**：重复纹理多解与空间覆盖质量评估。
5. **已完成**：全局重定位与检测按输入时间节流；**待完成**：传感器硬件采集时间同步与里程计/IMU 融合。

### P1：复杂背景定位与玩偶识别

**定位：**保留 SIFT 基线，地图公布前准备非重复纹理、重复纹理和弱纹理三类代理地图。特征应来自可见地面，逐步增加车体、机械臂、玩偶、搬运车的遮罩；检测与定位可通过流水线传递掩膜，首帧不能依赖尚未得到的检测结果。匹配增加唯一对应/双向检查，并评估内点分布面积，避免很多内点挤在一小块区域仍给高分。

重复图案可能产生重投影误差很小的错误全局位置。已有正深度检查和局部失败后的全图恢复；仍需检查候选间歧义、空间覆盖和运动连续性，无法区分时主动改变视角。发车区在场外，需核对当前固定 0.3 m 范围余量是否覆盖实际起始位置。

**识别：**选择能在 i.MX95 上运行的轻量检测器作为候选，不提前固定 YOLO 版本或输入尺寸。现在用若干替代玩偶验证多实例、多类别链路；最终物体公布后采集真实样式并训练/微调。数据应包含空场、同色背景、地图中类似动物的图案、阴影、遮挡、远处小目标、多只相邻玩偶，以及不同朝向/姿态。按采集场次和背景划分训练/验证/测试，不能将同一视频的相邻帧随机分到不同集合。

部署新增后端时逐项核对 BGR/RGB、归一化、letterbox、输入张量布局、输出张量定义、是否已包含 NMS，以及检测框到原图的逆变换。用同一批图片对照训练框架和部署端输出。NPU 加速需要核对目标板 SDK、算子支持和量化工具链；ONNX 文件本身不保证能直接使用 NPU。INT8 必须使用有代表性的真实场景校准，并复测小目标召回与分类混淆。

### P2：从检测结果走向可用的场地目标

- 地面接触点可用检测框底边中心做初始近似，但对卧倒、遮挡和三维玩偶未必成立。需要实测后选择接地点关键点、分割或深度方案；远处定位用于搜索，近处再次识别/定位用于抓取。
- 目标坐标不确定度需综合像素误差、相机位姿、目标高度和视角。接近地平线的反投影应拒绝或降权；按场地范围和不确定度过滤，再做同帧一对一、多帧关联。同类别两只相邻玩偶不能仅凭固定 10 cm 门限合并。
- 账本增加 tentative/confirmed/picked/delivered 等状态，由任务模块确认抓取/搬运事件；类别不确定时保留候选，不能用一次最大分数永久确认类别。当前 `maxMissFrames` 只在账本更新时推进，不等于摄像头帧数或固定秒数。
- 有实测视觉质量后再接 EKF：里程计和 IMU 做预测，视觉绝对位姿做更新，按残差门限拒绝离群观测；视觉缺失时协方差增长。融合无法消除重复纹理造成的系统性误定位，应先控制错误接受率。

## 9. 地图/模型未定时的开发与验收

| 阶段 | 现在可以完成的交付 | 通过条件 |
| --- | --- | --- |
| A0：仓库对齐 | C++17 迁移验证、模块目录映射、共同接口文档、协议样例 | 视觉标准构建入口可用，主从工程保持独立，双方坐标/单位/时间与消息一致 |
| A：几何与接口 | 标定文件、坐标约定、独立几何测试、失效与恢复日志 | 独立真值下位置/朝向正确，输入失效时下游能识别 |
| B：代理场地 | 至少三类代理地图、替代玩偶、带标注的真实视频 | 完成下表压力测试，量化错误接受率与漏检，保留失败样例 |
| C：目标板部署 | i.MX95 上相机输入、定位与推理全链路 | 同时运行时延迟和内存满足控制需求，持续运行无明显退化 |
| D：官方素材 | 正式地图尺度核验、实拍微调、独立测试集 | 按与控制/抓取模块约定的容差完成整场回放与实车验证 |

压力测试至少覆盖：

| 维度 | 测试内容 | 必须记录的指标 |
| --- | --- | --- |
| 全局定位 | 多位置/朝向冷启动、重复纹理、地图边缘、场外进入 | 位置与朝向误差中位数/P95、有效帧比例、错误接受率、首次定位耗时 |
| 跟踪恢复 | 急转、模糊、短时遮挡、完全遮挡后恢复、强制移动到远处 | 连续漂移、丢失检测耗时、重定位耗时分布与失败比例 |
| 真实成像 | 反光、阴影、曝光变化、印刷接缝/伸缩、机械臂和另一辆车入镜 | 分条件误差、误定位与失效原因 |
| 检测分类 | 空场、难负样本、多类别、不同距离、相邻同类、部分遮挡 | 各类别 precision/recall、mAP、混淆矩阵、空场误检数/分钟 |
| 场地目标 | 独立测量目标位置、不同高度/姿态、重复观测、抓取后再观察 | 世界坐标误差/P95、误合并/重复 ID、过期目标清理行为 |
| 部署性能 | 定位与检测并发负载、长时间运行 | 采集到发布的端到端延迟/P95、处理帧率、内存、温度 |

“错误接受”指输出了有效位姿但超出约定位置/朝向容差；统计时必须给出容差和分母。用实测参考点或独立标定设备提供真值，不能用本算法输出当真值。定位、目标搜索与机械臂抓取容差分别约定，不能直接把合成毫米级误差作为要求。

每次实验保存代码提交/快照、协议版本、地图/模型版本、配置、原始视频、真值来源、运行设备、命令和 JSONL 日志；遵守仓库忽略规则，数据与日志单独归档，源码文档记录获取方式和版本。先确定允许的最大车速、控制周期和抓取范围，再制定误差与延迟阈值。当前 200 ms 全局周期与 100 ms 检测周期只是默认参数，不是性能承诺。

## 10. DSH 参考路径

| 开发任务 | 参考资料 |
| --- | --- |
| 地图匹配、RANSAC、LK 光流 | [OpenCV 特征匹配与视频分析](../../DSH/opencv_notes/06_特征匹配与视频分析.md) |
| 内参与畸变标定 | [OpenCV 标定](../../DSH/opencv_notes/07_标定_机器学习_计算摄影.md) |
| 平面位姿与坐标约定 | [AprilTag 位姿估计](../../DSH/apriltag_notes/04_位姿估计.md)、[工程实践](../../DSH/apriltag_notes/06_工程实践.md) |
| 玩偶数据集与训练 | [数据集制作](../../DSH/yolo_notes/04_数据集制作与格式.md)、[训练与调参](../../DSH/yolo_notes/05_训练与调参.md) |
| 检测验收与端侧部署 | [验证指标](../../DSH/yolo_notes/06_验证_指标与曲线.md)、[导出与部署](../../DSH/yolo_notes/07_导出与部署.md) |
| 里程计/IMU/视觉融合 | [卡尔曼滤波精读讲义](../../DSH/docs/kalman/卡尔曼滤波精读讲义-全一册.md) |

笔记中的桌面 GPU/CPU 测速和通用预训练类别仅供学习参考，不代表 i.MX95 性能或比赛玩偶识别效果。

### 10.1 DSH 资料核验记录（2026-12-03）

本次针对上表引用的 **9 份文档**进行了文件存在性、相关章节的技术核对及适用性检查；不是整个 DSH 目录的全面认证。9 份文档均可读取，其中 14 个 Markdown 本地链接（含示例及图片）均存在。关键结论对照官方文档/源码，修正直接写回原笔记，避免继续引用旧结论。

| 资料 | 核验结论与本次修正 | 本项目使用范围 |
| --- | --- | --- |
| OpenCV 特征匹配与视频分析 | SIFT/FLANN、匹配距离与 LK 主流程可参考；修正 FAST 归属及亚像素精度保证的表述 | 已知平面地图的匹配与跟踪；不代表重复纹理下已可靠定位 |
| OpenCV 标定 | 补齐投影公式尺度；撤回未经证明的 cornerSubPix“官方文档 bug”结论；补充裁剪后主点偏移与避免重复去畸变 | 主要使用第 1 节；不据此引入无关机器学习/计算摄影模块 |
| AprilTag 位姿估计 | 区分相机系与自定义 tag 系、深度与距离；纠正角点起点、object-space pose_err、未知布局直接平均位姿及“同帧=连续帧”的错误 | 实验标定与坐标验证；IPPE 历史异常需按版本复现，不能宣称普遍失效 |
| AprilTag 工程实践 | 修正标签间距的绝对要求、margin 低必为光照不足、tvec.z 必为离地高度等结论 | 实验检查建议；帧率、门限和性能数字需重新测量 |
| YOLO 数据集制作 | 标注格式基本一致；修正相对 path 解析、任意目录命名及 fraction 可平衡类别的表述 | 使用标准 images/labels，按场次分组，记录实际数据根路径 |
| YOLO 训练与调参 | 修正检测混淆矩阵轴方向、F1 阈值建议与由单张推理时间推算 batch 训练时长的错误 | 可作训练流程参考；coco8、历史损失和速度不构成玩偶模型验收 |
| YOLO 验证指标 | 修正 FP/FN 所在行列与归一化方向、max_det 含义、逗号拼接多模型/格式的命令及 P/R 与 AP 的解释 | 以固定版本、明确工作点和独立测试集验收 |
| YOLO 导出与部署 | 区分密集头、内置 NMS 与端到端 NMS-free；不按文件名硬编码 shape；标记现有 ORT 示例解码/NMS 的适用限制 | 桌面原型可参考；NPU 路线需另做目标板验证 |
| 卡尔曼滤波精读讲义 | 抽查 KF/Joseph、缺失测量、离群值与相关融合；纠正第 17.2 节遗漏交叉协方差的公式，并作标量数值核验 | 作为后续融合建模参考，不是已实现的车载融合器；未逐式证明全书 |

关键依据：[OpenCV 匹配](https://docs.opencv.org/4.x/dc/dc3/tutorial_py_matcher.html)、[标定](https://docs.opencv.org/4.x/dc/dbb/tutorial_py_calibration.html)、[PnP](https://docs.opencv.org/4.x/d5/d1f/calib3d_solvePnP.html)、[pupil-apriltags 接口源码](https://github.com/pupil-labs/apriltags/blob/master/src/pupil_apriltags/bindings.py)、[Ultralytics 数据加载](https://github.com/ultralytics/ultralytics/blob/main/ultralytics/data/utils.py)、[指标源码](https://github.com/ultralytics/ultralytics/blob/main/ultralytics/utils/metrics.py)、[导出文档](https://docs.ultralytics.com/modes/export/)、[KF 作者公式页](https://kalmanfilter.net/multiSummary.html)。官方在线文档/main 分支也会更新，工程集成时仍需锁定依赖版本。

### 10.2 对实施计划的影响

1. **几何先行**：先修正并验证第 8 节的相机/车体朝向、去畸变与外参；AprilTag 的 pose_err 不能用于替代像素残差，多个标签必须先统一参考点和坐标系再融合。
2. **检测部署先明确模型契约**：现有 [ORT 示例](../../DSH/yolo_notes/examples/05_export_and_onnx_infer.py) 只解码密集预测，且使用类别无关 NMS；不能直接作为正式多类别/端到端模型后端。未来接入时明确输出定义，按任务需要实现按类别 NMS，逐图对照框、分数及类别。
3. **增加目标板候选路线**：已查到 [Ultralytics NXP i.MX95 集成文档](https://docs.ultralytics.com/integrations/nxp/)，可评估 `format=nxp`、INT8 与 eIQ Neutron 工具链。该路线尚未在本项目执行，不替代对 BSP/delegate/算子支持和精度/延迟的验证；TensorRT 不直接服务 i.MX95 NPU。
4. **融合避免重复信息**：独立融合公式要求相应误差独立，不能因传感器不同就忽略共享先验/过程噪声。第 17.2 节标量核验 `P1=P2=1, P12=P21=0.8` 时，正确融合方差 0.9，误用独立公式为 0.5。

**尚未验证**：本次未运行 DSH Python 示例、重新训练/导出权重、复测笔记中的精度/速度，亦未在 i.MX95 上执行推理；标记为历史实测的数值保留来源性质，不提升为当前验收结果。正式使用前按第 9 节补充可复现实验与环境记录。

## 11. 项目经理阅读指南：每份代码负责什么

整个系统可以理解为一条流水线：**参数表 → 获取图片 → 校正镜头 → 判断自己在哪里 → 找目标 → 合并重复观测 → 发出结果**。合成器提供测试用图片与已知真值；真值只用于检查结果，不作为定位输入。

先区分两种文件：头文件（`.h`）描述模块能提供什么数据/功能，源文件（`.cpp`）实现具体做法。先看下表中的职责和主流程，再按需要进入算法细节。

| 文件 | 用项目管理语言解释 | 你需要关注的内容 |
| --- | --- | --- |
| [main.cpp](cpp/main.cpp) | 开机负责人：读命令、加载参数、选择相机/合成输入、循环处理并保存预览 | 从 `runMain` 看启动顺序；`runSelftest` 是固定基线考试；最外层 main 负责把异常变成可读报错 |
| [VisionConfig.h](h/VisionConfig.h) / [VisionConfig.cpp](cpp/VisionConfig.cpp) | 参数清单和检查员 | 定义 camera/localizer/detector/ledger/publisher/runtime/synthetic；加载 JSON，检查类型、范围和后端名称，拒绝不完整标定参数 |
| [FrameSource.h](h/FrameSource.h) / [FrameSource.cpp](cpp/FrameSource.cpp) | 图像供应商 | 统一真实摄像头、视频回放和合成图片的输出；每帧含图像、编号和时间。摄像头请求配置分辨率，实际输入仍需核对 |
| [GazeboFrameSource.h](h/GazeboFrameSource.h) / [GazeboFrameSource.cpp](cpp/GazeboFrameSource.cpp) | 仿真相机接线员 | 订阅图像，校验行跨度、通道和仿真时间，转换 BGR 并缓存最新帧；不读取世界真值，需可选 Gazebo 构建 |
| [SyntheticScene.h](h/SyntheticScene.h) / [SyntheticScene.cpp](cpp/SyntheticScene.cpp) | 测试场地与虚拟相机 | 生成地图，将地图变成相机视角，画目标/遮挡，再加亮度变化、模糊和噪声。路线只描述位置，不模拟轮胎、转向、碰撞或机械臂 |
| [Geometry.h](h/Geometry.h) / [Geometry.cpp](cpp/Geometry.cpp) | 尺子和坐标翻译员 | 将地图像素换成米、从图像几何估计相机位姿、把目标像素与指定高度平面求交；统一旋转矩阵和角度约定 |
| [Localizer.h](h/Localizer.h) / [Localizer.cpp](cpp/Localizer.cpp) | 回答“我在哪里” | SIFT 全图匹配找位置，LK 在帧间接着跟；按输入时间定期校准，超过允许时长停止依赖旧跟踪。ArUco 是实验备用方案 |
| [TargetDetector.h](h/TargetDetector.h) / [TargetDetector.cpp](cpp/TargetDetector.cpp) | 回答“画面里有什么” | 现有颜色/模板检测返回框、中心、标签和分数；它不负责驾驶或抓取，尚未接入正式玩偶神经网络 |
| [Pipeline.h](h/Pipeline.h) / [Pipeline.cpp](cpp/Pipeline.cpp) | 一帧图像的调度员 | 去畸变后让定位与检测使用同一画面，再反投影和发布。ObjectLedger 是目标账本：同帧一对一、跨帧累积，时间倒退时重置 |
| [ResultPublisher.h](h/ResultPublisher.h) / [ResultPublisher.cpp](cpp/ResultPublisher.cpp) | 结果发货员 | 格式化 JSON，发往终端、文件或 UDP；文件资源退出时关闭。发送成功不等于电控已理解，正式协议仍待约定 |
| [Log.h](h/Log.h) | 工作记录员 | 日志写 stderr，结果写 stdout/文件，避免把说明文字混入 JSON；显示量由 verbose 控制 |
| [vision_tests.cpp](tests/vision_tests.cpp) | 回归检查员 | 用独立几何真值与错误场景检查算法，防止以后修改时重新出现同类问题；CTest 自动调用 |
| [gazebo_input_tests.cpp](tests/gazebo_input_tests.cpp) | 仿真输入检查员 | 检查颜色和行末 padding、坏消息拒绝、超时、零时间戳及实际 Transport 发布订阅；无需运行 Gazebo 世界 |
| [CMakeLists.txt](CMakeLists.txt) | 编译清单 | 指定 C++17、OpenCV 模块、主程序和测试程序，生成编译数据库供 clangd 分析 |
| [.clangd](.clangd) | 编辑器索引入口 | 告诉 clangd 使用 build 中的真实编译参数，并覆盖父目录旧的 C++20 设置 |
| [vision.json](config/vision.json) | 日常调整面板 | 改相机、定位、识别和合成场景；保存后重新启动程序生效，不用改 C++ 或重编译 |
| [make_map.py](tools/make_map.py) | 可选地图整理工具 | 将已有正射图片调整为配置所需大小；不负责把透视照片自动变成正确地图，本轮未修改/执行此脚本 |

合成代码再分成六个小步骤：`build` 画整张地面；`makeCameraPose` 定义虚拟相机；`render` 将地面投到画面并排除地平线上方；`drawTarget`/`drawOccluders` 画目标和干扰；`applyImageEffects` 加成像干扰；`scriptedPose` 根据经过的秒数计算当前场地位置。`syntheticOptions` 将 JSON 配置传给这些步骤，避免在多个调用点各写一套参数。

阅读顺序建议：先打开参数表，再看 main 的取帧循环，进入 Pipeline 看处理顺序，之后分别阅读 SyntheticScene、Localizer 和 TargetDetector，最后再研究 Geometry 的数学。VS Code 中使用 F12 跳转定义、Shift+F12 查看引用。

## 12. 看场地、改场地、运行测试

在视觉模块目录运行：

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
./build/vision_node --config config/vision.json --source synthetic \
  --max-frames 30 --dump build/demo_frames --record build/demo.jsonl
```

演示输出目录中 `map.png` 是完整俯视地图，`f00000.png`、`f00010.png` 等是带标注的虚拟相机画面；`demo.jsonl` 是机器读取的结果。程序没有实时显示窗口。临时地图在退出时清理，预览地图保存在指定目录便于重复打开。

### 12.1 日常只改 JSON

修改 [vision.json](config/vision.json) 的 `synthetic` 后重新运行演示：

| 参数 | 含义 | 调整示例/边界 |
| --- | --- | --- |
| seed | 生成背景及逐帧干扰的种子 | 改成 8 可以换一组测试输入；同配置、帧号和相同软件环境下原始渲染画面可重复 |
| mapWidthPx | 自动生成地图的宽度，像素 | 默认 1600；高度由场地比例推导；使用现成地图时它不改变输入图片 |
| occluders | 每帧圆形遮挡物数量 | 0 为无遮挡，3 比 1 更难；这些是图像代理物，不是三维模型 |
| blurSigma / noiseSigma | 模糊程度 / 噪声标准差 | 0 关闭；增大后匹配和识别可能更困难 |
| lightGradient | 从画面顶部到底部的亮度衰减 | 0 无梯度，0.5 表示底部亮度系数约为一半 |
| pitchDeg | 虚拟相机向下俯视的角度，度 | 默认 35，必须大于 0、小于 90；不支持用垂直光轴定义平面航向 |
| speedMps | 路线速度，米/秒 | 0.2 为每秒 20 cm；0 停在起点；路线拐角的朝向会直接切换，不模拟车辆转弯 |
| routeMarginM | 闭合矩形路线到场边的距离，米 | 默认 0.4；必须留出可行走的内部区域 |
| targetEnabled | 是否画目标 | false 可用于空场误检检查 |
| targetX / targetY | 目标在场地中的位置，米 | 原点在地图左下角，目标必须在场内 |
| targetRadiusM | 目标代理椭圆的尺寸尺度，米 | 不是带姿态/网格的真实玩偶模型 |
| targetCenterHeightM | 目标代理中心离地高度，米 | 应与 ledger.targetHeightM 对齐；目标低于相机 |
| targetBgr | 目标颜色，依次蓝/绿/红，0～255 | 改颜色后也需调整 detector.hsv，当前检测器不会自动学习新颜色 |

场地尺寸仍由 `localizer.fieldWidthM/fieldHeightM` 管理，相机高度由 `localizer.cameraHeightM` 管理。若配置有效且指定地图不存在，合成演示自动生成背景；显式 `--map` 指向不存在的文件则报错。使用外部地图时应与场地等比例，地图宽高比不符会拒绝定位。合成器仅支持理想针孔相机（camera.dist 为零），真实镜头畸变应通过标定、独立几何测试及实拍回放验证。

`runtime.dumpEveryN` 决定每隔几帧保存一张，改成 1 可逐帧查看；文件数量和磁盘占用也会增加。全局定位间隔为 `localizer.periodMs`，允许连续跟踪的最长期限为 `localizer.maxTrackAgeMs`。

### 12.2 哪些修改需要重新编译

只改 JSON 或使用 `--map` 换图片：重新运行即可。修改地图生成方式、路线形状、代理物体绘制或算法逻辑：修改对应 C++，再执行 `cmake --build build --parallel 4` 并运行 CTest。`--selftest` 使用固定合成基线并覆盖部分配置；观察自定义场景必须使用 `--source synthetic`。

本轮没有完成的产品能力仍包括：真实玩偶多类别神经网络、相机到车体/机械臂外参、真实复杂背景验收、里程计/IMU 融合、正式电控协议和 i.MX95 部署。仿真通过证明软件链路在测试条件下正常，不代表这些工作已经完成。

## 13. Gazebo 摄像头小车场景

新增可直接运行的 [Gazebo 场景与使用说明](gazebo/README.md)：3.2×2.4 米复杂代理图案地面、蓝色外围、黄色边线、红球目标和带 1280×720 摄像头的差速小车。仓库根目录执行 `./feature/vision/gazebo/run.sh`，点击三维视图后用方向键驾驶：上/下直行、左/右原地旋转，按 S 停车。按键保持上次速度，松键不自动停车。

启动脚本隔离 ROS/Gazebo 动态库并固定 GUI 配置与通信分组。场地图案目前是可替换的测试代理，并非尚未公布的官方图案；地图 PNG 与定位坐标方向一致。

**连续视觉接口已接通：**场景运行后，另一个终端执行 `./feature/vision/gazebo/run_vision.sh`。脚本启用可选 `VISION_WITH_GAZEBO` 构建，以 `--source gazebo` 订阅相机，将 BGR 图像与仿真时间送入原有 Pipeline；默认结果追加到 `feature/vision/build-gazebo/results.jsonl`，标注图保存到 `feature/vision/build-gazebo/frames/`。只保留最新帧，跳过处理不及的中间画面；暂停时等帧，时间回退由流水线重置。地图、内参、话题和超时见 [仿真视觉配置](gazebo/vision.json)，连续接入与测试步骤见 [使用说明](gazebo/README.md)。输入层不使用世界真值进行定位。

## 14. 运算量级与 Gazebo 实测预算（2026-12-04）

### 14.1 计算范围与输入规模

目前计算的是相机在场地中的位置/方向，以及检测中心投影到固定高度平面的目标坐标。内部 `CameraPose` 有 R(3×3)/t(3×1)，对外 pose 给 x、y、yaw；object 给目标 x、y。**没有估计玩偶自身朝向或完整 6DoF，也没有运行 YOLO。** 因此以下不能当作“多类别玩偶识别+玩偶姿态网络”的算力预算。

| 参数 | 当前值 |
|---|---|
| 相机 | 1280×720，RGB 8 位三通道，30 帧/仿真秒 |
| 定位地图 | 1600×1200，3.2×2.4 米，每像素 2 毫米 |
| 每帧像素 P | 921,600 |
| 单帧 RGB 载荷 | 2,764,800 字节，即 2.7648 MB（十进制） |
| 原始相机载荷速率 | 82.944 MB/s，不含协议头，也不等于全部内存带宽 |
| 地图特征 Nm | 实测 6000 个，描述子维度 D=128，float32 |
| 样本画面特征 Nq | 独立 SIFT 实测 1835 个，随位置和画面变化 |
| 全局定位周期 | 200 ms，正常约 5 次/仿真秒；失效恢复可能增加尝试 |
| 光流 | 全局校准之间逐帧，21×21 窗口，最多 4 层、每层最多 30 次迭代，双向检查 |
| 颜色检测周期 | 100 ms，正常约 10 次/仿真秒；两段 HSV，5×5 椭圆核 |
| 目标 | 当前 1 个红球代理；目标账本按同类距离关联 |

### 14.2 分模块计算量怎么算

这里的 O 表示数据规模增长关系，不是精确浮点指令数。L 表示尺度空间/滤波工作量，K 是跟踪点数，M 是进入几何验证的点对数，H 是多假设数，I 是 RANSAC 迭代数，V 是 FLANN 实际访问候选数，B 是检测数，A 是账本对象数。

| 模块 | 量级或计算方式 | 当前解释 |
|---|---|---|
| RGB→BGR、灰度、复制 | O(P) | 每帧若干次全图读写；RGB→BGR 单次至少读写合计 6P 字节 |
| 地图 SIFT | 近似 O(Pmap×L + Nm×D) | 初始化执行；选 6000 点不代表只扫描 6000 个像素 |
| 当前图 SIFT | 近似 O(P×L + Nq×D) | 每次全局定位执行，包含多尺度高斯滤波、极值检测和描述子 |
| FLANN | 建索引成本 + O(Nq×V×D) 搜索工作量；最坏可接近 O(Nq×Nm×D) | 5 棵 KD 树、checks=64 是搜索设置，不等于精确访问 64 个描述子 |
| 比率过滤/排序 | O(Nq + M log M) | 比率筛选后按距离排序并去除地图点重复匹配 |
| RANSAC 单应 | 粗略 O(H×I×M) | H≤6，每次 findHomography 的 maxIters=2000；支持自适应提前停止 |
| 双向 LK | O(P) 金字塔 + O(2×K×4×J×21²)，J≤30 | 跟踪点越多成本越高，实际通常提前收敛 |
| R/t、光心与 yaw | 固定规模小矩阵，O(1) | 3×3 矩阵运算、SVD、atan2；与图片像素数无关 |
| HSV 目标检测 | O(P×色域数 + P×形态学核工作量) | 遍历像素、六次基本膨胀/腐蚀，再处理轮廓 |
| 目标反投影 | O(B) | 每个目标是一条射线与固定高度平面求交 |
| 账本关联 | O(B×A) | 当前逐一查找最近同类对象；目标多时才明显增长 |

数值展开：

- 地图描述子本体：6000×128×4=3,072,000 字节（3.072 MB）；不含地图、SIFT 金字塔和索引。
- 如果暴力匹配 1835 个查询点到 6000 个地图点，需要 1835×6000×128≈**14.09 亿个描述子分量比较**。当前实际使用 FLANN，不能把此数当成实际运算量。
- 若仅为直观估算取 V=64，则查询部分是 1835×64×128≈1503 万个分量；实际还存在树遍历、建索引及预算实现细节。
- RANSAC 用四点估计单应，理想独立采样下 I≈ceil(log(1-p)/log(1-w⁴))。p=0.999、内点率 w=0.5 时约 108 次；w=0.3 时约 850 次；w=0.2 时约 4314 次，当前单次调用上限为 2000。多假设和重拟合还会增加工作。
- K=60 时，LK 设置给出的窗口像素迭代上界为 2×60×4×30×21²=**635 万次**，另加金字塔；这不是实测迭代次数，更不是 635 万 FLOPs。
- 5×5 椭圆核实际有 17 个非零位置。开运算两次基本操作，闭运算迭代 2 对应四次，共六次。朴素实现约 6×17×921600=**9400 万次邻域访问/每次检测**；SIMD、边界及实现优化会影响实际指令和耗时。

**当前 FLANN 调用会重复建索引：**[Localizer.cpp](cpp/Localizer.cpp) 使用 `knnMatch(query, train, ...)` 重载，OpenCV 为其创建临时 matcher，再添加/训练地图描述子；不能把地图描述子已缓存误认为索引也已缓存。该行为可对照 [OpenCV 4.10 源码](https://github.com/opencv/opencv/blob/4.10.0/modules/features2d/src/matchers.cpp#L541)。SIFT 默认尺度层设置见 [官方文档](https://docs.opencv.org/4.10.0/d7/d60/classcv_1_1SIFT.html)。

### 14.3 实际测量

机器：Ryzen 9 9955HX，16 核/32 线程；Release，OpenCV 4.10，OpenCV 线程数 32。使用独立通信分组、新建静止小车的同一 Gazebo 场景；测量时电脑还有两个其他 Gazebo GUI/world 进程，不能视为完全空闲机器基准。

工具 [profile_vision.cpp](tools/profile_vision.cpp) 预热 10 帧后测量 180 个实际处理帧。保留结果 JSON 构造但以计数输出端替代文件/终端，关闭 PNG 保存；Gazebo 渲染时间不计入 Pipeline。所有 CPU 时间只属于视觉进程，不包含 Gazebo 进程。

| 项目 | 样本数 | 平均 | P95 | 最大 |
|---|---:|---:|---:|---:|
| 全局定位调用 | 45 | 122.35 ms | 127.54 ms | 129.08 ms |
| 光流定位调用 | 135 | 1.84 ms | 2.09 ms | 2.56 ms |
| 检测阶段（含启用时的账本/消息构造） | 89 | 2.09 ms | 2.33 ms | 2.46 ms |
| 整个 Pipeline 调用 | 180 | 33.16 ms | 126.75 ms | 131.30 ms |
| read 等待及交接 | 180 | 17.87 ms | 31.42 ms | 125.57 ms |

read 等待大多是等新相机消息，**不是额外 17.87 ms 的图像运算，也不是相机曝光到结果的端到端延迟**。当前阶段计时也无法提供严格的曝光到结果延迟。

独立样本微基准（采样结束后另做，不能机械相加冒充同一帧的细分计时）：

| 操作 | 平均耗时 |
|---|---:|
| 当前图 SIFT | 63.51 ms |
| FLANN 建索引+查询 | 50.90 ms |
| 单应→相机 R/t | 0.444 微秒 |
| R/t→x/y/yaw | 0.089 微秒 |
| 一个目标反投影 | 0.078 微秒 |

这说明成本集中在图像特征，而不是最后求几个坐标和角度。极小函数的循环计时只说明量级，不作为目标板上的固定延迟保证。

本次 180 帧均定位有效，其中 135 帧来自跟踪，检测执行 89 次。连续窗口耗时 **9.189 秒**，覆盖 **9.033 个仿真秒**，输出约 **19.59 个处理帧/真实秒**。相机标称 30 帧/仿真秒，窗口内约有 271 帧输入，只保留最新帧的策略会跳过约三分之一，不表示相机降到了 20 Hz。

同窗口视觉进程 CPU 时间为 **44.90 CPU 秒**，相当于该窗口内平均使用约 **4.89 个逻辑 CPU 的满载时间**（Linux 单核计法约 489%），不是 44.90 秒响应延迟，也不能直接换算为 GFLOPS。流水线测量阶段峰值 RSS 为 **910.8 MiB**，包含初始化/SIFT 临时内存和运行时，不是仅 3 MB 的描述子内存；包含额外微基准后的整进程峰值为 1024.8 MiB，二者不能混用。

另直接运行正常 `vision_node`，启用默认 JSON 文件输出与每十帧保存 PNG：180 帧均定位有效，保存 18 张图片，含启动/退出耗时 **9.57 秒，约 18.81 帧/秒**，进程峰值 RSS 920.7 MiB。此独立运行与上述预热窗口口径不同，不能把两者差值全部归因为 PNG 编码。

### 14.4 如何做频率与最坏情况预算

按目标输入 30 Hz、全局校准 5 Hz、检测 10 Hz，若其余 25 帧全部跟踪成功：

`每仿真秒的算法服务耗时 ≈ 5×122.35 + 25×1.84 + 10×2.09 ≈ 679 ms`

还需加灰度、复制、输入消息转换、输出 I/O 和调度成本。这是按测量墙钟耗时构造的串行服务预算，**不是单核 CPU 预算或 FLOPs**；调用内部已经使用多线程。

平均服务预算小于一秒也不保证每帧 33.3 ms 内返回：一次全局调用约占 3.7 个相机帧周期，当前同步处理和最新帧策略会产生间歇丢帧。若持续丢跟踪、每帧都进入全局搜索，处理率还可能退化到约 8 帧/秒或更低；多假设/误匹配场景可能比本次静止样本更慢。

优先优化候选为缓存 FLANN 地图索引、评估降低全局搜索分辨率、缩小有效地面区域、把较慢全局校准与快速跟踪解耦。应分别验证定位准确度及失败恢复，不能只追求更高 FPS。图片宽高都减半时，像素循环项约为四分之一，但地图索引等固定项不会随之四分之一。

Gazebo 本身另外承担 1 ms 步长（目标约 1000 步/仿真秒）的物理推进、相机 30 Hz 渲染、GUI 等工作；本次未用 GPU/渲染器 profiler 统计其 FLOPs/显存。部署时通常不运行 Gazebo，这些不能与车载视觉算法算力相加当作目标板需求。未来 YOLO、多玩偶方向/姿态网络也需要另加预算，本次数值不能覆盖这些尚未实现的能力。

复测（仓库根目录，终端一启动新分组，结束后 Ctrl+C 停止）：

```bash
VISION_GZ_PARTITION=vision_cost_profile ./feature/vision/gazebo/run.sh --server -r
```

终端二：

```bash
env -u LD_LIBRARY_PATH -u CMAKE_PREFIX_PATH cmake -S feature/vision \
  -B feature/vision/build-gazebo -DVISION_WITH_GAZEBO=ON -DCMAKE_BUILD_TYPE=Release
env -u LD_LIBRARY_PATH cmake --build feature/vision/build-gazebo --target vision_profile --parallel 4
cd feature/vision
VISION_GZ_PARTITION=vision_cost_profile ./gazebo/gz.sh --exec \
  ./build-gazebo/vision_profile gazebo/vision.json 180 build-gazebo/profile_gazebo.csv
```

原始 CSV、汇总及正常主程序记录在本机 `build-gazebo/profile_gazebo.csv`、`profile_gazebo_summary.txt`、`profile_main_time.txt`、`profile_main_results.jsonl`。这些为生成数据，不提交为源代码。数据来自正常完成的测量；微基准开始前解除输入订阅，避免图像回调干扰单项计时。
