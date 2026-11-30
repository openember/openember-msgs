# UWB 相对观测

`sensor.v1.UwbObservation` 表示 tag 相对 anchor 测量原点的距离、视线方向及可选位置，不表示 tag 姿态、全局定位或跟随指令。SensorType 追加 UWB=6，既有编号不变。

## 公共坐标约定

采用 [ROS REP-103](https://github.com/ros-infrastructure/rep/blob/master/rep-0103.rst) 的右手坐标和 SI 单位：X 向前、Y 向左、Z 向上，距离 m、角度 rad。这里的球坐标进一步明确为：

- azimuth=0 沿 +X，+π/2 沿 +Y，输出规范到 [-π,π)。
- elevation=0 位于 XY 平面，正值向 +Z，范围 [-π/2,π/2]。
- `p = [r*cos(e)*cos(a), r*cos(e)*sin(a), r*sin(e)]`。
- elevation 是仰角，不是绕 Y 轴的欧拉 pitch；二者不能按名称直接互换。

这是 OpenEmber 的公共约定，不宣称所有 UWB 厂商都采用同一角度标准。驱动/产品适配必须在发布前修正厂商单位、正负号及零方向。

`metadata.frame_id` 标识标准化后的 anchor 测量坐标系。测量原点仍是 anchor，不因为其装在机器人上就自动变成 base_link。安装转换为 `p_body = R_sensor_to_body * p_sensor + t_sensor_in_body`。平移后相对机体原点的距离/方向可能改变，不能只改 frame_id 而沿用原始球坐标。

## 字段及有效性

| 字段 | 语义 |
| --- | --- |
| metadata | 复用 ObservationMetadata 的原始采样/接收时间、时钟域、序号、设备、流及坐标系 |
| anchor_id / tag_id | 测量双方的稳定标识；允许使用不同地址空间，数值相同不自动判为异常 |
| range_m / azimuth_rad / elevation_rad | 标准化球坐标，有限；有效距离非负 |
| 三个 valid | 各通道是否可用；缺省均 false，数值零不表示有效 |
| position_m / position_xy_valid / position_z_valid | 同一 anchor 测量坐标系的位置；XY 和 Z 分开有效，不能用缺省 Z=0 补造三维位置 |
| position_source | UNSPECIFIED / SPHERICAL / DEVICE_CARTESIAN；设备原生 XY 不被球坐标推算结果覆盖 |
| configuration_revision | 本次厂商坐标转换及安装配置的版本，改变转换参数时更新 |

本产品约定机器人装 anchor、被跟随对象佩戴 tag。sensor_id 标识本机设备，stream_id 应稳定区分各 tag；多标签序号进展按生产者会话与流独立跟踪。物理角色不同的产品可复用观测消息，但需声明角色，不能默默倒置测量方向。

只有距离有效时仍可发布观测，不补造角度；缺少任一角度时不能把其默认 0 用作完整三维位置。消息到达新鲜不代表测量有效。对端身份、布局、有限性与时间检查仍由消费者执行；本次协议测试不是厂商驱动或跟随功能验收。

不加入未经定义的 quality 分数、固定精度或硬件状态位。厂商 `tag_status`、协议版本、设备/批次原始序号留在驱动诊断；不能据未知状态位填 valid=true。`elapsed_ms` 在未明确其原点、时钟和含义前不得写入采样时间，公共 sequence 也不直接混用设备与批次计数。

公共消息不定义跟随控制、目标选择、自动重连或串口协议。核心现有 ONE1000 只读驱动，见 [HI 实现](../../openember/docs/uwb-hardware-interface.md)。目标跟踪与运动请求是独立上层功能，原始 UWB 数据不会直接变成电机命令。

坐标轴和 SI 单位参考 [ROS REP-103](https://github.com/ros-infrastructure/rep/blob/master/rep-0103.rst)。本协议的球坐标定义为 `p = range * [cos(elevation)*cos(azimuth), cos(elevation)*sin(azimuth), sin(elevation)]`；方位角归一到 [-π,π)，仰角在 [-π/2,π/2]。仰角不是欧拉姿态中的 pitch。

## 资源与兼容

原有字段 1–10 不变；新增 11–14 为位置和有效性/来源，旧读端可忽略，旧消息读入后位置保持无效。UWB contract capability=2 是构建能力标记，不是新的 wire 包名。Nanopb 的 anchor_id/tag_id/configuration_revision 各为 max_size=64（含 NUL），元数据沿用既有上限。C++ Protobuf 不自动实施字符串限制。

`sensor_observation_wire_contract` 检查缺省有效性、仅部分角度有效、同值不同角色标识、弧度和时间/配置版本往返；Nanopb 用例生成 C 绑定并检查原生 XY 的往返，C++ 冻结旧十字段读端验证扩展字段兼容。

2026-11-30：C++ 与 Nanopb 协议回归 7/7 通过。
