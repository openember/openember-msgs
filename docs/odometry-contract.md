# 里程计与坐标变换消息契约 v1

本契约统一机器人状态估计的交换格式。`geometry/v1` 增加三维几何和单条坐标变换，
`navigation/v1.Odometry` 承载里程计估计。保持原 `Pose2D`、`Twist2D` 和 `sensor/v1`
类型的字段、编号与含义，不迁移已有 IMU/GNSS 消息。

本次提供 schema、C++ 生成、Nanopb 容量约束及 wire 测试。尚不提供轮式/足式里程计、
IMU 积分、融合器、坐标树缓存、重置服务或 ROS 2 桥接；也不把里程计当作运动许可。
Protobuf 解码成功只说明 wire 可读，下述语义约束仍需生产者和消费者校验。

## 消息组织

| 包与类型 | 用途 |
| --- | --- |
| `geometry.v1.Vector3`、`Quaternion` | 命名分量的三维向量与单位四元数 |
| `geometry.v1.Pose3D` | 三维位置、姿态，不单独携带坐标系或时间 |
| `geometry.v1.Twist3D` | 三维线速度、角速度，不是控制命令 |
| `geometry.v1.PoseWithCovariance`、`TwistWithCovariance` | 几何量、逐通道有效标记和可选完整 6×6 协方差 |
| `geometry.v1.FrameSampleMetadata` | 发布身份、估计来源、参考会话、父子坐标系与状态时刻 |
| `geometry.v1.Transform3D`、`TransformStamped` | 刚体变换、单条带时间和有效性的变换边 |
| `navigation.v1.Odometry` | 同一状态时刻的位姿、速度、估计状态和配置版本 |

新三维类型独立于旧 `sensor.v1.Vector3/Quaternion`；同名类型并不表示可直接赋值或 wire 替换。
从传感器到里程计需要估计过程，不能仅改消息类型。

## 单位与坐标系

采用 SI 单位与右手系：位置 m、线速度 m/s、角速度 rad/s。机器人本体轴约定为 X 向前、
Y 向左、Z 向上；地理局部坐标采用 ENU 时应显式声明，不能把设备的 NED 数据直接改名。
四元数使用命名字段 `w/x/y/z`，单位范数，`q` 和 `-q` 表示同一旋转。
有效四元数必须有限且满足消费者约定的范数容差；全零无效，单位姿态需显式 `w=1`。

`metadata.frame_id` 是父坐标系，`child_frame_id` 是子坐标系。两者必须非空、不同且名称稳定，
名称不以 `/` 开头。消息中的位姿和变换满足：

```text
p_parent = R(q_parent_child) * p_child + translation_parent
```

Odometry 的 `pose` 是子坐标系原点和轴向在父坐标系中的位姿；`twist` 是**子坐标系原点处、
用子坐标轴表达**的线速度与角速度。不能把父系速度原样写入 child 系。
变更速度参考点还需考虑角速度和杆臂，不能只旋转线速度。
协方差也必须用相应 Jacobian 变换，不能仅修改 frame 名称。

建议采用 `map -> odom -> base_link`：`odom` 局部连续、允许漂移；全局重定位的跳变由
`map -> odom` 表达。普通 `odom -> base_link` 更新不应因全局校正跳变。
坐标树实际建立、查时刻、插值、去环与拒绝外推属于后续运行时能力。

## 有效性与协方差

默认值不提供任何有效观测。每个 valid 标记涵盖完整三维通道：

- `position_valid`：存在 `pose.position_m`，三个分量均有限。
- `orientation_valid`：存在 `pose.orientation`，四元数有效。
- `linear_valid` / `angular_valid`：对应向量子消息存在、三个分量均有限。
- `transform_valid`：完整平移与旋转子消息存在、数值有效，并具备有效元数据。

允许仅位置或仅速度等部分通道有效。无效通道中的值不得使用，缺失的子消息不能补成有效零值。
平面估计也需说明 z、roll、pitch 是否来自明确的平面约束；不能把未观测分量填零后声称
完整三维有效。本版没有逐轴有效掩码；需要保留此类部分轴信息的生产者应等待专门扩展。

