# STM32F407 无线遥控手套

这是一个基于 **STM32F407VET6 + NRF24L01** 的嵌入式比赛作品固件：手套端采集 3 路模拟手势信号和 JY901S 姿态传感器的数据，经 FreeRTOS 任务调度后，通过 2.4 GHz 无线模块发送给接收端。

> 本仓库只包含**手套端发送固件**。接收端（例如机械臂或船体上的控制板）的代码、控制算法和硬件资料不在本仓库中。

## 功能概览

- **手势信号采集**：ADC1 对 3 路模拟量进行连续扫描，DMA 自动搬运到内存，采样值通过无线帧发送。
- **姿态数据采集**：USART2 通过空闲中断 + DMA 接收 JY901S 数据，解析三轴加速度、三轴角速度和欧拉角，并无线发送加速度与角度。
- **无线发送**：硬件 SPI1 驱动 NRF24L01，工作于 2.4 GHz、2 Mbps、32 字节定长负载的发送模式。
- **模式切换**：PE3 按键触发外部中断，切换无线帧中的 `verify_key` 标识；源码注释说明该标识用于区分机械臂和船体两类控制对象。
- **多任务调度**：FreeRTOS 管理采集、解析和发送任务，使用队列传递数据、互斥量保护无线发送、二值信号量协调采样节奏。
- **运行日志**：USART1 作为调试串口，115200 波特率，`printf` 日志重定向到该串口。

## 系统结构

```mermaid
flowchart LR
    A["3 路模拟手势信号"] --> B["ADC1 三通道扫描 + DMA2"]
    B --> C["GestureSensorTask"]
    C --> D["Gesture_handle 队列"]
    D --> E["NRF24L01SendTask"]

    F["JY901S 姿态传感器"] --> G["USART2 + DMA1 + IDLE 中断"]
    G --> H["GyroAccelTask / JY901S 协议解析"]
    H --> I["GyroAccel_handle 队列"]
    I --> E

    J["PE3 模式按键 / EXTI3"] --> K["verify_key"]
    K --> E

    E --> L["SPI1"]
    L --> M["NRF24L01"]
    M -.-> N["无线接收端（不在本仓库）"]
```

## 硬件与引脚

主控使用 STM32F407VET6（LQFP100，Cortex-M4），系统时钟由外部 8 MHz 晶振经 PLL 倍频到 **168 MHz**，APB1 为 42 MHz、APB2 为 84 MHz。

| 功能 | 引脚 | 配置 / 说明 |
| --- | --- | --- |
| NRF24L01 SCK | PA5 | SPI1_SCK |
| NRF24L01 MISO | PA6 | SPI1_MISO |
| NRF24L01 MOSI | PA7 | SPI1_MOSI |
| NRF24L01 CSN | PA4 | 普通 GPIO 输出，软件片选，低有效 |
| NRF24L01 CE | PA2 | 普通 GPIO 输出，发射使能 |
| NRF24L01 IRQ | PC4 | 上拉输入，发送时轮询等待 |
| 手势通道 0 | PB0 | ADC1_IN8，转换序列 Rank 1，对应 `GestureADC_Multi[0]` |
| 手势通道 1 | PB1 | ADC1_IN9，转换序列 Rank 2，对应 `GestureADC_Multi[1]` |
| 手势通道 2 | PC0 | ADC1_IN10，转换序列 Rank 3，对应 `GestureADC_Multi[2]` |
| JY901S 接收 | PA3 | USART2_RX，接收传感器发出的数据 |
| JY901S 发送 | PD5 | USART2_TX，外设已初始化，当前业务未使用发送方向 |
| 调试串口 TX | PA9 | USART1_TX，115200-8-N-1，`printf` 输出 |
| 调试串口 RX | PA10 | USART1_RX，115200-8-N-1 |
| 模式按键 | PE3 | 下降沿触发 EXTI3，内部上拉；按下时接地 |

### 外设配置要点

- **SPI1**：主机模式、8 位数据、MSB 先行、CPOL=0/CPHA=0、软件 NSS。`NRF24L01_Init()` 会通过 `mySPI_Init()` 重新配置 SPI1 及其引脚。
- **ADC1**：12 位分辨率、单端扫描、连续转换、DMA 循环搬运 3 个通道，每通道采样时间 28 周期。
- **USART2（JY901S）**：115200-8-N-1；DMA1 Stream5 循环接收，USART2 空闲中断标记一帧接收完成，随后在任务中解析。
- **USART1（调试）**：115200-8-N-1；`fputc()` 将 `printf` 重定向到 USART1。

