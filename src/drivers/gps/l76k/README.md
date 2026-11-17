# L76K GNSS 串口驱动

协议依据：移远《L76K&L26K GNSS 协议规范》V1.2（2021-12-16），
2.1、2.2.1～2.2.6、2.2.8、2.3.1。采用 NMEA ASCII 和 PCAS01，
不包含 CASIC 二进制协议、休眠唤醒控制、配置保存或自动波特率检测。

## 分层与生命周期

- `pdl::gps::L76k`：协议、校验、数据解码、多包卫星组装、PCAS01 命令。
- `pdl::UartDevice`：可移植串口接口，读操作返回实际长度，写成功表示 TX 已排空。
- `pdl::esp_idf::UartDevice`：ESP-IDF UART 驱动，8N1、无流控，RX 环形缓冲。
- BSP：UART 端口、引脚、模块供电/唤醒、读取任务及切换后的通信验证。

UART 对象必须比 L76k 对象存活更久。`L76k::initialize()` 注册 UART；
`deinitialize()` 释放 UART。重复初始化返回 `already_initialized`，重复释放
返回 `not_initialized`。所有调用须由应用串行执行，不可从 ISR 使用。
初始化成功只代表 UART 可用，不代表卫星已定位或已检测到模块。

```cpp
#include <pdl/drivers/gps/l76k/l76k.hpp>
#include <pdl/ports/esp_idf/uart_device.hpp>

// Long-lived objects, preferably static: snapshots contain multiple satellite lists.
pdl::esp_idf::UartDevice::Config config;
config.port = UART_NUM_1;
config.rx_pin = 10; // MCU RX, connected to GNSS TX
config.tx_pin = 11; // MCU TX, connected to GNSS RX
config.baudrate = 9600; // Actual current module speed
static pdl::esp_idf::UartDevice uart(config);
static pdl::gps::L76k gps(uart);
auto status = gps.initialize();
if (pdl::isError(status)) return;

static pdl::gps::L76kData data;
status = gps.read(data, 100);
if (status == pdl::Status::ok && data.rmc.valid) {
    // data.rmc.position.latitude_deg / longitude_deg
    // data.rmc.utc, data.rmc.date, data.rmc.speed_kmh
}
// Continue polling even with no fix. On shutdown, after stopping the reader:
status = gps.deinitialize();
if (pdl::isError(status)) return;
```

## 解析数据

| 记录 | 字段 |
| --- | --- |
| `rmc` | UTC 时间/日期、有效状态、经纬度、速度（节/km/h）、真航向（度）、模式 |
| `gga` | UTC、定位质量、使用卫星数、经纬度、海拔/大地水准面差距（米）、HDOP |
| `gsa[0..2]` | GPS/GLONASS/北斗的 1/2/3 定位类型、12 个卫星 ID、PDOP/HDOP/VDOP |
| `gsv[0..2]` | GPS（含 QZSS）/GLONASS/北斗的可视卫星数，以及 ID、仰角、方位角、C/N0 |
| `vtg` | 真航向（度）、速度（节/km/h）、模式、有效状态 |
| `gll` | 经纬度、UTC、有效状态 |
| `zda` | UTC 时间、四位年份的日期 |

`received` 表示该类记录已收到。`valid` 表示该报文报告定位有效。
UTC 和日期另有 `valid`，UTC 不进行北京时间转换。RMC 两位年份解释为
1980～2079；需要四位年份时使用 ZDA。南纬/西经为负的十进制度。
缺失浮点值为 NaN；无定位报文会清除该报文中的旧坐标/速度/海拔。
缺失卫星 ID 为 0，未跟踪卫星的 C/N0 为 NaN。

这是每类报文最近一次记录的集合，不是同一定位时刻的原子快照。应结合
报文 UTC、有效标志和读取超时判断新鲜程度；例如不能仅因 `gga.received`
为真就认为它与新 RMC 属于同一时刻。`last_sentence` 表示本次最后发布的
类型，`sequence` 每发布一条完整记录递增；一次 read 可能解析多条报文。

