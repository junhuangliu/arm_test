#控制流程
    ##1.接收信号：
        STM32
        雷达
        摄像头
    ##2.发出信号：
        STM32
    ##3.控制顺序：
        开机自启动发送“READY”到STM32，监听STM32指令
        接收到开始指令，运行唯一启动脚本slam_nav.sh
        
        期望顺序：
            雷达就位，摄像头就位，障碍物识别启动
            此时发布topic为：位置，障碍物位置，摄像头识别杆子位置
    ##4.代码总览：
        开机自启动STMlis.py尝试连接STM32，成功连接后发送“READY”等待监听，等待”START“信号发送后，启动slam_nav.sh,启动雷达发布位置信息，启动obstical.py发布障碍物信息，启动



##problem
无避障情况下，直行正常，
线速度0.05
角速度0.05到0.32跳跃
长时间后error——code：105

##solution
    111
        为什么会一开始就触发“接近目标”逻辑？
        在 Regulated Pure Pursuit 控制器中，min_approach_linear_velocity 由 approach_velocity_scaling_dist 参数控制。当机器人距离目标点小于这个距离时，就会开始减速。如果这个距离设得太大，机器人可能在刚出发时就被判定为“已接近目标”，从而一开始就用 0.05 m/s 的“龟速”爬行。

        结合你之前的配置，主要疑点有两个：

        approach_velocity_scaling_dist 值可能偏大：它的默认值是 0.6 米。如果你的全局路径很短（比如只有1-2米），那么这个0.6米的减速距离占比就很大，会导致机器人刚起步就进入减速状态。或者它被错误地设置成了一个很大的数值。

        “路径偏离”的误判：存在一种边缘情况：如果机器人启动时偏离全局路径较远，控制器可能会错误地计算距离，从而提前触发“接近目标”的减速逻辑。

        🛠️ 如何解决？
        可以按以下步骤检查和调整：

        检查 approach_velocity_scaling_dist 参数
        在你的 controller_server 配置中，确认这个参数的值。如果它大于等于 1.0，请先尝试将其减小到默认值 0.6 或更小（如 0.3），看看起步速度是否恢复正常。

        检查并调整 min_approach_linear_velocity
        这是直接导致速度为 0.05 的参数。如果减小上一个参数无效，可以直接把这个值提高到你期望的起步速度，比如 0.12 或 0.15。

        yaml
        controller_server:
        ros__parameters:
            FollowPath:
            # ... 你的其他配置 ...
            approach_velocity_scaling_dist: 0.3  # 将减速距离改小
            min_approach_linear_velocity: 0.12  # 将最低速度提高
    2
        方案二：降低触发原地旋转的阈值
    如果依然希望最后旋转，但避免小偏差也触发高速旋转，可以调大 rotate_to_heading_min_angle，让控制器只在角度偏差较大时才旋转。

    yaml
    controller_server:
    ros__parameters:
        FollowPath:
        rotate_to_heading_min_angle: 0.3   # 原来是 0.1，改为 0.3 或更大
    方案三：直接降低最大旋转速度
    如果您能接受更慢的旋转，可以直接改 max_vel_theta，这样 0.8 倍率后的速度也会降低（例如改为 0.25，则旋转速度为 0.2）。

    yaml
    controller_server:
    ros__parameters:
        FollowPath:
        max_vel_theta: 0.25   # 原来 0.4

##problem
避障半径过小问题

##solution
        inflation_radius: 0.2
        # global_costmap 和 local_costmap 中
        resolution: 0.2         # 原来是 0.2
        inflation_radius: 0.2    # 原来是 0.05

        避障比较可行，但，在无需避障的障碍物仍然会小幅度躲避
##problem
        时常出现abroted：106，107，0，105
        需要上电自启动程序配置

#添加了开机自启动命令
        1. 确认服务文件是否存在
        ls -l /etc/systemd/system/stm-listen.service
        2. 确认是否关闭
        systemctl is-enabled stm-listen.service
        3. 关闭
        sudo systemctl disable stm-listen.service
        4. 开启
        sudo systemctl enable stm-listen.service

##修改了STMcom.py添加了障碍物位置，添加了obstacles.py文件，关闭了开机自启动，obstacles.py仍未加入slam_nav.sh中
