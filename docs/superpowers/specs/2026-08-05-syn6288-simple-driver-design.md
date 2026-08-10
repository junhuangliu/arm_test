# SYN6288 简化驱动设计

## 目标

为 STM32 HAL 工程提供一个只接收 UTF-8 文本的 SYN6288 阻塞式串口驱动。代码保持精简，并使用 UTF-8 编码的中文 Doxygen 注释。

## 公开接口

```c
void SYN6288_Init(UART_HandleTypeDef *huart);
SYN6288_Status SYN6288_Speak(const char *utf8Text);
```

`SYN6288_Init()` 保存模块使用的 UART。`SYN6288_Speak()` 接收以 `\0` 结尾的 UTF-8 字符串，调用方无需处理 GB2312、GBK、BIG5 或 Unicode 字节序。

## 数据处理

驱动验证 UTF-8 字符串，并转换为 SYN6288 使用的 UTF-16BE 数据。基本多文种平面字符生成一个 UTF-16 编码单元，补充平面字符生成代理对。随后按照 `FD + 长度 + 01 + 03 + 文本 + XOR` 格式组帧，通过 `HAL_UART_Transmit()` 阻塞发送。

长度字段包含命令、编码格式、文本和校验字节。XOR 校验覆盖帧头至文本最后一个字节。

## 错误处理

公开状态仅区分成功、未初始化或参数错误、非法 UTF-8、文本过长和 UART 发送失败。单次转换后的 UTF-16 文本最多 200 字节。

## 范围

不支持其他文本编码、原始帧发送、多实例、异步发送、模块状态接收、播报完成等待或 UART 参数配置。UART 波特率和引脚继续由 CubeMX 工程负责。

## 验证

使用主机侧测试验证 ASCII、中文、四字节 UTF-8、非法 UTF-8、超长输入及生成帧的长度和 XOR 校验；最后编译 STM32 固件。
