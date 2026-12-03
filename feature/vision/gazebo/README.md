# 摄像头小车与复杂背景 Gazebo 场景

这是视觉项目的独立 Gazebo 仿真场景：双轮差速小车、车载 RGB 相机、3.2×2.4 米复杂纹理场地、场外蓝色区域、5 厘米黄色边线和一个目标代理球。不需要 ROS，不从网上下载模型。

**正式比赛背景和玩偶样式尚未确定。当前图案和红球仅供开发验证，不能当作官方场地或正式识别对象。** 场地尺寸和边界安排按项目现有规则记录设置；正式场地的尺寸口径仍需实测核对。

## 1. 一条命令打开

在仓库根目录执行：

```bash
./feature/vision/gazebo/run.sh
```

也可以从任意目录执行绝对路径：

```bash
/home/liuqichen121/TheCode/feature/vision/gazebo/run.sh
```

图片和模型已经放在仓库里，启动场景不需要先编译视觉程序。脚本自动选择 `gz-zh`（未安装则使用系统 `/usr/bin/gz`）、清理本次进程的 ROS 库/插件路径、加载本目录完整界面，并使用独立通信分组 `vision_zh_ark`。这些设置不修改父终端或全局配置。

世界默认开始运行。窗口应有三维场景、实体树、播放控制、键盘说明和车载相机面板。**不要再在窗口中手动加载这份 GUI 配置**，否则会重复创建只能初始化一次的插件。如果已运行过本场景，先关闭原窗口及其启动终端内的进程，再启动一次，避免同分组出现两个 server。

## 2. 键盘驾驶

先点击 Gazebo 的三维画面，使窗口获得键盘焦点，再操作：

| 按键 | 动作 | 前后速度 | 角速度 |
|---|---|---|---|
| ↑ | 直行前进 | +0.20 m/s | 0 |
| ↓ | 直行后退 | -0.20 m/s | 0 |
| ← | 原地左转 | 0 | +0.80 rad/s |
| → | 原地右转 | 0 | -0.80 rad/s |
| S | 停车 | 0 | 0 |

**按键设置保持速度，松开按键不会自动停车；按 S 停车。** 这是 Gazebo 内置 KeyPublisher 的按下事件机制。按另一个方向会完整替换上一条速度命令，所以直行后再按左键会转为原地旋转，不会继续向前拐弯。不需要组合按键。

底部播放按钮控制整个仿真的运行/暂停；暂停后车和相机数据都停止推进。空格保留给 Gazebo 自身的播放/暂停快捷键，停车请用 S。视图移动只是移动观察相机，不会驾驶小车。

## 3. 场景、模型和相机在哪里改

| 文件 | 作用 | 常改内容 |
|---|---|---|
| [worlds/vision_arena.sdf](worlds/vision_arena.sdf) | 完整世界、灯光、地面、目标和按键映射 | 小车初始位置、目标位置、背景和速度命令 |
| [models/vision_car/model.sdf](models/vision_car/model.sdf) | 可复用小车模型 | 车体尺寸、轮距、轮半径、相机高度/角度/分辨率 |
| [models/vision_car/model.config](models/vision_car/model.config) | 模型元数据 | 名称、描述和 SDF 版本 |
| [materials/textures/complex_map.png](materials/textures/complex_map.png) | 地面正射图，也是定位地图 | 替换复杂背景 |
| [meshes/arena.dae](meshes/arena.dae) | 地面网格和纹理 UV | 场地尺寸、图片与场地的方向关系 |
| [gui.config](gui.config) | 完整 GUI，包括键盘和相机画面 | 初始观察视角、显示面板 |
| [run.sh](run.sh) | 场景启动入口 | GUI/server 模式 |
| [gz.sh](gz.sh) | 工具统一环境 | 通信分组、系统/汉化启动器 |
| [run_vision.sh](run_vision.sh) | 编译并启动连续视觉处理 | 帧数上限、记录和标注输出参数 |
| [vision.json](vision.json) | 当前场景的视觉配置 | 图像话题、超时、内参、地图和识别参数 |
| [../tools/make_gazebo_map.cpp](../tools/make_gazebo_map.cpp) | 地图生成工具 | 复用已有合成器生成非周期复杂图案 |
| [tests/check_scene.cpp](tests/check_scene.cpp) | 真实 Gazebo 集成检查 | 相机、定位、按键映射、物理运动及停车检查 |

模型默认参数：

- 车体长宽 0.22×0.16 米，轮半径 0.04 米，左右轮轴间距 0.22 米。
- 两个驱动轮加前后低摩擦支撑球，支撑球是简化结构，不是真实万向轮机构。
- 初始场地位置 x=0.4、y=0.4 米，车头朝 +y，yaw=90°。
- 模型原点在驱动轮轴上，初始 z=0.041 米，落地后约为 0.04 米。
- 相机中心相对模型 z=0.46 米，落地后离地约 0.50 米；镜头位于两驱动轮之间的正上方。
- 相机向下俯视 35°，水平视场角 100°，1280×720，30 Hz，理想针孔且无畸变。
- 红球中心为 (1.2,1.4,0.06) 米，半径 0.06 米；视觉上是球，不是待识别动物模型。

