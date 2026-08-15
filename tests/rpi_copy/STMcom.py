#!/usr/bin/env python3
import rclpy
from rclpy.node import Node
from tf2_ros import Buffer, TransformListener
from std_msgs.msg import String
import serial
import serial.tools.list_ports
import math
import json

# ===== 配置 =====
SEND_INTERVAL = 0.1          # 发送间隔（秒）
BAUDRATE = 115200
SOURCE_FRAME = 'map'         # 源坐标系（如 map 或 odom）
TARGET_FRAME = 'base_link'   # 目标坐标系（机器人本体）
# ================

def quaternion_to_yaw(q):
    siny_cosp = 2.0 * (q.w * q.z + q.x * q.y)
    cosy_cosp = 1.0 - 2.0 * (q.y * q.y + q.z * q.z)
    return math.atan2(siny_cosp, cosy_cosp)

class TFToSerial(Node):
    def __init__(self):
        super().__init__('tf_to_serial_with_obstacle')

        # ---------- TF 监听 ----------
        self.tf_buffer = Buffer()
        self.tf_listener = TransformListener(self.tf_buffer, self)

        # ---------- 障碍物订阅 ----------
        self.obstacle_sub = self.create_subscription(
            String,
            '/obstacle_clusters',
            self.obstacle_callback,
            10
        )
        self.latest_clusters = []   # 存储解析后的障碍物簇列表

        # ---------- 串口初始化 ----------
        self.latest_data = None
        self.last_sent_data = None
        self.ser = self.find_stm32_port()
        if self.ser is None:
            self.get_logger().error("❌ 未检测到 STM32 虚拟串口")
            raise RuntimeError("No STM32 serial port found")
        else:
            self.get_logger().info(f"✅ 串口已打开: {self.ser.port}")

        self.ser.reset_input_buffer()
        self.ser.reset_output_buffer()

        # ---------- 定时发送 ----------
        self.timer = self.create_timer(SEND_INTERVAL, self.send_callback)
        self.get_logger().info(f"⏳ 等待 TF {SOURCE_FRAME} -> {TARGET_FRAME} ...")

    def find_stm32_port(self):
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

    # ---------- 障碍物回调 ----------
    def obstacle_callback(self, msg: String):
        """解析 JSON 并保存最新的障碍物簇"""
        try:
            clusters = json.loads(msg.data)
            if not isinstance(clusters, list):
                self.get_logger().warn("Received data is not a list, ignored")
                return
            self.latest_clusters = clusters
        except json.JSONDecodeError as e:
            self.get_logger().warn(f"JSON parse error: {e}")

    # ---------- 获取机器人位姿 ----------
    def get_pose(self):
        try:
            now = rclpy.time.Time()
            transform = self.tf_buffer.lookup_transform(
                SOURCE_FRAME, TARGET_FRAME, now,
                timeout=rclpy.duration.Duration(seconds=0.5)
            )
            trans = transform.transform.translation
            rot = transform.transform.rotation
            x = trans.x
            y = trans.y
            yaw = quaternion_to_yaw(rot)
            return x, y, yaw
        except Exception as e:
            self.get_logger().warn(f"TF 查询失败: {e}")
            return None

    # ---------- 获取最近障碍物坐标 ----------
    def get_nearest_obstacle(self):
        """
        从 latest_clusters 中找最近距离的簇，
        返回 (bx, by)，若无有效簇则返回 (None, None)
        """
        if not self.latest_clusters:
            return None, None
        # 使用 nearest_distance 字段找最近簇
        nearest_cluster = min(self.latest_clusters, key=lambda c: c.get('nearest_distance', float('inf')))
        bx = nearest_cluster.get('center_x')
        by = nearest_cluster.get('center_y')
        if bx is None or by is None:
            return None, None
        return bx, by

    # ---------- 定时发送 ----------
    def send_callback(self):
        # 获取机器人位姿
        pose = self.get_pose()
        if pose is None:
            return
        x, y, yaw = pose

        # 获取最近障碍物坐标，若无则置为 0.0
        bx, by = self.get_nearest_obstacle()
        if bx is None or by is None:
            bx, by = 0.0, 0.0   # 没有障碍物则发送 0,0

        # 构建发送字符串，包含 BX 和 BY
        data_str = f"X:{x:.3f},Y:{y:.3f},A:{yaw:.3f},BX:{bx:.3f},BY:{by:.3f}\n"
        self.latest_data = data_str

        # 去重：若与上次发送内容相同则跳过
        if self.last_sent_data == self.latest_data:
            return

        # 串口发送
        if self.ser is None or not self.ser.is_open:
            self.get_logger().error("串口未打开")
            return

        if self.ser.out_waiting > 128:
            self.get_logger().warn("⚠️ 串口发送缓冲区堆积，本次发送跳过")
            return

        try:
            self.ser.write(self.latest_data.encode('utf-8'))
            self.last_sent_data = self.latest_data
            self.get_logger().info(f"📤 Sent: {self.latest_data.strip()}")

            # 读取反馈（可选）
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
        node = TFToSerial()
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
