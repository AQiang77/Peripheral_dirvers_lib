# peripheral_drivers_lib

[English](readme.md) | 简体中文

Peripheral Drivers Library（PDL）是一个 C++17 外设驱动库，提供芯片驱动和 [ESP-IDF 平台适配层](port/esp_idf/)。板级支持包（BSP）负责配置引脚、供电、时钟和总线。

## 主控支持

| 主控芯片        | 支持状态       | 适用范围                                                                                                     |
| --------------- | -------------- | ------------------------------------------------------------------------------------------------------------ |
| ESP32-S31（LED 驱动） | ESP-IDF 6.1.1 编译通过 | AW21009 需要 I²C 和延时接口，WS2812 可使用 RMT 或独占 SPI。 |
| 其他 ESP32 型号  | 尚未逐型号验证 | 可按目标芯片的总线和外设能力评估复用。需确认 ESP-IDF 组件依赖、编译结果和板级连接。                          |
| 非 ESP-IDF 平台 | 暂无配套适配层 | 移植通用驱动需实现相应的[总线和延时接口](include/pdl/interfaces/)，并检查驱动对 FreeRTOS 和 ESP-IDF 的依赖。 |

## 外设驱动

下表按驱动列出库中包含的外设。点击芯片名称可查看公开头文件。ILI9882 的显示和触摸使用不同接口，分两行列出。