`covariance_valid=false` 时数组必须为空；true 时必须恰好 36 个有限数值，两个对应通道
均有效，矩阵对称且半正定。行优先，元素索引为 `row * 6 + column`：

| 消息 | 行列顺序 | 表达坐标轴 |
| --- | --- | --- |
| 位姿 | x, y, z, rotation-X, rotation-Y, rotation-Z | 父系固定轴的小角度误差，不是四元数分量 |
| 速度 | vx, vy, vz, wx, wy, wz | 子系 |

平移对角项单位 m²，旋转对角项 rad²，交叉项 m·rad；速度项同理。
零非对角项可以表示无相关；**全零矩阵不是“协方差未知”**，只有真能证明零不确定性时才可使用。
不支持用负对角值作未知哨兵。仅部分通道有效时，本版不发布完整协方差。

## 状态时间、来源与参考会话

`FrameSampleMetadata` 与物理传感器的 `ObservationMetadata` 分开。前者描述估计或变换，
不是某颗传感器的采样声明。

| 字段 | 约束 |
| --- | --- |
| `header` | 发布节点、实例、发布序号与发布 UTC；不代替估计时刻 |
| `source_id` | 部署内稳定来源，如 `wheel`、`leg`、`local`；建议仅用字母、数字、下划线、点、横线 |
| `reference_session` | 非空的参考连续性会话；初始化、发布者重启、估计器重置、原点/坐标含义变化、时间倒退时更换 |
| `sequence` | 会话内从 1 开始递增的原始状态序号；重复发布保留原序号、原时刻和原状态内容 |
| `sample_time_monotonic_ns` | 状态实际对应的单调时刻；非零必须携带明确的 `sample_clock_domain` |
| `sample_time_unix_ns` | 同一状态时刻的可选 UTC，0 表示未知；不可用发送时刻补齐 |
| `stale_after_ms` | 动态流为 1–60000 ms；静态变换为 0 |
| `configuration_revision` | 估计器/标定配置版本；语义改变后同时更换参考会话 |

动态状态至少提供一个已知状态时刻。单调值 0 表示未知，不能借它表示有效的仿真时间零点；
仿真/回放需明确其时间域，并在倒退时开启新参考会话。UTC 只在映射可靠时提供。
同一参考会话中，新的动态状态序号和已提供的状态时刻必须前进；乱序、重复数据不推进进展时钟。
状态修正、重估历史数据应由专门接口处理，不能伪装为当前实时状态。

消费者按 `(source_id, reference_session)` 隔离历史，参考会话变化后清除该来源的速度差分、
轨迹连接和变换插值记录；不把新原点接到旧轨迹。新会话被接受后，迟到的旧会话不能重新成为当前来源。
`header.source_instance` 仅是发布进程身份，`sample_clock_domain` 仅是时钟身份，二者都不替代参考会话。

重复发布可更新 header，但不能刷新原状态时刻或序号。消费者用自己的本地单调钟分别检查
“最近收到数据”和“最近原始状态前进”的超时，任一超过 stale_after 则认为流已过期。
不同主机的单调值不能直接相减；仅有持续进展也不能证明数据没有整体延迟，绝对数据龄判断
还需可比较的同步时钟或明确的时间映射。状态时间不是最新物理输入时间，估计器输入是否
仍在更新还需估计器自身诊断与策略。

## 估计状态与坐标变换生命周期

`UNSPECIFIED` 是未知，`INITIALIZING` 是尚未建立估计，`TRACKING` 是正常跟踪，
`DEGRADED` 是降级，`PREDICTING` 是没有新测量校正的状态传播，`LOST` 是估计丢失。
INITIALIZING/LOST 不得把保留的历史值标成当前有效通道。其他状态也不自动使任何通道有效，
消费者需同时检查状态、元数据、有效标志、数值与新鲜度。TRACKING 不是底层驱动或运动许可。

`TransformStamped` 每次只表达一条边：

- 动态边：`is_static=false`，按状态时刻和超时使用；由 Odometry 导出时应复制相同来源、
  参考会话、状态序号与状态时刻，不在转换时重打当前时间。
- 静态边：显式 `is_static=true`、有效完整变换、非空配置版本和参考会话，`stale_after_ms=0`。
  状态时刻可未知，仅在消费者显式加载/接受的静态配置生命周期内保留。
  新标定需替换配置并清除相关缓存；移除、重连后恢复和配置快照应由后续静态配置管理约定。