Gazebo 的相机默认朝局部 +x；这里正 pitch=0.6108652382 弧度让它朝地面。项目的 OpenCV 相机坐标为右/下/前，读取 RGB 时还需转换为 BGR。这些是传感器数据适配要求，不要直接将两套相机轴混用。

当前运动模型没有自动避障、边界限位和机械臂。蓝色区域下方仍有碰撞平面，小车可以驶出图案区；需要靠驾驶控制返回，或重启场景恢复初始位置。

## 4. 更换地面图案

默认 [complex_map.png](materials/textures/complex_map.png) 为 1600×1200 像素。地图铺设在 x∈[0,3.2]、y∈[0,2.4]，所以每像素 2 毫米。场地原点在图片左下角，图片顶边对应 y=2.4；与视觉项目的 GroundMapper 一致。蓝布、黄线不包含在定位地图中，黄线内沿定义图案区域。

要生成另一张同类图案，关闭场景后在视觉目录执行：

```bash
cd /home/liuqichen121/TheCode/feature/vision
cmake -S . -B build
cmake --build build --target vision_make_map --parallel 4
./build/vision_make_map gazebo/materials/textures/complex_map.png 42
```

最后的 `42` 为随机种子；默认图片使用种子 7。相同种子可重现同一图片。

以后拿到真实设计稿，可将**不含边框、无透视畸变、宽高比 4:3** 的正射图片替换到相同路径，再重启 Gazebo。图像被用作整块场地图案，不是重复平铺；若物理尺寸改变，要同步改网格、边线、初始位置和视觉配置。不要用带透视的相机截图直接当地图。

## 5. 数据话题和视觉项目的关系

用本项目包装器查看话题，它会使用与仿真相同的版本和分组：

```bash
./feature/vision/gazebo/gz.sh topic -l
./feature/vision/gazebo/gz.sh topic -i -t /vision_car/camera
./feature/vision/gazebo/gz.sh topic -e -t /keyboard/keypress
```

| 话题 | 类型/用途 |
|---|---|
| `/keyboard/keypress` | `gz.msgs.Int32`，GUI 的 Qt 按键编码 |
| `/model/vision_car/cmd_vel` | `gz.msgs.Twist`，车体前向 linear.x、偏航 angular.z |
| `/vision_car/camera` | `gz.msgs.Image`，RGB 图像及仿真时间戳 |
| `/vision_car/camera_info` | 相机信息和内参 |
| `/model/vision_car/odometry` | 差速轮式里程计，可能因打滑与世界真实位置不同 |
| `/world/vision_arena/dynamic_pose/info` | 世界真实位姿，用于评估，不作为视觉定位输入 |

`vision_node` 已接入连续 Gazebo 图像源。保持终端一的场景运行，在终端二执行：

```bash
/home/liuqichen121/TheCode/feature/vision/gazebo/run_vision.sh
```

第一次会配置和编译带 Gazebo 输入的 `build-gazebo/vision_node`，以后复用增量构建。脚本切换到视觉目录再加载 [vision.json](vision.json)，因此不受启动目录影响。它不会另起一个仿真世界。

运行后在 Gazebo 窗口继续用方向键驾驶；视觉程序持续输出 `pose`、`target`、`object` JSON 行。`pose.valid=false` 表示当前没有可靠定位；场内二维检测仍可输出。默认结果追加到 `../build-gazebo/results.jsonl`，每十张**处理帧**保存一张标注到 `../build-gazebo/frames/`；Gazebo 自带相机面板显示原图，识别框和位姿可查看这些标注图片。结果文件为追加模式，多次运行的帧号会重新从零开始，标注同名文件会覆盖。

只验证有限帧数或换输出目录：

```bash
./feature/vision/gazebo/run_vision.sh --max-frames 60 \
  --record build-gazebo/check-results.jsonl --dump build-gazebo/check-frames
```

脚本参数透传给现有 `vision_node`。相对输出路径按视觉目录解释；Ctrl+C 停止视觉程序，不关闭 Gazebo。

数据路径为：`gz.msgs.Image → GazeboFrameSource → Frame(BGR、仿真时间) → Pipeline → JSON/标注`。输入层不订阅世界位姿和里程计，不把真值作为定位先验。图像格式支持 8 位 RGB/BGR/RGBA/BGRA/灰度，包含行末 padding；错误尺寸、截断消息、无效时间或不支持的格式会明确报错。色彩转换后的图像独立拥有内存，不引用已销毁的消息。

回调只保留**一张最新帧**，视觉计算落后时跳过中间帧，避免积压越来越旧的画面。帧号按实际处理次数计数，不等于相机发布总帧数；时间始终使用图像消息的纳秒仿真时间。仿真重置导致时间回退时，已有 Pipeline 会重置定位先验、调度和目标账本。

