# 双板串口通信 · 控制舵机（BNGU 电控考核 · 中级题）

![系统实物](docs/setup.jpg)

> **图中右侧为上位机（采集电位器 → 串口发送），左侧为下位机（串口接收 → 驱动舵机）。**

## 📹 演示视频

**[▶ 点击观看演示（docs/demo.mp4）](docs/demo.mp4)**

> 内容：拧动上位机的电位器，下位机驱动舵机平滑跟随，完成 0° ~ 180° 全行程转动。

---

## 功能

- 两块 STM32F103C8T6 通过 **UART 串口**组成控制系统
- 上位机采集电位器电压 → 换算成 0~180° → 每 20ms 发送一帧
- 下位机中断接收 → 状态机拼帧 → XOR 校验 → 输出 50Hz PWM 驱动舵机
- 拧电位器，舵机**平滑跟随**，全行程 0°~180°

---

## 系统架构

```
   拧旋钮
     ↓
┌──────────┐   0~3.3V
│ 电位器    │──────────┐
└──────────┘          ↓
              ┌─────────────────┐
              │  上位机 (master) │
              │  PA0 → ADC      │
              │  映射 → 角度     │
              │  组帧 → PA9 TX  │
              └────────┬────────┘
                       │ UART 115200
                       │ PA9→PA10 / PA10→PA9 / GND
                       ↓
              ┌─────────────────┐
              │  下位机 (slave)  │
              │  PA10 → 中断接收 │
              │  状态机 → 校验   │
              │  角度 → CCR     │
              │  PA1 → 50Hz PWM │
              └────────┬────────┘
                       ↓
                  ┌──────────┐
                  │ SG-90 舵机│
                  └──────────┘
```

---

## 硬件

| 元件 | 规格 | 数量 |
|---|---|---|
| 主控 | STM32F103C8T6 最小系统板 | 2 |
| 调试/烧录 | ST-Link V2（SWD） | 1 |
| 电位器 | B10K | 1 |
| 舵机 | SG-90（9g 微型，180°） | 1 |
| 串口模块 | CH340 USB 转 TTL（调试用） | 1 |
| 电源 | 5V/2A 充电器 + USB 转 DIP 转接板 | 1 |
| 面包板 + 杜邦线 | 400 孔 | 若干 |

---

## 接线

### 电源分配（三条母线）

| 母线 | 供什么 |
|---|---|
| **红轨（+5V）** | 上位机 5V、下位机 5V、舵机红线 |
| **蓝轨（GND）** | 两块板的 G、ST-Link GND、舵机棕线、电位器脚3 |
| **3.3V 列** | 上位机的 3.3（输出）→ 电位器脚1 |

> **两块板都由 5V 供电**，各自板载 AMS1117 稳压到 3.3V。
> ST-Link 只作调试器（SWDIO / SWCLK / GND），不参与供电。

### 信号线

| # | 从 | 到 | 说明 |
|---|---|---|---|
| 1 | 上位机 **PA0** | 电位器中间脚 | ADC 输入 |
| 2 | 上位机 **PA9 (TX)** | 下位机 **PA10 (RX)** | TX→RX 交叉 |
| 3 | 上位机 **PA10 (RX)** | 下位机 **PA9 (TX)** | RX←TX 交叉 |
| 4 | 上位机 **G** | 下位机 **G** | 共地（经蓝轨） |
| 5 | 下位机 **PA1** | 舵机 **橙线** | PWM 信号 |
| 6 | 红轨 | 舵机 **红线** | 舵机 5V |
| 7 | 蓝轨 | 舵机 **棕线** | 舵机 GND |

> ⚠️ **舵机必须独立 5V 供电**，绝不能从 ST-Link 或板子 3.3V 取电（堵转 600mA 会拉垮电源）。

---

## 通信协议

### 帧格式（5 字节）

```
┌──────┬──────┬────────┬────────┬──────┐
│ 0xAA │ 0x55 │ angleH │ angleL │ XOR  │
└──────┴──────┴────────┴────────┴──────┘
  帧头1   帧头2   高字节    低字节    校验
```

### 校验

```c
XOR = 0xAA ^ 0x55 ^ angleH ^ angleL;
```

**因为 `0xAA ^ 0x55 = 0xFF`，角度 < 256 时简化为 `XOR = 0xFF ^ angleL`。**

### 实测示例

| 角度 | 完整帧 |
|---|---|
| 0° | `AA 55 00 00 FF` |
| 90° | `AA 55 00 5A A5` |
| 179° | `AA 55 00 B3 4C` |
| 180° | `AA 55 00 B4 4B` |

### 参数

| 项 | 值 |
|---|---|
| 波特率 | 115200 |
| 数据位 / 校验 / 停止位 | 8 / None / 1 |
| 发送周期 | 20 ms（50Hz） |

---

## 关键参数

### 上位机（master）

| 项 | 值 |
|---|---|
| ADC | 12 位，0~4095，连续转换，采样 71.5 周期 |
| ADC 时钟 | 12 MHz（APB2 ÷ 6） |
| 映射 | `angle = adc × 180 / 4095` |
| 发送 | 阻塞 `HAL_UART_Transmit`，20ms 一次（时间戳轮询） |

### 下位机（slave）

| 项 | 值 |
|---|---|
| 串口 | 中断接收 `HAL_UART_Receive_IT` + 状态机解析 |
| 舵机 PWM | TIM2_CH2 (PA1)，PSC=71，ARR=19999 → **50Hz / 20ms** |
| **CCR 范围（标定值）** | **500 ~ 2400**（0.5ms ~ 2.4ms） |
| 映射 | `ccr = 500 + angle × 1900 / 180` |
| 指示 | PC13 LED，每收到一帧翻转 |