- 没有数据或未收到某条边，不能解释为单位变换、静态变换或删除命令。

每条父子边只能有一个显式选择的权威来源。同一 child 同时出现不同 parent、重复来源或环路时，
消费者应拒绝或报告冲突，不能按最后到达者覆盖。不同来源/参考会话不能隐式拼成连续轨迹；
跨边时刻与参考会话的一致性仍需坐标树运行时管理。

## Link 接入建议

以下是后续节点接入的建议主题，尚未注册运行时服务：

```text
/odometry/<source_id>/state      navigation.v1.Odometry
/frames/<source_id>/transform   geometry.v1.TransformStamped
```

轮速、足式、视觉和融合结果分别保留来源。产品配置选择消费哪个估计，融合器可另发 `local`
来源；不能把所有估计写入同一流互相覆盖。`MotionState` 继续承载控制会话和执行状态，
`Twist2D` 继续用于已有演示命令，二者不替代 Odometry。

OpenEmber 的 `openember::msgs_cpp` 会生成并包含新绑定，EmberLite 可从同一 proto 生成 C 绑定。
三个 CMake capability 为 `OPENEMBER_GEOMETRY_CONTRACT_VERSION=1`、
`OPENEMBER_ODOMETRY_CONTRACT_VERSION=1`、`OPENEMBER_TRANSFORM_CONTRACT_VERSION=1`。
使用本地新消息库即可接入；历史 FETCH 归档不会自动获得本次扩展。

## 与 ROS 2 的关系

位姿在父系、速度在 child 系，以及 6×6 协方差顺序遵循 ROS 2 的
[Odometry](https://github.com/ros2/common_interfaces/blob/rolling/nav_msgs/msg/Odometry.msg)、
[PoseWithCovariance](https://github.com/ros2/common_interfaces/blob/rolling/geometry_msgs/msg/PoseWithCovariance.msg) 和
[TwistWithCovariance](https://github.com/ros2/common_interfaces/blob/rolling/geometry_msgs/msg/TwistWithCovariance.msg)。
单位与坐标约定参考 [REP-103](https://github.com/ros-infrastructure/rep/blob/master/rep-0103.rst)，
map/odom 语义参考 [REP-105](https://github.com/ros-infrastructure/rep/blob/master/rep-0105.rst)。

消息采用 Protobuf，和 ROS 2 wire 不兼容，也不依赖 ROS 2。未来桥接需显式处理时钟映射、
参考会话、有效性及未知协方差；ROS 消息没有本契约的逐通道 valid 标记，不能把未知数据
导出为零值加全零协方差。桥接必须明确拒绝、过滤或降级策略。
单条 TransformStamped 也不等于已经实现 [tf2](https://github.com/ros2/geometry2/blob/rolling/tf2/README.md) 的坐标树能力。

## Nanopb 边界与验证

两个协方差数组 `max_count=36`；source/frame/child_frame 的 `max_size=64`，reference_session、
sample_clock_domain 和 configuration_revision 的 `max_size=128`，字符串上限包含结尾 NUL。
Header 沿用通用边界。C++ 不自动限制长度，发送到受限端时必须遵守共同边界；Nanopb 会拒绝
超长字符串和超过 36 项的数组，但不会替你校验矩阵、范数、通道标志或超时语义。

```bash
cmake -S . -B build/odometry-contract \
  -DOPENEMBER_MSGS_BUILD_CPP=ON -DOPENEMBER_MSGS_BUILD_TESTS=ON
cmake --build build/odometry-contract --parallel 4
ctest --test-dir build/odometry-contract --output-on-failure
```

可选增加 `-DOPENEMBER_MSGS_NANOPB_ROOT=/absolute/path/to/nanopb`，测试会临时生成纯 C 绑定，
验证 C++ → Nanopb → C++ 互通、显式零速度、完整交叉协方差、静态变换和容量拒绝。
C++ 测试另冻结旧 Pose2D/Twist2D 描述并双向往返，检查空消息、样本/发布时刻和参考会话的独立表达。
这些是消息兼容性测试，不是估计精度、完整运行时语义校验或产品运控验收。