`gazebo.topic` 默认 `/vision_car/camera`；`gazebo.waitTimeoutMs` 控制等待下一张图的墙钟超时。通用默认值为 30000 毫秒，本场景配置为 **0（无限等待）**，所以暂停后视觉程序安静等帧，恢复播放后继续；不会重复处理旧帧。没有启动场景或分组不一致时也会等待，可设为 10000 让它十秒后明确报错。通信分组与 GUI 都使用 `VISION_GZ_PARTITION`，脚本自动转换为 `GZ_PARTITION`。

[vision.json](vision.json) 已设置当前地图、3.2/2.4 米场地、0.5 米相机高度和 1280×720 分辨率。100° HFOV 对应 fx=fy≈537.024，cx=640、cy=360，畸变为零。当前使用这组已知参数，**不会自动读取 camera_info 覆盖内参**；修改 SDF 相机参数时必须同步配置，并用 camera_info 核对。

手工构建时使用 `cmake -S feature/vision -B feature/vision/build-gazebo -DVISION_WITH_GAZEBO=ON`，然后可在视觉目录执行 `./gazebo/gz.sh --exec ./build-gazebo/vision_node --config gazebo/vision.json --source gazebo`。普通 `build/` 默认不依赖 Gazebo，未开启此选项时选择 gazebo 会输出明确提示。clangd 对 Gazebo 专用文件使用 `build-gazebo/compile_commands.json`。

## 6. 验证与故障排查

2026-12-03 在本机系统 Transport 15.2.0 / Gazebo Sim 10.7.0 上验证：普通构建七项 CTest 通过；启用输入后八项通过。真实场景静止连续处理 180 帧，180 帧有效定位；另一段包含短距离前进、左右小幅旋转、暂停恢复和一次世界重置的 180 帧，也全部输出有效定位，产生 88 条二维检测和 86 条对象观测。位置 y 随移动从约 0.40 变到 0.52 米，航向覆盖约 81.6°～90.9°；时间归零一次后处理继续。次数是本次场景统计，非性能保证。

另验证了转向场外、可见图案过少的情况：程序会输出 `valid=false`，而非继续输出旧位置。需要将车头转回有足够地面纹理的方向才能恢复。以上不替代真实场地、官方玩偶、多类别模型及抓取精度验收。

模型/世界静态检查：

```bash
./feature/vision/gazebo/gz.sh sdf -k feature/vision/gazebo/worlds/vision_arena.sdf
./feature/vision/gazebo/gz.sh sdf -k feature/vision/gazebo/models/vision_car/model.sdf
```

可选集成检查需要系统 Gazebo Transport/Msgs 开发包，只在独立测试场景中运行，它会移动小车。先关闭同分组的旧场景，再在终端一启动**暂停的**后台世界：

```bash
./feature/vision/gazebo/run.sh --server
```

终端二执行：

```bash
env -u CMAKE_PREFIX_PATH -u LD_LIBRARY_PATH cmake \
  -S feature/vision -B feature/vision/build-gazebo \
  -DVISION_GAZEBO_CHECKS=ON -DVISION_WITH_GAZEBO=ON -DCMAKE_BUILD_TYPE=Release
env -u LD_LIBRARY_PATH cmake --build feature/vision/build-gazebo \
  --target vision_gazebo_check --parallel 4
env -u LD_LIBRARY_PATH GZ_PARTITION=vision_zh_ark \
  feature/vision/build-gazebo/vision_gazebo_check \
  feature/vision/gazebo/materials/textures/complex_map.png \
  feature/vision/build-gazebo/camera.png
```

从新建暂停场景开始检查：实际渲染 1280×720 图像、定位误差小于 5 厘米和 3 度、初始目标检出、四个方向键和停车。除了轮式里程计，还检查真实物理位置，避免轮子空转造成假通过。完成后按终端一的 Ctrl+C 结束测试，再运行普通 GUI 场景。

- 窗口提示“插入插件开始使用”：通过 run.sh 启动，不能只启动 gz gui；本脚本明确指定完整 GUI。
- “Only one ... supported”：关闭这个窗口，重新运行；不要在现有窗口内叠加加载整份配置。
- `undefined symbol`：使用本目录的 gz.sh/run.sh，不要混用已 source ROS 的裸 gz 命令。
- 按键无反应：点击三维画面，确认仿真正在播放；按键只能在窗口有焦点时发送。
- 松键仍移动：这是保持命令行为，按 S 停车；暂停按钮暂停整个世界。
- 相机无更新：确认仿真未暂停，查看相机话题，检查终端渲染错误；首次加载渲染器可能较慢。
- 视觉启动后一直等帧：先运行 run.sh 并播放，确认两个启动命令使用同一个分组；设有限 waitTimeoutMs 可诊断超时。
- 连接自定义分组：启动和工具命令都设置相同的 `VISION_GZ_PARTITION`；直接写 C++ 订阅时对应设置 `GZ_PARTITION`。

按键映射与差速插件参考 [Gazebo 官方教程](https://gazebosim.org/docs/jetty/moving_robot/)，传感器系统参考 [官方 Sensors 教程](https://gazebosim.org/docs/jetty/sensors/)。
