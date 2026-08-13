#!/usr/bin/env python3
import rclpy
from rclpy.node import Node
from geometry_msgs.msg import Twist
import serial
import serial.tools.list_ports

# ===== 配置 =====
SEND_INTERVAL = 0.1          # 10Hz，可根据实际调整
BAUDRATE = 115200
# ================

class CmdVelToSerial(Node):
    def __init__(self):
        super().__init__('cmd_vel_to_serial')

        self.sub = self.create_subscription(Twist, '/cmd_vel', self.cmd_vel_callback, 10)
        self.latest_data = None
        self.last_sent_data = None   # 记录上次发送的内容，避免重复

        self.ser = self.find_stm32_port()
        if self.ser is None:
            self.get_logger().error("❌ 未检测到 STM32 虚拟串口")
            raise RuntimeError("No STM32 serial port found")
        else:
            self.get_logger().info(f"✅ 串口已打开: {self.ser.port}")

        self.ser.reset_input_buffer()
        self.ser.reset_output_buffer()

        self.timer = self.create_timer(SEND_INTERVAL, self.send_callback)
        self.get_logger().info("⏳ 等待 /cmd_vel 消息...")

    def find_stm32_port(self):
        ports = serial.tools.list_ports.comports()
        for port in ports:
            if "0483:5740" in port.hwid or "STM32" in port.description:
                try:
                    # write_timeout=0 非阻塞写入
                    ser = serial.Serial(port.device, BAUDRATE,
                                        timeout=0.5, write_timeout=0)
                    return ser
                except serial.SerialException as e:
                    self.get_logger().error(f"打开 {port.device} 失败: {e}")
                    continue
        return None

    def cmd_vel_callback(self, msg: Twist):
        linear_x = msg.linear.x
        angular_z = msg.angular.z
        self.latest_data = f"L:{linear_x:.3f},A:{angular_z:.3f}\n"
        self.get_logger().info(f"📩 Received: {self.latest_data.strip()}")

    def send_callback(self):
        if self.latest_data is None:
            return

        # 如果数据与上次发送的完全相同，则跳过，避免重复
        if self.last_sent_data == self.latest_data:
            return

        if self.ser is None or not self.ser.is_open:
            self.get_logger().error("串口未打开")
            return

        # 检查发送缓冲区，如果堆积超过 128 字节则跳过（避免阻塞）
        if self.ser.out_waiting > 128:
            self.get_logger().warn("⚠️ 串口发送缓冲区堆积，本次发送跳过")
            return

        try:
            self.ser.write(self.latest_data.encode('utf-8'))
            self.last_sent_data = self.latest_data   # 更新已发送内容
            self.get_logger().info(f"📤 Sent: {self.latest_data.strip()}")

            # 尝试读取回复（非阻塞）
            if self.ser.in_waiting > 0:
                reply = self.ser.readline().decode('utf-8', errors='ignore').strip()
                if reply:
                    self.get_logger().info(f"📩 Reply: {reply}")
        except serial.SerialTimeoutException:
            self.get_logger().error("❌ 串口写入超时")
        except serial.SerialException as e:
            self.get_logger().error(f"❌ 串口异常: {e}")
        except Exception as e:
            self.get_logger().error(f"❌ 未知错误: {e}")

    def destroy_node(self):
        if self.ser and self.ser.is_open:
            try:
                self.ser.close()
            except Exception:
                pass
            self.get_logger().info("🔌 串口已关闭")
        super().destroy_node()

def main(args=None):
    rclpy.init(args=args)
    try:
        node = CmdVelToSerial()
        rclpy.spin(node)
    except KeyboardInterrupt:
        print("\n👋 用户中断")
    except RuntimeError as e:
        print(e)
    finally:
        if 'node' in locals():
            node.destroy_node()
        rclpy.shutdown()

if __name__ == '__main__':
    main()