#!/bin/bash
source /opt/ros/jazzy/setup.bash
source ~/ros2_ws/install/setup.bash 2>/dev/null

cleanup() {
    echo "🛑 正在关闭所有节点..."
    pkill -9 -f sllidar
    pkill -9 -f static_transform_publisher
    pkill -9 -f cartographer
    pkill -9 -f controller_server
    pkill -9 -f planner_server
    pkill -9 -f behavior_server
    pkill -9 -f bt_navigator
    pkill -9 -f lifecycle_manager
    pkill -9 -f nav2_costmap_2d
    pkill -9 -f rviz2
    sleep 1
    echo "✅ 已关闭"
}
trap cleanup EXIT SIGINT SIGTERM

# --- 1. 确保无雷达残留 ---
echo "🧹 清理残留雷达进程..."
pkill -9 -f sllidar 2>/dev/null
sleep 1

# --- 2. 启动雷达并验证 /scan 有数据（最多尝试 3 次）---
echo "📡 启动雷达..."
for i in {1..3}; do
    ros2 launch sllidar_ros2 sllidar_c1_launch.py serial_port:=/dev/ttyUSB0 &
    RADAR_PID=$!
    sleep 2
    if ros2 topic echo /scan --once --timeout 3 > /dev/null 2>&1; then
        echo "✅ 雷达正常，/scan 有数据"
        break
    else
        echo "❌ 雷达启动失败 (尝试 $i/3)，结束残留..."
        kill $RADAR_PID 2>/dev/null
        pkill -9 -f sllidar
        sleep 1
        if [ $i -eq 3 ]; then
            echo "💀 雷达连续启动失败，退出脚本。"
            exit 1
        fi
    fi
done

# --- 3. 发布静态 TF（base_link → laser）---
echo "🔗 发布 base_link -> laser 静态 TF..."
ros2 run tf2_ros static_transform_publisher --x 0 --y 0 --z 0 --roll 0 --pitch 0 --yaw 0 --frame-id base_link --child-frame-id laser &
sleep 1

# --- 4. 启动 Cartographer（建图 & TF）---
echo "🗺️ 启动 Cartographer..."
ros2 run cartographer_ros cartographer_node \
  -configuration_directory /home/rpi-3ul/ \
  -configuration_basename cartographer_handheld_fixed.lua \
  --ros-args -r scan:=/scan &
sleep 2

echo "📊 启动地图发布（占用栅格）..."
ros2 run cartographer_ros cartographer_occupancy_grid_node \
  -resolution 0.05 \
  -publish_period_sec 1.0 \
  --ros-args -r /map:=/map &
sleep 2

# --- 5. 启动 Nav2 节点（按依赖顺序）---
echo "🧭 启动 Nav2 代价地图（全局 & 局部）..."
ros2 run nav2_costmap_2d nav2_costmap_2d --ros-args --params-file /home/rpi-3ul/nav2_dynamic_params.yaml -r __node:=global_costmap &
ros2 run nav2_costmap_2d nav2_costmap_2d --ros-args --params-file /home/rpi-3ul/nav2_dynamic_params.yaml -r __node:=local_costmap &
sleep 2

echo "🧭 启动 Nav2 核心节点..."
ros2 run nav2_controller controller_server --ros-args --params-file /home/rpi-3ul/nav2_dynamic_params.yaml &
ros2 run nav2_planner planner_server --ros-args --params-file /home/rpi-3ul/nav2_dynamic_params.yaml &
ros2 run nav2_behaviors behavior_server --ros-args --params-file /home/rpi-3ul/nav2_dynamic_params.yaml &
ros2 run nav2_bt_navigator bt_navigator --ros-args --params-file /home/rpi-3ul/nav2_dynamic_params.yaml &
sleep 2

# --- 6. 生命周期管理器（自动激活所有节点）---
echo "🚦 自动激活所有生命周期节点..."
ros2 run nav2_lifecycle_manager lifecycle_manager \
  --ros-args -p use_sim_time:=false \
             -p autostart:=true \
             -p "node_names:=['controller_server','planner_server','behavior_server','bt_navigator','global_costmap','local_costmap']" &
sleep 2

# --- 7. 启动 RViz2（使用您自定义的配置，若无则默认）---
echo "🖥️ 启动 RViz2..."
if [ -f ~/.rviz2/easy.rviz ]; then
    rviz2 -d ~/.rviz2/easy.rviz
else
    rviz2
fi

# rviz2 结束后，cleanup 自动运行