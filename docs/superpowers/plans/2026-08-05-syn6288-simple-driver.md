# SYN6288 Simple Driver Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Create a small STM32 HAL SYN6288 driver whose only text input is a UTF-8 C string.

**Architecture:** `SYN6288_Init()` stores one UART pointer. `SYN6288_Speak()` validates and decodes UTF-8 directly into one protocol-frame buffer as UTF-16BE, appends XOR, and sends it with blocking `HAL_UART_Transmit()`.

**Tech Stack:** C11, STM32 HAL UART, host GCC assertions, CMake ARM firmware build.

---

### Task 1: Define behavior with a failing host test

**Files:**
- Create: `tests/stubs/main.h`
- Create: `tests/syn6288_test.c`

- [ ] **Step 1: Add the minimal HAL UART stub**

Define `HAL_StatusTypeDef`, `UART_HandleTypeDef`, and the `HAL_UART_Transmit()` declaration required by the driver.

- [ ] **Step 2: Add protocol and validation tests**

Test the public API with captured UART bytes. Verify initialization, the UTF-8 string `"你A"`, a four-byte UTF-8 code point, invalid UTF-8, an empty string, an oversized converted string, and HAL transmit failure.

- [ ] **Step 3: Run the test and verify RED**

Run:

```powershell
gcc -std=c11 -Wall -Wextra -Werror -Itests/stubs -IUser tests/syn6288_test.c User/SYN6288.c -o build/syn6288_test.exe
```

Expected: compilation fails because `SYN6288.h` and `SYN6288.c` do not exist.

### Task 2: Implement the minimal UTF-8-only driver

**Files:**
- Create: `User/SYN6288.h`
- Create: `User/SYN6288.c`
- Test: `tests/syn6288_test.c`

- [ ] **Step 1: Define the public API**

Expose only:

```c
void SYN6288_Init(UART_HandleTypeDef *huart);
SYN6288_Status SYN6288_Speak(const char *utf8Text);
```

Define result values for success, uninitialized driver, invalid argument, invalid UTF-8, oversized text, and UART failure. Document all public declarations with UTF-8 Chinese Doxygen comments.

- [ ] **Step 2: Implement UTF-8 decoding and frame generation**

Decode valid one- through four-byte UTF-8 sequences, reject overlong sequences, surrogate code points, truncated sequences, and values above `U+10FFFF`. Write UTF-16BE units directly at frame offset 5, using a surrogate pair above `U+FFFF`.

Build the frame as:

```text
FD LEN_H LEN_L 01 03 UTF16BE... XOR
```

Limit converted text to 200 bytes and send through the UART saved by `SYN6288_Init()`.

- [ ] **Step 3: Run the host test and verify GREEN**

Run the GCC command from Task 1 and then:

```powershell
build\syn6288_test.exe
```

Expected: both commands exit 0 without warnings or assertion failures.

### Task 3: Verify firmware integration

**Files:**
- Verify: `User/SYN6288.h`
- Verify: `User/SYN6288.c`

- [ ] **Step 1: Build the STM32 firmware**

Run:

```powershell
cmake --build --preset Debug
```

Expected: build exits 0 and links `arm_test.elf` with `User/SYN6288.c`.

- [ ] **Step 2: Verify UTF-8 source encoding and scope**

Confirm both driver files decode as strict UTF-8, contain Chinese Doxygen comments, and expose no GB2312, GBK, BIG5, raw-frame, asynchronous, or response-receive APIs.

The workspace has no `.git` directory, so commit steps are intentionally omitted.