> 注意：`main.h` 中的 `PB6`、`PB7` 虽然命名为 `I2C1_SCL_B6`、`I2C1_SDA_B7`，但当前工程把它们配置为普通推挽输出，并没有初始化为 I2C，也没有 I2C 姿态传感器驱动。当前 JY901S 的实际数据通路是 **USART2**。

## 软件设计

### 启动流程

1. HAL 初始化、系统时钟配置为 168 MHz。
2. 初始化 GPIO、DMA、SPI1、USART1、ADC1、USART2。
3. 调用 `MyEXTI_Init()` 配置 PE3 的下降沿中断。
4. 初始化 NRF24L01 并做寄存器自检，然后进入发送模式。如果自检失败，会停在上电等待循环中，并在调试串口反复输出 `NRF24L01 ERROR`；自检通过后输出 `NRF24L01 Ready`。
5. 启动 ADC1 的 3 通道 DMA 采样，并初始化 JY901S、开启串口空闲中断和 DMA 接收。
6. 创建 FreeRTOS 对象和任务，启动任务调度器。

JY901S 初始化时先等待 500 ms，再对偏航角 `IMU1.angz` 采样 200 次求均值并扣除偏移，作为上电时的初始零点处理。

### FreeRTOS 任务与同步

| 任务 / 对象 | 优先级（数值越大越高） | 作用 |
| --- | ---: | --- |
| `StartTask` | 1 | 创建互斥量、二值信号量、队列及三个工作任务，随后删除自身 |
| `GestureSensorTask` | 1 | 等待 ADC 信号量，读取 3 路手势采样值并写入 `Gesture_handle`，随后停止本次 ADC DMA |
| `GyroAccelTask` | 1 | 等待姿态数据信号量，解析 JY901S 接收缓存，把加速度和角度写入 `GyroAccel_handle` |
| `NRF24L01SendTask` | 2 | 从两个队列取数据，获取 NRF24L01 互斥量后发送对应无线帧 |
| `StartDefaultTask` | Normal | CubeMX 生成的默认任务，循环调用 `osDelay(1)` |

同步对象：

- `mutex_NRF24L01_handle`：保护发送任务中 SPI1 与 NRF24L01 的访问。
- `binsemaphore_gyro_handle`：协调姿态数据采集和发送任务。
- `binsemaphore_adcstart_handle`：协调手势采样任务；手势帧发送后会重新启动 ADC DMA。
- `Gesture_handle`：长度 1 的队列，每项 3 个 `uint16_t` ADC 原始值。
- `GyroAccel_handle`：长度 3 的队列，每项保存加速度、角速度和欧拉角。

任务中使用 `vTaskDelay()` 控制节奏：姿态任务为 250 ms，手势采样任务为 500 ms；发送任务在成功发送 IMU 帧后延时 250 ms、成功发送手势帧后延时 500 ms。这些延时属于任务级节流，不是硬件定时器保证的严格采样率。

## 无线通信协议

### NRF24L01 射频配置

当前固件是单向发送端，接收端需要匹配以下参数：

| 参数 | 当前配置 |
| --- | --- |
| RF 通道 | 40（2440 MHz） |
| 数据速率 | 2 Mbps |
| 发射功率 | 0 dBm，开启 LNA |
| 地址宽度 | 5 字节 |
| TX 地址 / RX 通道 0 地址 | 均为 `0x04 0x04 0x04 0x04 0x04` |
| 有效负载长度 | 固定 32 字节 |
| 自动应答 / 重发 | 开启通道 0 自动应答，最多自动重发 10 次 |
| CRC | 已开启（`CONFIG = 0x0E`） |

每帧的数据由应用层填入 32 字节发送缓存，未使用的字节保持为 `0x00`。多字节整数和 `float` 均按 **小端序** 发送；`float` 为 32 位 IEEE 754 单精度浮点数。

### 公共帧头