| 类别       | 芯片或系列                                                                                      | 驱动接口        | 主要功能                                                                              |
| ---------- | ----------------------------------------------------------------------------------------------- | --------------- | ------------------------------------------------------------------------------------- |
| ADC        | [ADS1115](include/pdl/drivers/adc/ads1115/ads1115.hpp)                                            | I²C             | 四路 16 位差分或单端转换、可编程量程、速率和比较器                                      |
| 音频       | [ES7210](include/pdl/drivers/audio/es7210/es7210.hpp)                                           | I²C             | 1 至 4 路麦克风 ADC 配置、TDM 模式                                                    |
| 音频       | [ES8389](include/pdl/drivers/audio/es8389/es8389.hpp)                                           | I²C             | 编解码器采样配置、音量、静音和麦克风增益                                              |
| 摄像头     | [OV2710](include/pdl/drivers/camera/ov2710/ov2710.hpp)                                          | SCCB（I²C）     | 配置 720p 或 1080p RAW10 输出，帧率 25 fps                                            |
| 显示       | [JD9365](include/pdl/drivers/display/jd9365/jd9365.hpp)                                         | MIPI DSI        | 面板初始化、镜像、反色、休眠和唤醒                                                    |
| 显示       | [JD9365DA](include/pdl/drivers/display/jd9365da/jd9365da.hpp)                                   | MIPI DSI        | 圆屏初始化与控制，提供 BOE 圆屏指令表                                                 |
| 显示       | [ILI9882](include/pdl/drivers/display/ili9882/ili9882.hpp)                                      | MIPI DSI        | 面板初始化、工作、休眠和低功耗模式切换                                                |
| 显示       | [ST7796](include/pdl/drivers/display/st7796/st7796.hpp)                                         | MIPI DSI        | 初始化、镜像、轴交换、反色和开关屏                                                    |
| 触摸       | [GT911](include/pdl/drivers/touch/gt911/gt911.hpp)                                              | I²C             | 读取产品 ID、配置版本和最多 5 个触点                                                  |
| 触摸       | [Jadard](include/pdl/drivers/touch/jadard/jadard.hpp)                                           | I²C             | 读取分辨率、边缘触摸状态和最多 5 个触点                                               |
| 触摸       | [ILI9882](include/pdl/drivers/touch/ili9882/ili9882.hpp)                                        | I²C             | 最多 10 点触摸、工作和低功耗状态控制                                                  |
| 触摸       | [Hynitron CST 系列](include/pdl/drivers/touch/hyn_chip/hyn_chip.hpp)                            | I²C             | 支持 8 组触摸协议，具体型号和功能见[型号对照表](src/drivers/touch/hyn_chip/README.md) |
| 充电管理   | [AXP517](include/pdl/drivers/charge/axp517/axp517.hpp)                                          | I²C             | 充电参数、输入限流、ADC 采集和中断状态                                                |
| 电源管理   | [TG29](include/pdl/drivers/charge/tg29/tg29.hpp)                                                | I²C             | DCDC/LDO 输出、休眠和复位控制、看门狗、ADC 及中断状态                                 |
| 电源管理   | [SGM38121](include/pdl/drivers/power/sgm38121/sgm38121.hpp)                                     | I²C             | 四路输出电压、通道使能和上下电时序                                                    |
| GPIO 扩展  | [XL9555](include/pdl/drivers/expand_io/xl9555.hpp)                                              | I²C             | 16 路 GPIO 方向配置、读写和输入变化检测                                               |
| 键盘扫描   | [TCA8418](include/pdl/drivers/keypad_scan/tca8418/tca8418.hpp)                                  | I²C             | 最多 8 行 10 列、按下和释放事件 FIFO、按键中断和列屏蔽                                |
| LED        | [AW21009](include/pdl/drivers/led/aw21009/aw21009.hpp)                                          | I²C             | 最多 9 路 12 位 PWM，支持单路和整组调光、全局电流设置及各通道电流缩放                 |
| LED        | [WS2812](include/pdl/drivers/led/ws2812/ws2812.hpp)                                            | RMT 或 SPI 单线    | 800 kbit/s GRB 输出，支持 RGB 像素缓冲、亮度缩放、填充、刷新和立即清屏               |
| 运动传感器 | [QMI8658C](include/pdl/drivers/sensor/qmi8658c/qmi8658c.hpp)                                    | I²C             | 三轴加速度、三轴角速度和温度采集                                                      |
| 磁传感器   | [QMC6309](include/pdl/drivers/sensor/qmc6309/qmc6309.hpp)                                       | I²C             | 三轴磁场采集，输出原始值和高斯值                                                      |
| 环境传感器 | [BME280](include/pdl/drivers/sensor/bme280/bme280.hpp)                                          | I²C             | 温度、气压和相对湿度采集，包含 Bosch 校准补偿            |
| 触觉反馈   | [DRV2604、DRV2604L、DRV2605、DRV2605L、DRV2605X](include/pdl/drivers/motor/drv2605/drv2605.hpp) | I²C             | 振动波形序列、实时播放、诊断和自动校准                                                |
| 触觉反馈   | [AW86224](include/pdl/drivers/motor/aw86224/aw86224.hpp)                                         | I²C             | RAM 与 RTP 播放、连续振动、F0 校准、阻抗和电池电压测量                 |
| 卫星定位   | [L76K](include/pdl/drivers/gps/l76k/l76k.hpp)                                                   | UART            | NMEA 语句校验与解析，读取定位、速度、时间和卫星信息                                   |
| 以太网     | [IP101](include/pdl/drivers/eth/ip101/ip101.hpp)                                                | SMI（MDC/MDIO） | PHY 识别、自动协商、10/100 Mbps 链路和双工状态检测                                    |

## 按需选择驱动

组件提供了 `CONFIG_PDL_DRIVER_*` Kconfig 开关。库组件默认不启用可选驱动，板级工程应在
`Board Support Package -> Peripheral Drivers Library -> Driver selection` 中选择板上实际使用的
芯片。BSP 的 `BSP_DRIVER_*` 选项会自动选择对应的 `PDL_DRIVER_*` 符号。禁用后，对应的 `.cpp`
文件不会加入该组件的编译列表。

例如只保留 CO5300 显示和 GT911 触摸驱动时，可以在 `sdkconfig.defaults` 中写入：

