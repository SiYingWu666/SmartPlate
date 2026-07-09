# SmartPlate_competition 智能餐盘固件

这是基于 Renesas Titan Board 和 RT-Thread 的智能餐盘比赛提交版固件。

## 主要功能

- 摄像头采集餐盘画面，并通过 Ethos-U55 加速的 YOLO 模型识别菜品。
- 通过 UART5 接收 RA6M5 发送的重量和温度数据。
- 通过 UART0 驱动 TJC 串口屏，支持登录、WiFi 中转、去皮进度、采样、异常弹窗和保存状态。
- START 触发 5 秒 AI 采样窗口，采样结束后写入餐前/餐后数据。
- SAVE 在餐前和餐后样本都有效时上传真实摄入量 JSON。

## 运行流程

1. 用户在 TJC 屏登录。
2. 登录成功后进入去皮页面，屏幕发起去皮时固件向 RA6M5 发送 `$CMD,START\r\n`。
3. 用户按 START 后，固件开启 5 秒 AI 采样窗口。
4. AI 识别结果与最新有效温重数据融合。
5. 有效数据写入 `smart_plate_state_t`。
6. 用户按 SAVE 后上传餐前/餐后差值数据。

## 关键模块

- `src/hal_entry.c`：启动流程、AI 主循环、UART5 解析、TJC action、餐格和 HX 映射。
- `src/yolo/`：板端 YOLO 解码、过滤和 NMS。
- `src/tjc/`：TJC 串口屏写控件接口。
- `src/smart_plate/`：智能餐盘状态和屏幕业务流程。
- `applications/cloud_upload/`：云端 JSON 构造和上传。
- `src/models/`：RUHMI 转换后的模型源码。

## 硬件接口

- TJC 串口屏：UART0，115200。
- RA6M5 温重板：UART5，接收 `$HP,...`，发送 `$CMD,START\r\n`。
- 摄像头：CEU RGB565。
- LCD：HyperRAM framebuffer。

## 提交版说明

- 已移除内置测试图片、固定假数据、临时演示曲线和 PC 调试脚本。
- 开发用 MSH 测试命令默认由 `SMART_PLATE_DEV_TEST_ENABLE` 关闭。
- 餐格到 HX 的映射在 `src/hal_entry.c` 中维护，需与实际餐盘接线一致。
