# arm_test

基于 STM32H743IIT6 的嵌入式机械臂控制固件项目，支持多路舵机控制、电机驱动、语音合成和轻量级任务调度。

## 硬件平台

- **主控芯片**: STM32H743IIT6 (LQFP176)
- **内核**: Arm Cortex-M7 @ 200 MHz
- **调试接口**: SWD (DAPLink / CMSIS-DAP)

### 外设配置

| 外设 | 引脚 | 功能 |
|------|------|------|
| TIM8_CH1 | PC6 | 舵机 PWM - 偏航轴 (yaw) |
| TIM8_CH2 | PC7 | 舵机 PWM - 第一关节 (first_arm) |
| TIM8_CH3 | PC8 | 舵机 PWM - 第二关节 (second_arm) |
| USART1 | PA9 (TX) / PA10 (RX) | 主串口通信 |
| USART2 | PA2 (TX) / PD6 (RX) | 语音模块 (SYN6288) |
| USART3 | PB10 (TX) / PB11 (RX) | 辅助串口 + DMA |
| HSE | PH0/PH1 | 外部晶振 8 MHz |

## 项目结构

```
arm_test/
├── Core/                # STM32CubeMX 生成的核心代码
│   ├── Inc/             # 头文件
│   └── Src/             # 源文件 (main.c, 外设初始化)
├── Drivers/             # STM32 HAL 驱动库
├── User/                # 用户应用代码
│   ├── servo_position.h/c   # 位置舵机驱动
│   ├── servo360.h/c         # 360° 连续旋转舵机驱动
│   ├── DRV8870.h/c          # DRV8870 电机驱动
│   ├── pid.h/c              # PID 控制算法
│   ├── pump.h/c             # 泵控制
│   ├── SYN6288.h/c          # SYN6288 语音合成驱动
│   └── task.h/c             # 轻量级任务调度器
├── MDK-ARM/             # Keil MDK-ARM 工程文件
├── cmake/               # CMake 工具链配置
├── docs/                # 设计文档
├── tests/               # 单元测试
├── build/               # 构建输出 (git ignored)
├── CMakeLists.txt       # CMake 顶层配置
├── CMakePresets.json    # CMake 构建预设
├── arm_test.ioc         # STM32CubeMX 工程文件
└── openocd_daplink.cfg  # OpenOCD 调试配置
```

## 功能模块

### 舵机控制

- **3 路 PWM 舵机**：偏航轴、第一关节、第二关节
- 支持位置型舵机 (0°~180°) 和 360° 连续旋转舵机
- 位置输入范围：[-1.0, 1.0]，对应舵机行程两端

### DRV8870 电机驱动

- 双路 PWM 控制正反转
- 支持滑行 (Coast) 和制动 (Brake) 模式
- 占空比输入：[-1.0, 1.0] 或直接计数值

### SYN6288 语音合成

- 通过 USART2 控制 SYN6288 芯片
- 支持中文 TTS 语音播报
- 可调节音量、语速、语调

### 任务调度器

- 轻量级协作式任务管理
- 支持三种任务类型：
  - `TASK_COMMON` - 一次性任务
  - `TASK_PERIOD` - 周期性任务
  - `TASK_CONDITION` - 条件触发任务
- 任务睡眠/唤醒控制

## 构建

### 环境要求

- CMake >= 3.22
- Ninja
- GNU Arm Embedded Toolchain (arm-none-eabi-gcc)
- STM32CubeMX (可选，用于重新生成配置)

### CMake 构建

```bash
# 配置 Debug 版本
cmake --preset Debug

# 构建
cmake --build --preset Debug

# Release 版本
cmake --preset Release
cmake --build --preset Release
```

构建产物位于 `build/Debug/arm_test.elf` 或 `build/Release/arm_test.elf`。

### Keil MDK-ARM

直接用 Keil MDK 打开 `MDK-ARM/arm_test.uvprojx` 工程文件进行编译。

## 烧录与调试

### OpenOCD + DAPLink

使用项目根目录下的 `openocd_daplink.cfg` 配置文件。

```bash
# 烧录固件
openocd -f openocd_daplink.cfg -c "program build/Debug/arm_test.elf verify reset exit"

# 启动 GDB 服务器
openocd -f openocd_daplink.cfg
# 然后连接 GDB 到 localhost:3333
```

> **注意**: 建议使用 MSYS2 环境下的 OpenOCD：`C:\msys64\mingw64\bin\openocd.exe`

## 串口协议

主串口 (USART1) 接收逗号分隔的三个浮点数，分别对应三个舵机的位置：

```
x,y,z
```

- `x`: 偏航轴位置 [-1.0, 1.0]
- `y`: 第一关节位置 [-1.0, 1.0]
- `z`: 第二关节位置 [-1.0, 1.0]

示例：
```
0.5,-0.3,0.8
```

## 文档

- `docs/2026-08-05-syn6288-simple-driver.md` - SYN6288 驱动说明
- `docs/2026-08-05-syn6288-simple-driver-design.md` - SYN6288 驱动设计

## 测试

单元测试位于 `tests/` 目录：

- `servo_position_test.c` - 位置舵机测试
- `servo360_mapping_test.c` - 360° 舵机映射测试

## License

本项目基于 STM32CubeMX 生成代码，HAL 库部分遵循 STMicroelectronics 许可协议。用户代码部分为项目自有。
