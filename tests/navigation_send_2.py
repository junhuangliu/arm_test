#!/usr/bin/env python3
import rclpy
from rclpy.node import Node
from geometry_msgs.msg import Twist
import serial
import serial.tools.list_ports

# ===== 配置 =====
SEND_INTERVAL = 0.1          # 10Hz，可根据实际调整
BAUDRATE = 115200
RECONNECT_INTERVAL = 1.0     # ⭐ 重连尝试间隔（秒）
# ================

class CmdVelToSerial(Node):
    def __init__(self):
        super().__init__('cmd_vel_to_serial')

        self.sub = self.create_subscription(Twist, '/cmd_vel', self.cmd_vel_callback, 10)
        self.latest_data = None
        self.last_sent_data = None

        # ⭐ 初始化串口对象为 None
        self.ser = None
        self.reconnect_timer = None   # ⭐ 重连定时器

        # ⭐ 首次尝试连接，若失败则启动重连定时器
        self.attempt_connect()

        self.timer = self.create_timer(SEND_INTERVAL, self.send_callback)
        self.get_logger().info("⏳ 等待 /cmd_vel 消息...")

    def find_stm32_port(self):
        """查找并打开 STM32 串口，成功返回 Serial 对象，失败返回 None"""
        ports = serial.tools.list_ports.comports()
        for port in ports:
            if "0483:5740" in port.hwid or "STM32" in port.description:
                try:
                    ser = serial.Serial(port.device, BAUDRATE,
                                        timeout=0.5, write_timeout=0)
                    return ser
                except serial.SerialException as e:
                    self.get_logger().error(f"打开 {port.device} 失败: {e}")
                    continue
        return None

    def attempt_connect(self):
        """尝试连接串口，成功则设置 self.ser 并取消重连定时器"""
        # ⭐ 如果已有串口且已打开，先关闭（避免重复打开）
        if self.ser and self.ser.is_open:
            try:
                self.ser.close()
            except Exception:
                pass

        ser = self.find_stm32_port()
        if ser is not None:
            self.ser = ser
            self.ser.reset_input_buffer()
            self.ser.reset_output_buffer()
            self.get_logger().info(f"✅ 串口已打开: {self.ser.port}")
            # ⭐ 连接成功，取消重连定时器
            if self.reconnect_timer is not None:
                self.reconnect_timer.cancel()
                self.reconnect_timer = None
        else:
            self.ser = None
            self.get_logger().error("❌ 未检测到 STM32 虚拟串口，1秒后重试...")
            # ⭐ 启动或重置重连定时器
            if self.reconnect_timer is None:
                self.reconnect_timer = self.create_timer(RECONNECT_INTERVAL, self.attempt_connect)
            # 如果定时器已存在，它会继续触发，不需要重复创建

    def cmd_vel_callback(self, msg: Twist):
        linear_x = msg.linear.x
        angular_z = msg.angular.z
        self.latest_data = f"L:{linear_x:.3f},A:{angular_z:.3f}\n"
        self.get_logger().info(f"📩 Received: {self.latest_data.strip()}")

    def send_callback(self):
        if self.latest_data is None:
            return

        # 如果数据与上次发送的完全相同，则跳过
        if self.last_sent_data == self.latest_data:
            return

        # ⭐ 检查串口是否可用，若不可用则跳过发送（重连由定时器负责）
        if self.ser is None or not self.ser.is_open:
            self.get_logger().warn("⚠️ 串口未就绪，本次发送跳过")
            return

        # 检查发送缓冲区，避免阻塞
        try:
            if self.ser.out_waiting > 128:
                self.get_logger().warn("⚠️ 串口发送缓冲区堆积，本次发送跳过")
                return
        except (OSError, serial.SerialException) as e:
            # ⭐ 若访问 out_waiting 出错，说明串口可能已失效，关闭串口并触发重连
            self.get_logger().error(f"串口状态异常: {e}，尝试重新连接")
            if self.ser and self.ser.is_open:
                try:
                    self.ser.close()
                except Exception:
                    pass
                self.ser = None
            # 启动重连（如果尚未启动）
            if self.reconnect_timer is None:
                self.reconnect_timer = self.create_timer(RECONNECT_INTERVAL, self.attempt_connect)
            return

        try:
            self.ser.write(self.latest_data.encode('utf-8'))
            self.last_sent_data = self.latest_data
            self.get_logger().info(f"📤 Sent: {self.latest_data.strip()}")

            # 尝试读取回复（非阻塞）
            if self.ser.in_waiting > 0:
                reply = self.ser.readline().decode('utf-8', errors='ignore').strip()
                if reply:
                    self.get_logger().info(f"📩 Reply: {reply}")
        except serial.SerialTimeoutException:
            self.get_logger().error("❌ 串口写入超时")
        except (serial.SerialException, OSError) as e:
            # ⭐ 写入异常（如设备断开），关闭串口并触发重连
            self.get_logger().error(f"❌ 串口异常: {e}，尝试重新连接")
            if self.ser and self.ser.is_open:
                try:
                    self.ser.close()
                except Exception:
                    pass
                self.ser = None
            if self.reconnect_timer is None:
                self.reconnect_timer = self.create_timer(RECONNECT_INTERVAL, self.attempt_connect)
        except Exception as e:
            self.get_logger().error(f"❌ 未知错误: {e}")

    def destroy_node(self):
        # ⭐ 销毁前取消重连定时器
        if self.reconnect_timer is not None:
            self.reconnect_timer.cancel()
            self.reconnect_timer = None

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