### 舵机标定说明

**SG-90 标称 0.5~2.5ms 对应 0~180°，但每只舵机有公差，必须实测标定。**

**标定方法：**
1. 固定输出 CCR，从 500 往下试，找到"刚好到左端点、不咔咔响"的值 → `CCR_MIN`
2. 固定输出 CCR，从 2500 往下试，找到"刚好到右端点、不咔咔响"的值 → `CCR_MAX`
3. 中点 `(MIN+MAX)/2` 自然对应 90°

**本项目的实测结果：**

| 项 | 值 | 对应 |
|---|---|---|
| CCR_MIN | **500** | 0° / 0.5ms |
| CCR_MAX | **2400** | 180° / 2.4ms |
| 中点 | 1450 | 90° / 1.45ms |

> 用 2500 会超出机械行程（撞限位、咔咔响），用 2400 刚好到位。

---

## 代码结构

### master（上位机）

```
main.c
├─ PD 区   static const ADC_FULL_SCALE / ANGLE_MAX / SEND_PERIOD_MS
├─ 0 区    s_tx_buf[5] + Uart_SendAngle()   ← 组帧 + 发送
├─ 2 区    ADC 校准 + 启动
└─ 3 区    20ms 时间戳轮询：读 ADC → 映射 → 发送
```

### slave（下位机）

```
main.c
├─ PD 区   static const SERVO_CCR_MIN / SERVO_CCR_MAX / ANGLE_MAX
├─ 0 区    s_rx_byte / s_frame[5] / s_idx
│          g_target_angle（volatile）/ g_new_frame（volatile）
│          Servo_SetAngle()                ← 角度 → CCR → 写寄存器
├─ 2 区    PWM 启动 + 回中位 + 挂接收
├─ 3 区    if (g_new_frame) { 更新舵机 + 翻转 LED }
└─ 4 区    HAL_UART_RxCpltCallback()       ← 状态机 + 校验 + 重挂
```

### 架构：前后台

```
前台（中断）：收字节 → 存进 s_frame → 置 g_new_frame → 重挂
后台（主循环）：检查 g_new_frame → 驱动舵机 → 翻转 LED
```

> **中断里只做"存数据 + 置标志"，所有慢操作放主循环。**

---

## 调试记录

| # | 现象 | 原因 | 解决 |
|---|---|---|---|
| 1 | 编译 **4 error + 3 warning** | `Uart_SendAngle` 和 `main` 各少一个 `}`，main 被当成嵌套函数 | 补两个右花括号 |
| 2 | 编译 **1 error + 2 warning** | `HAL_TIM_PWM_START` 全大写；`HAL_TIM_SET_COMPARE` 少了 `__` 前缀和第 3 个参数 | 改为 `HAL_TIM_PWM_Start` / `__HAL_TIM_SET_COMPARE(&htim2, ch, ccr)` |
| 3 | **PC13 上电就亮** | `s_last_angle = 0xFFFF`，`90 != 0xFFFF` 触发首次翻转 | 改用 `g_new_frame` 事件标志 |
| 4 | **串口助手收不到数据** | VOFA+ 选的 COM3 是蓝牙串口，不是 CH340 | 改选 `USB-SERIAL CH340` 的 COM |
| 5 | **两个电源没共地，电压乱跳** | ST-Link 的 GND 未接到蓝轨，测量无共同参考 | 把 ST-Link GND 接到蓝轨 |
| 6 | **舵机到不了 180°** | 初始用 600~2400，行程只有 162° | 改用 500~2500，再标定到 500~2400 |
| 7 | **舵机超过 180°、咔咔响** | CCR_MAX 太大，超出机械限位 | 标定并降到 2400 |
| 8 | **左右两端不对称** | 舵机臂安装时没停在 0° 位置 | 临时固定 CCR=500，重新装臂 |

---

## 编译与烧录

### 环境

- STM32CubeMX（配置生成）
- Keil MDK 5 + STM32F1xx 器件包
- ST-Link V2 + 驱动

### 步骤

1. 用 Keil 打开对应工程：
   - 上位机：`master/MDK-ARM/exam_L2_master.uvprojx`
   - 下位机：`slave/MDK-ARM/exam_L2_slave.uvprojx`
2. `Options for Target`：
   - `Debug` → `Use: ST-Link Debugger` → `Port: SW`
   - `Flash Download` → 勾 `Reset and Run`
   - `Target` → 勾 `Use MicroLIB`
3. `F7` 编译 → `0 Error`
4. `F8` 下载

> **两块板都由 5V 供电，烧录时 ST-Link 只接 SWDIO / SWCLK / GND（不接 3.3V）。**

---

## 目录结构

```
exam_L2/
├── README.md
├── docs/
│   └── setup.jpg            # 系统实物照片
├── master/                  # 上位机工程
│   ├── Core/
│   │   ├── Inc/
│   │   └── Src/main.c       # ★ 用户代码
│   ├── Drivers/             # HAL + CMSIS
│   ├── MDK-ARM/
│   └── exam_L2_master.ioc
└── slave/                   # 下位机工程
    ├── Core/
    │   ├── Inc/
    │   └── Src/main.c       # ★ 用户代码
    ├── Drivers/
    ├── MDK-ARM/
    └── exam_L2_slave.ioc
```

> `Drivers/CMSIS/Lib`（34MB）与 `Drivers/CMSIS/DSP`（12MB）未使用，已在 `.gitignore` 中排除。

---

## 说明

本项目为 BNGU 电控组 2026 秋招考核**中级题**的自主实现，用于记录学习过程与调试经验。