| 字节偏移 | 长度 | 字段 | 说明 |
| ---: | ---: | --- | --- |
| 0 | 1 | `verify_key` | 模式 / 控制对象识别字。上电为 `0x00`，每次 PE3 按键下降沿与 `0x11` 异或，因此在 `0x00` 和 `0x11` 之间切换；它不是 CRC |
| 1 | 1 | 帧类型 | `0xFF` 表示 IMU 帧，`0xEE` 表示手势帧 |

### IMU 帧（类型 `0xFF`）

一次发送 6 个 `float`，其余负载为零。角速度 `gyro_x/y/z` 虽然被任务采集，但当前没有放入无线帧。

| 字节偏移 | 长度 | 类型 | 字段 | 数据来源 / 单位 |
| ---: | ---: | --- | --- | --- |
| 0 | 1 | `uint8_t` | `verify_key` | 模式识别字 |
| 1 | 1 | `uint8_t` | 帧类型 | 固定 `0xFF` |
| 2–5 | 4 | `float` | `accel_x` | `IMU1.accx`，单位 g |
| 6–9 | 4 | `float` | `accel_y` | `IMU1.accy`，单位 g |
| 10–13 | 4 | `float` | `accel_z` | `IMU1.accz`，单位 g |
| 14–17 | 4 | `float` | `pitch` | 代码赋值 `gyro.pitch = IMU1.angy`，单位 ° |
| 18–21 | 4 | `float` | `roll` | 代码赋值 `gyro.roll = IMU1.angx`，单位 ° |
| 22–25 | 4 | `float` | `yaw` | `IMU1.angz`，单位 ° |
| 26–31 | 6 | `uint8_t[6]` | 保留 / 填充 | 全部为 `0x00` |

> 字段 `pitch`、`roll` 与 JY901S 的 `angy`、`angx` 存在上述对应关系，这是当前发送代码的实际顺序。编写接收端时应按字节偏移解析，并用实物姿态变化核对轴向。

### 手势帧（类型 `0xEE`）

3 路手势量以 ADC1 的 12 位原始值发送，不附带电压换算。调试代码使用 `raw × 3.3 / 4096` 估算电压；需要物理量时，由接收端按实际传感器标定。

| 字节偏移 | 长度 | 类型 | 字段 | 对应 ADC 输入 |
| ---: | ---: | --- | --- | --- |
| 0 | 1 | `uint8_t` | `verify_key` | 模式识别字 |
| 1 | 1 | `uint8_t` | 帧类型 | 固定 `0xEE` |
| 2–3 | 2 | `uint16_t` | `gesture_data[0]` | ADC1_IN8 / PB0 |
| 4–5 | 2 | `uint16_t` | `gesture_data[1]` | ADC1_IN9 / PB1 |
| 6–7 | 2 | `uint16_t` | `gesture_data[2]` | ADC1_IN10 / PC0 |
| 8–31 | 24 | `uint8_t[24]` | 保留 / 填充 | 全部为 `0x00` |

例如：`verify_key = 0x00`，三路原始值分别为 `0x0123`、`0x0456`、`0x0789` 时，前 8 个字节为：

```text
00 EE 23 01 56 04 89 07
```

应用层没有额外的长度、序号或校验和字段，完整性和重传依赖 NRF24L01 自身的 CRC 与自动重传机制。发送任务通过互斥量使 IMU 帧和手势帧串行发送。

### JY901S 数据解析

`Peripheral/user_jy901s.c` 按模块串口协议解析 `0x55` 开头的数据帧：

- `0x55 0x51`：三轴加速度与温度；
- `0x55 0x52`：三轴角速度；
- `0x55 0x53`：三轴角度。

驱动按 ±16 g 量程换算加速度、按 ±2000 °/s 换算角速度，并把角度换算到约 −180°～180°。解析后的数据保存在全局对象 `IMU1` 中。

## 目录结构