GSV 按 GP/GL/北斗（BD 或 GB）分别维护最多 32 颗卫星。只在顺序完整收到该组所有包后
替换公开记录。新组未完成时保留上次完整结果；丢包/乱序不发布残缺列表。
兼容紧凑格式和用空字段补齐未使用卫星槽位的格式；补位字段必须全部为空。
后者参考 TinyGPSPlus 的 `examples/SatelliteTracker/SatelliteTracker.ino`。
仰角、方位角或 C/N0 为空时分别保留为 NaN，不会因此拒绝整条 GSV。
GSA 按 SystemID 分组（1=GPS、2=GLONASS、4=北斗）；单星系报文可由
TalkerID 推断，GN 报文需包含规范定义的 SystemID。

`read()` 每次处理最多 256 字节；`feed()` 可直接传入任意长度串口片段。
固定长度行缓冲支持分包、粘包和 `$` 重同步，严格检查 XOR 校验和。
未知报文、坏校验、超长或非法字段不会覆盖已发布结果，可通过
`statistics()` 查看计数。`busy` 表示读取到片段或没有新的完整支持记录；
`timeout` 表示没有读到字节。输出参数仅在成功发布数据时更新。

诊断统计还包括初始化以来接收的字节数、遇到结束符的完整候选帧数、
校验通过帧数、成功发布记录数，以及最近输入块前 32 字节。统计不因
波特率切换而归零（重新初始化会归零），便于区分无字节、错误速率和
字段解析失败。它不替代 ESP-IDF UART 的硬件帧错误/溢出事件统计。
`last_malformed` 和 `last_unsupported` 分别保留最近一条相应的被拒绝报文
（包含 `$`、逗号和校验和，不含 CR/LF），可定位具体格式问题。它们是历史
记录，后续正常报文不清除它们；重新初始化时清空。坏校验仅增加校验错误
计数，不覆盖这两条诊断记录。

## 波特率切换

| bps | PCAS01 参数 | 完整命令（另加 CR LF） |
| --- | --- | --- |
| 4800 | 0 | `$PCAS01,0*1C` |
| 9600 | 1 | `$PCAS01,1*1D` |
| 19200 | 2 | `$PCAS01,2*1E` |
| 38400 | 3 | `$PCAS01,3*1F` |
| 57600 | 4 | `$PCAS01,4*18` |
| 115200 | 5 | `$PCAS01,5*19` |

`gps.setBaudrate(115200, 100)` 在旧波特率发送并排空命令，再修改主机
UART 波特率、清空 RX 和解析快照。超时必须大于 0，同波特率调用不发送命令。
此设置没有规范定义的 PCAS ACK；驱动成功仅表示命令发送和本机串口切换成功，
需要继续读取有效 NMEA 验证。BSP 的 `gps_set_baudrate()` 已实现这一验证。
发送失败或本机配置失败可能使模块状态不确定，不能假定模块仍在旧速率。

本驱动不保存配置、不复位模块。UART 释放或 MCU 单独重启不会将仍在运行的
模块恢复为 9600，再次初始化须传入实际速率。若应用停止读取，有限的 UART
缓冲仍可能溢出，应持续轮询。

## 验证

独立主机测试位于 `tests/l76k`，不依赖 ESP-IDF，也不需要硬件：

```powershell
cmake -S components/peripheral_drivers_lib/tests/l76k -B build/l76k-tests -G Ninja
cmake --build build/l76k-tests
ctest --test-dir build/l76k-tests --output-on-failure
```

需已配置主机 C++17 工具链。测试覆盖厂商报文样例、字节片段、南西坐标、
日期/数值校验、无定位清除、坏校验/溢出恢复、多星系 GSV 组装、串口故障、
六档波特率命令字节和先发送后切换的顺序。
另覆盖现场日志中的无角度 GSV、无定位到有效定位的直接切换、尾部空卫星
槽位兼容，以及最大长度被拒绝帧的原文保留。
板级接入与构建例程见项目 `main/examples/gps`。
