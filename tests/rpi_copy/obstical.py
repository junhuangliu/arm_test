#!/usr/bin/env python3
import rclpy
from rclpy.node import Node
from sensor_msgs.msg import LaserScan
from std_msgs.msg import String
import math
import time
import json

class ObstacleClusterPublisher(Node):
    def __init__(self):
        super().__init__('obstacle_cluster_publisher')

        # ---------- 参数声明 ----------
        self.declare_parameter('x_min', 0.2)
        self.declare_parameter('x_max', 1.0)
        self.declare_parameter('y_min', -0.2)
        self.declare_parameter('y_max', 0.2)
        self.declare_parameter('cluster_distance_threshold', 0.1)
        self.declare_parameter('print_interval', 0.5)      # 控制台打印间隔
        self.declare_parameter('publish_rate', 5.0)        # 发布频率（Hz）

        self.x_min = self.get_parameter('x_min').value
        self.x_max = self.get_parameter('x_max').value
        self.y_min = self.get_parameter('y_min').value
        self.y_max = self.get_parameter('y_max').value
        self.cluster_thresh = self.get_parameter('cluster_distance_threshold').value
        self.print_interval = self.get_parameter('print_interval').value
        self.publish_rate = self.get_parameter('publish_rate').value

        # ---------- 订阅激光雷达 ----------
        self.subscription = self.create_subscription(
            LaserScan,
            '/scan',
            self.scan_callback,
            10
        )

        # ---------- 创建发布者（JSON字符串） ----------
        self.publisher_ = self.create_publisher(
            String,
            '/obstacle_clusters',
            10
        )

        # ---------- 定时发布 ----------
        self.timer = self.create_timer(
            1.0 / self.publish_rate,
            self.timer_callback
        )

        # 存储最新聚类结果
        self.latest_clusters = []
        self.last_print_time = 0.0

        self.get_logger().info(
            f"ClusterPublisher started: rect x=[{self.x_min},{self.x_max}], "
            f"y=[{self.y_min},{self.y_max}], cluster_thresh={self.cluster_thresh}m, "
            f"publish_rate={self.publish_rate}Hz"
        )

    def scan_callback(self, msg: LaserScan):
        """每帧激光数据到来时更新聚类结果"""
        # 1. 收集矩形内的点（按扫描顺序）
        points = []  # (x, y, distance, angle)
        for i, r in enumerate(msg.ranges):
            if not math.isfinite(r):
                continue
            angle = msg.angle_min + i * msg.angle_increment
            angle = math.atan2(math.sin(angle), math.cos(angle))  # 归一化到 [-pi, pi]
            x = r * math.cos(angle)
            y = r * math.sin(angle)
            if (self.x_min <= x <= self.x_max) and (self.y_min <= y <= self.y_max):
                points.append((x, y, r, angle))

        # 2. 聚类
        clusters = []
        if points:
            current_cluster = [points[0]]
            for i in range(1, len(points)):
                prev = points[i-1]
                curr = points[i]
                dist = math.hypot(curr[0] - prev[0], curr[1] - prev[1])
                if dist <= self.cluster_thresh:
                    current_cluster.append(curr)
                else:
                    if current_cluster:
                        clusters.append(current_cluster)
                    current_cluster = [curr]
            if current_cluster:
                clusters.append(current_cluster)

        # 保存最新结果供定时发布使用
        self.latest_clusters = clusters

        # 3. 可选的实时打印（按间隔）
        current_time = time.time()
        if (current_time - self.last_print_time) >= self.print_interval:
            self.last_print_time = current_time
            self._print_clusters(clusters)

    def _print_clusters(self, clusters):
        """打印聚类结果到终端"""
        num_clusters = len(clusters)
        if num_clusters == 0:
            self.get_logger().info("No obstacles in rectangular region")
            return
        msg_lines = [f"Found {num_clusters} obstacle(s) in rect:"]
        for idx, cluster in enumerate(clusters):
            closest = min(cluster, key=lambda p: p[2])
            avg_x = sum(p[0] for p in cluster) / len(cluster)
            avg_y = sum(p[1] for p in cluster) / len(cluster)
            avg_angle = math.atan2(avg_y, avg_x)
            avg_dist = math.hypot(avg_x, avg_y)
            line = (f"  Cluster {idx+1}: {len(cluster)} points, "
                    f"center=({avg_x:.3f}, {avg_y:.3f}), "
                    f"dist={avg_dist:.3f}m, angle={math.degrees(avg_angle):.1f}°, "
                    f"nearest={closest[2]:.3f}m")
            msg_lines.append(line)
        self.get_logger().info("\n".join(msg_lines))

    def timer_callback(self):
        """定时发布JSON格式的聚类结果，即使没有簇也发布空列表"""
        clusters_data = []
        if self.latest_clusters:
            for cluster in self.latest_clusters:
                avg_x = sum(p[0] for p in cluster) / len(cluster)
                avg_y = sum(p[1] for p in cluster) / len(cluster)
                nearest = min(cluster, key=lambda p: p[2])[2]
                clusters_data.append({
                    "center_x": avg_x,
                    "center_y": avg_y,
                    "point_count": len(cluster),
                    "nearest_distance": nearest
                })

        # 发布 JSON 字符串（包括空列表）
        json_msg = String()
        json_msg.data = json.dumps(clusters_data)
        self.publisher_.publish(json_msg)

        # 可选调试：打印发布内容（频率高时注释掉）
        # self.get_logger().debug(f"Published {len(clusters_data)} clusters")

def main(args=None):
    rclpy.init(args=args)
    node = ObstacleClusterPublisher()
    try:
        rclpy.spin(node)
    except KeyboardInterrupt:
        pass
    finally:
        node.destroy_node()
        rclpy.shutdown()

if __name__ == '__main__':
    main()