```text
.
├── Core/
│   ├── Inc/                    # CubeMX 头文件、主定义、HAL 配置
│   └── Src/
│       ├── main.c              # 时钟、外设初始化与主入口
│       ├── freertos.c          # 任务、队列、信号量、组帧与无线发送
│       ├── adc.c / dma.c       # ADC1 + DMA 配置
│       ├── spi.c / usart.c     # SPI1、USART1、USART2 配置
│       └── gpio.c / stm32f4xx_it.c
├── Peripheral/
│   ├── NRF24L01.c / .h         # NRF24L01 寄存器与收发驱动
│   ├── NRF24L01_order.h        # NRF24L01 命令和寄存器定义
│   ├── MySPI.c / .h            # NRF24L01 使用的 SPI1 初始化
│   ├── user_jy901s.c / .h      # JY901S 串口接收、解析与校准
│   └── MyEXTI.c / .h           # PE3 外部中断与 verify_key
├── Drivers/                    # STM32F4 HAL、CMSIS 设备支持及内核头文件
├── Middlewares/                # FreeRTOS V10.3.1 及 CMSIS-RTOS V2 封装
├── MDK-ARM/
│   ├── F407.uvprojx            # Keil 工程，使用 Keil 打开此文件
│   ├── F407.uvoptx             # 调试 / 工程选项
│   ├── startup_stm32f407xx.s   # 启动文件
│   └── F407/                   # Keil 构建输出目录（已被 .gitignore 忽略）
├── F407.ioc                    # STM32CubeMX 配置
└── .gitignore
```

依赖库版本：STM32F4 HAL V1.8.3、FreeRTOS Kernel V10.3.1、STM32F4 CMSIS 设备头文件 V2.6.10。

## 编译与使用

### 环境

- Keil MDK-ARM 5，工程记录的编译器为 **ARM Compiler V5.06 update 7 (build 960)**；
- STM32F4 系列设备支持包；
- ST-Link / SWD 下载调试器（工程调试配置选择了 ST-Link）。

### 步骤

1. 克隆仓库，或下载仓库源码压缩包：

   ```bash
   git clone https://github.com/obscurityckz/25_embeded.git
   ```

2. 使用 Keil MDK-ARM 打开 `MDK-ARM/F407.uvprojx`，选择目标 `F407`。
3. 连接 NRF24L01、JY901S、3 路模拟手势信号和调试串口，确认共地及模块电平符合器件要求。
4. 编译工程（若遇到下文提到的 `vTaskList` 链接错误，请先按“已知问题”处理）。输出文件生成在 `MDK-ARM/F407/`，该目录已被 Git 忽略。
5. 连接 ST-Link，下载程序。复位后可用 USART1（PA9/PA10，115200-8-N-1）查看启动和发送日志。

JY901S 必须按当前固件预期输出 **115200-8-N-1、`0x55` 帧格式** 的数据；当前代码没有通过串口修改它的波特率或输出内容。NRF24L01 使用 3.3 V 供电，接线前请按实物模块确认引脚排列和电平。

## 当前状态与已知问题

- **当前源码存在一个已知链接问题**：`Core/Src/freertos.c` 的 `StartTask()` 调用了 `vTaskList(taskBuf)`，但 `Core/Inc/FreeRTOSConfig.h` 虽已设置 `configUSE_TRACE_FACILITY = 1`，没有启用 `configUSE_STATS_FORMATTING_FUNCTIONS`（默认值为 0），因此该函数未被编译。仓库原工程保留的 Keil 构建日志记录了 `L6218E: Undefined symbol vTaskList`。重新编译时可在此配置文件中加入 `#define configUSE_STATS_FORMATTING_FUNCTIONS 1`，或移除这条调试打印。
- **仅包含发送端固件**：没有接收端固件、机械臂 / 船体执行机构代码、原理图、PCB、BOM 或实物接线图；无线帧定义可作为接收端实现的依据。
- **校准范围有限**：上电阶段只对偏航角 `angz` 做一次均值零点处理，没有持续温漂补偿或在线零偏估计。
- **部分历史中文注释乱码**：个别文件中的原始中文注释存在编码损坏，不影响程序逻辑；功能和数据格式以代码及本文档为准。

## 许可证

本仓库当前没有添加项目级 `LICENSE` 文件。随仓库引入的第三方组件适用其各自许可证：

- `Drivers/STM32F4xx_HAL_Driver/LICENSE.txt`
- `Drivers/CMSIS/LICENSE.txt`
- `Middlewares/Third_Party/FreeRTOS/Source/LICENSE`

如果需要明确本项目代码的开源授权方式，请在仓库根目录补充相应的许可证文件。
