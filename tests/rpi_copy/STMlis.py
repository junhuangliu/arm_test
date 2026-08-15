#!/usr/bin/env python3
# -*- coding: utf-8 -*-

import serial
import subprocess
import sys
import signal
import os

# ===== 配置 =====
PORT = '/dev/ttyACM0'
BAUDRATE = 115200
TRIGGER = 'START'
SCRIPT = './slam_nav.sh'
# =================

child_proc = None

def cleanup(signum=None, frame=None):
    global child_proc
    if child_proc and child_proc.poll() is None:
        print("\n终止子进程...")
        child_proc.terminate()
        try:
            child_proc.wait(timeout=2)
        except subprocess.TimeoutExpired:
            child_proc.kill()
    sys.exit(0)

signal.signal(signal.SIGINT, cleanup)
signal.signal(signal.SIGTERM, cleanup)

def main():
    global child_proc

    try:
        ser = serial.Serial(PORT, BAUDRATE, timeout=1)
        print(f"✅ 串口 {PORT} 已打开，等待 '{TRIGGER}' ...")

        # 发送 READY 给下位机
        ser.write(b"READY")
        ser.flush()  # 确保数据发出
    except Exception as e:
        print(f"❌ 无法打开串口: {e}")
        sys.exit(1)

    while True:
        try:
            line = ser.readline().decode('utf-8', errors='ignore').strip()
            if not line:
                continue

            # 如果不想看到接收的每一行，注释掉下面这行（或删除）
            # print(f"📩 收到: {line}")

            if TRIGGER in line:
                print("🚀 触发！启动脚本...")

                if child_proc and child_proc.poll() is None:
                    print("⚠️ 已有子进程，终止旧进程...")
                    child_proc.terminate()
                    child_proc.wait()

                # 直接输出到终端（stdout/stderr 继承父进程）
                child_proc = subprocess.Popen(
                    ['bash', SCRIPT],
                    stdout=None,   # 直接显示到终端
                    stderr=None,
                    cwd=os.path.dirname(SCRIPT) or None
                )
                print(f"✅ 脚本已启动，PID: {child_proc.pid}")

                # 可选：等待一小段时间让子进程开始输出，然后父进程继续循环
                # 无需特殊操作，子进程的输出会实时显示在当前终端

        except KeyboardInterrupt:
            break
        except Exception as e:
            print(f"❌ 错误: {e}")
            break

    cleanup()

if __name__ == '__main__':
    main()
