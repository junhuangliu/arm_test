# AGENTS.md

STM32H743 (Cortex-M7) robotic-arm firmware, plus an independent ROS2/Cartographer/Nav2 RPi navigation stack. Two very different halves live in one repo.

## Two halves of the repo

- **Firmware (this dir):** CMake cross-compile `arm-none-eabi` target, output `arm_test.elf`. Entry `Core/Src/main.c`.
- **`tests/` RPi side:** Python ROS2 nodes + Nav2 params + shell launcher for a Raspberry Pi. Lives on the robot under absolute paths like `/home/rpi-3ul/` — deploy to the RPi, don't run here. `tests/rpi_copy/` is a working sub-copy of the same scripts.

## Build (firmware)

Requires `arm-none-eabi-gcc`, Ninja, CMake >= 3.22 on PATH. Toolchain: `cmake/gcc-arm-none-eabi.cmake` (also present but unused: `cmake/starm-clang.cmake`).

```
cmake --preset Debug
cmake --build --preset Debug
```

- Output: `build/Debug/arm_test.elf`.
- Release: use `--preset Release`.
- Keil alternative: `MDK-ARM/arm_test.uvprojx`.

## STM32CubeMX generated code — `Core/`

`Core/` (main.c, gpio.c, tim.c, usart.c, dma.c, stm32h7xx_*.c) and `Drivers/` are CubeMX-generated from `arm_test.ioc`. Regenerating via CubeMX **overwrites manual edits** outside `USER CODE BEGIN/END` blocks — make application changes inside those markers or in `User/`. Application modules are `User/*.c`, globbed automatically by the top-level `CMakeLists.txt` (no per-file registration needed).

## Tests in `tests/`

- `servo_position_test.c`, `servo360_mapping_test.c`: **host-compiled** C unit tests (not part of the firmware CMake build). They `#include` `User/servo_*.h` but mock `HAL_TIM_PWM_Start/Stop` inline and use `assert`. Compile/run them on the host with a desktop gcc, e.g. `gcc -I../../User servo_position_test.c ../../User/servo_position.c -lm` — do **not** build them through the firmware CMake targets (those force the arm toolchain and linker script).
- The RPi files are config/test assets, not firmware.

## Flash / debug

```
openocd -f openocd_daplink.cfg -c "program build/Debug/arm_test.elf verify reset exit"
```

Use the MSYS2 OpenOCD (`C:\msys64\mingw64\bin\openocd.exe`). DAPLink/CMSIS-DAP over SWD, GDB server on :3333.

## Key conventions / gotchas

- C11. Do not add comments unless asked (repo code has essentially none).
- `-O0` Debug, `-Os` Release; `-fdata-sections -ffunction-sections` + `--gc-sections`.
- Firmware serial protocol: USART1 consumes comma-separated servo positions `x,y,z` in `[-1.0, 1.0]`.
- The `README.md` is authoritative on hardware pin mappings and the serial protocol.
