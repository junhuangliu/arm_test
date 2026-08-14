# tests 目录内容总结

本项目为基于 ROS2 (Jazzy) + Cartographer + Nav2 的差速小车导航与舵机机械臂调试工程。`tests` 目录存放各类测试与配置文件，共 7 个文件。

## 目录结构

| 文件 | 类型 | 作用 |
|------|------|------|
| `nav2_dynamic_params.yaml` | 配置 | Nav2 导航参数（控制器、代价地图、规划器） |
| `navgetion_send.py` | Python | 订阅 `/cmd_vel` 转发到 STM32 串口（基础版） |
| `navigation_send_2.py` | Python | 串口转发升级版，支持断线自动重连 |
| `servo360_mapping_test.c` | C | 360° 连续旋转舵机映射测试 |
| `servo_position_test.c` | C | 位置舵机测试 |
| `slam_nav.sh` | Shell | 一键启动建图与导航全套节点 |
| `note.md` | 文档 | 导航调参问题与解决记录 |

---

## 1. 参数配置 — `nav2_dynamic_params.yaml`

Nav2 三大核心组件的参数配置：

- **amcl**：仅设置 `use_sim_time: false`
- **bt_navigator**：使用自定义行为树 `/home/rpi-3ul/my_navigate.xml`，`recovery_behavior_enabled: false`（暂时关闭恢复）
- **controller_server**：使用 `RegulatedPurePursuitController`
  - 最高线速度 0.3，最高角速度 0.4
  - `rotate_to_heading_min_angle: 0.4`（仅大误差时旋转，避免振荡）
  - `approach_velocity_scaling_dist: 0.1`（缩小减速距离）
  - `min_approach_linear_velocity: 0.2`
- **global_costmap**：resolution 0.05，inflation_radius 0.2，成本缩放系数 5.0
- **local_costmap**：rolling window 5×5，分辨率 0.05，inflation_radius 0.2
- **planner_server**：`NavfnPlanner`，tolerance 0.5

## 2. 串口通信节点 — `navgetion_send.py` / `navigation_send_2.py`

两者均为 ROS2 节点，作用相同：订阅 `/cmd_vel`，把线速度/角速度格式化成 `L:x,A:y` 字符串，通过虚拟串口发送给 STM32 下位机（10Hz）。

- **共同点**：
  - 通过 VID:PID `0483:5740` 或描述含 `STM32` 自动识别串口（波特率 115200）
  - 数据未变化时跳过发送，避免重复
  - 发送缓冲区超 128 字节时跳过（防阻塞）
  - 非阻塞读取 STM32 回复
- **差异（升级版 navigation_send_2.py）**：
  - 启动时若未检测到串口，不再直接报错退出，而是每 1 秒自动重连
  - 运行中访问串口异常（设备断开等）也会自动关闭并触发重连

#### 两版本对比

| 对比项 | `navgetion_send.py`（基础版） | `navigation_send_2.py`（升级版） |
|--------|-------------------------------|----------------------------------|
| 初始串口连接 | 失败直接 `raise RuntimeError` 退出 | 失败不退出，每 1 秒自动重连 |
| 断开重连 | 无，串口异常后只能重启节点 | 异常自动关闭并触发重连，成功后取消定时器 |
| 发送前串口检查 | 未就绪报 `error` 跳过 | 未就绪仅 `warn`，由定时器重连 |
| `out_waiting` 访问异常 | 未单独捕获 | 捕获并视为串口失效 → 关闭串口、触发重连 |
| 写入异常处理 | 仅捕获 `serial.SerialException` 报错，无恢复 | 异常后关闭串口、置 `ser=None`、触发重连 |
| `destroy_node` | 只关闭串口 | 先取消重连定时器再关闭串口 |
| 新增配置/对象 | 无 | `RECONNECT_INTERVAL=1.0`、`reconnect_timer`、`attempt_connect()` |

> 注：基础版文件名 `navgetion_send.py` 与标准拼写 `navigation` 不一致。

## 3. 舵机测试 — `servo360_mapping_test.c` / `servo_position_test.c`

两段独立于单片机的 C 单元测试（mock 掉 `HAL_TIM_PWM_Start/Stop`，用 `assert` 验证）：

- **servo360**：360° 连续旋转舵机，将速度 `[-1, 1]` 映射到 PWM 比较值（1000/1500/2000us），测试 `Servo360_Init/SetSpeed/Stop/DeInit/SpeedToCompare`，包含边界与 NAN 处理
- **servo_position**：位置舵机，将位置 `[-1, 1]` 映射到 PWM（500/1500/2500us），测试 `ServoPosition_*` 系列函数

## 4. 启动脚本 — `slam_nav.sh`

一键拉起建图 + 导航全套流程，并带 `trap cleanup` 退出自动清理：

1. 清理残留雷达进程
2. 启动 sllidar 雷达，验证 `/scan` 有数据（最多重试 3 次，失败退出）
3. 发布 base_link → laser 静态 TF
4. 启动 Cartographer 建图节点 + 占用栅格地图发布
5. 按依赖顺序启动 Nav2：global/local costmap → controller/planner/behavior/bt_navigator
6. lifecycle_manager 自动激活全部生命周期节点
7. 启动 RViz2（有自定义配置则使用）

> 注意：配置文件路径为机器人端绝对路径 `/home/rpi-3ul/`，需部署到树莓派上使用。

## 5. 调试笔记 — `note.md`

记录了导航调试中遇到的问题与解决办法：

- **直行速度异常**：Regulated Pure Pursuit 过早触发"接近目标"减速导致线速度卡在 0.05 → 调小 `approach_velocity_scaling_dist`、调大 `min_approach_linear_velocity`，以及调整旋转相关阈值
- **避障半径过小**：`inflation_radius` 从 0.05 改为 0.2
- **频繁 abort（105/106/107）**：需配置 STM 上电自启动（systemd 服务 `stm-listen.service`）
- **进行中**：`STMcom.py` 已添加障碍物位置、新增 `obstacles.py`，但尚未集成进 `slam_nav.sh` 启动脚本

---

总体而言，该目录是车的建图/导航调试环境，配套了下位机串口通信节点、导航参数、一键启动脚本，以及舵机底层驱动测试。