```text
CONFIG_PDL_DRIVER_ADC_ADS1115=n
CONFIG_PDL_DRIVER_DISPLAY_CO5300=y
CONFIG_PDL_DRIVER_TOUCH_GT911=y
CONFIG_PDL_DRIVER_AUDIO_ES7210=n
CONFIG_PDL_DRIVER_AUDIO_ES8311=n
CONFIG_PDL_DRIVER_AUDIO_ES8389=n
CONFIG_PDL_DRIVER_CAMERA_OV2710=n
CONFIG_PDL_DRIVER_CHARGE_AXP517=n
CONFIG_PDL_DRIVER_CHARGE_TG29=n
CONFIG_PDL_DRIVER_DISPLAY_JD9365=n
CONFIG_PDL_DRIVER_DISPLAY_JD9365DA=n
CONFIG_PDL_DRIVER_DISPLAY_ILI9882=n
CONFIG_PDL_DRIVER_DISPLAY_ST7796=n
CONFIG_PDL_DRIVER_ETH_IP101=n
CONFIG_PDL_DRIVER_EXPAND_IO_XL9555=n
CONFIG_PDL_DRIVER_GPS_L76K=n
CONFIG_PDL_DRIVER_KEYPAD_SCAN_TCA8418=n
CONFIG_PDL_DRIVER_LED_AW21009=n
CONFIG_PDL_DRIVER_LED_WS2812=n
CONFIG_PDL_DRIVER_MOTOR_DRV2605=n
CONFIG_PDL_DRIVER_MOTOR_AW86224=n
CONFIG_PDL_DRIVER_POWER_SGM38121=n
CONFIG_PDL_DRIVER_SENSOR_QMI8658C=n
CONFIG_PDL_DRIVER_SENSOR_QMC6309=n
CONFIG_PDL_DRIVER_SENSOR_BME280=n
CONFIG_PDL_DRIVER_TOUCH_HYN_CHIP=n
CONFIG_PDL_DRIVER_TOUCH_ILI9882=n
CONFIG_PDL_DRIVER_TOUCH_JADARD=n
```

MIPI DSI 显示驱动还要求目标芯片支持 `SOC_MIPI_DSI_SUPPORTED`，不支持时不会出现在配置菜单中。

## 主控接口要求

- **AW21009**　BSP 控制 EN，并根据地址引脚选择 0x20、0x21、0x24 或 0x25。全局电流码默认为 0，点亮前需按板级负载设置安全的非零值。
- **WS2812**　使用 ESP-IDF 的 `Ws2812Rmt` 和 `PulseBuffer` 时，每颗灯珠使用 3 字节 GRB 发送缓冲区，帧后保持低电平 300 µs。也可使用独占的 8 MHz SPI，模式 0，高位先发，无片选。确认电平兼容后，仅将 MOSI 接到 DIN。在 ESP-IDF 适配层将 `SpiBus::Config::mosi_only` 设为 `true`，无需分配 SCLK 引脚。单次连续传输容量至少为 `600 + 30 × 灯珠数` 字节，包含帧首尾各 300 µs 的低电平。
- **ADC**　ADS1115 驱动使用注入的 I²C 传输和延时接口。板级代码负责 ADDR 地址、SDA/SCL 引脚和上拉配置。8 SPS 单次转换的超时时间应大于 125 ms。
- **AW86224**　供电使能、硬件复位和 I²C 总线由 BSP 提供。使用 RAM 播放前，应用需通过驱动加载产品波形数据。
- **显示**　仅当 `CONFIG_SOC_MIPI_DSI_SUPPORTED` 启用时，[构建脚本](CMakeLists.txt) 才会编译四个显示驱动。I²C 触摸驱动独立编译。
- **摄像头**　OV2710 通过 SCCB 配置寄存器。两种图像模式都需要 24 MHz 外部时钟和单通道 800 Mbps MIPI CSI 接收端。
- **音频**　ES7210 和 ES8389 通过 I²C 配置寄存器。音频数据通道和时钟由 BSP 配置。
- **以太网**　IP101 驱动使用 ESP-IDF 的 `esp_eth` 接口。板级设计需提供兼容的以太网 MAC、RMII 数据线、管理接口和时钟。ESP-IDF 6.0 及以上版本还会通过组件管理器解析 Espressif 的 `espressif/ip101`，以适配 SDK 拆分后的 IP101 头文件。ESP-IDF 5.x 继续使用旧版 `esp_eth_phy.h` 声明。
