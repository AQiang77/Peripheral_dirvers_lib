# HYN 触摸驱动

`pdl::touch::HynChip` 将提供的 `hyn_driver_for_esp32` 中全部 8 组芯片的运行期协议移植到 PDL。
公开头文件：`pdl/drivers/touch/hyn_chip/hyn_chip.hpp`。
参考版本为 `Hynitron V2.10 20241111`，以提供目录中实际修改后的 `hyn_cst*.c` 为准；未提供芯片数据手册或勘误。

| `HynChipSeries` | 原源码标注的型号 | 7 位运行地址 | 信息/报点命令宽度 | 身份检查 |
| --- | --- | --- | --- | --- |
| `cst3xx` | CST328/128/140/148/340/348 | `0x1A` | 2 字节 | 必须配置 `expected_chip_type` |
| `cst3240` | CST3240 | `0x5A` | 2 字节 | `0x3240` |
| `cst66xx` | CST36xx/35xx/66xx/68xx/148E | `0x58` | 4 字节 | 固件类型高 16 位为 `0xCACA`；可附加精确 ID |
| `cst36xxes` | CST154ES/3654ES/3640ES | `0x58` | 4 字节 | 固件类型高 16 位为 `0xCACA`；可附加精确 ID |
| `cst7xx` | CST726/826/830/836U | `0x15` | 1 字节 | 必须配置 `expected_chip_type` |
| `cst8xxT` | CST816T/816D/820/08C | `0x15` | 1 字节 | 必须配置 `expected_chip_type` |
| `cst92xx` | CST9217/9220 | `0x5A` | 2 字节 | `0x9217` / `0x9220` |
| `cst226se` | CST226SE/8922 | `0x5A` | 2 字节 | 原代码检查固件类型 `0x00A8` |

型号清单来自厂商移植说明和 `hyn_core.c`，表示其协议分组，并非逐颗硬件验证结果。
两个 `0xCACA` 协议组的签名不能区分全部具体型号，应用必须明确选组，必要时设置精确 ID。
`expected_chip_type` 是固件返回的类型值，不保证等于产品名称中的数字。CST3xx 为 16 位，CST7xx/8xxT 为 8 位。
源码未给出这三组完整、可信的 ID 表，因此驱动要求板级提供预期值，不猜测白名单。

## 传输、复位与线程

- 默认频率为原 ESP32 代码使用的 200 kHz，并非数据手册验证的上限。
- 命令按大端发送，长度严格保留。例如 `D0 00 00 00` 为 4 字节，`00 02` 与 `02` 不相同。
- 原 `hyn_i2c.c` 用独立写、读事务，带 STOP；本驱动使用 `I2cDevice::write()` / `read()` 保留这一行为。
  未提供数据手册来确认 repeated-start 的兼容性，因此不擅自改用 `writeRead()`。
- 多点续读保留各组差异：CST66xx/36xxES 连续 `read()`；CST3xx/3240/226SE 读 `D0 07`；CST92xx 一次读 30 字节。
- `timeout_ms` 非零，约束每次 I²C 事务；不包含整组事务和协议延时。方法无隐藏堆分配。
- 驱动不操作 GPIO、不创建任务。BSP 负责供电、RST、INT，完成复位和等待后调用 `initialize()`。
- 参考复位低电平时间：CST3xx/7xx/226SE 为 10 ms，CST3240/66xx/92xx 为 8 ms，CST36xxES 为 2 ms，CST8xxT 为 11 ms。
  拉高后参考等待通常为 50 ms，CST92xx 为 40 ms；CST8xxT 失败恢复路径使用 80 ms。
  示例考虑默认 100 Hz RTOS tick 的量化，统一使用较宽裕的 50 ms / 100 ms。BSP 必须保证实际等待满足参考时序。
- INT 按原例使用下降沿或低电平有效。在任务中读取，ISR 只负责通知。应用须串行化同一对象的全部访问和整个报点事务。
- 总线寿命长于 transport，transport 与 `Delay` 的寿命长于芯片对象。ESP-IDF transport 必须在 bus 初始化后构造。

## 使用

下面假设 `bus` 已初始化，BSP 已完成硬件复位和启动等待。

```cpp
#include <pdl/drivers/touch/hyn_chip/hyn_chip.hpp>
#include <pdl/ports/esp_idf/i2c_device.hpp>
#include <pdl/ports/esp_idf/task_delay.hpp>

pdl::touch::HynChipConfig config{};
config.series = pdl::touch::HynChipSeries::cst226se;
// CST3xx/7xx/8xxT 必填已核验的固件类型：config.expected_chip_type = ...;
pdl::esp_idf::I2cDevice device(
    bus, pdl::touch::HynChip::defaultI2cAddress(config.series),
    pdl::touch::HynChip::defaultI2cFrequencyHz);
pdl::esp_idf::TaskDelay delay;
pdl::touch::HynChip touch(device, delay);
auto status = touch.initialize(config);
if (pdl::isOk(status)) {
    pdl::touch::HynChipInfo info{};
    status = touch.readChipInfo(info); // 初始化时的快照，不重新切换控制器模式
    if (pdl::isOk(status)) {
        pdl::touch::HynTouchData data{};
        status = touch.readTouchData(data); // 在收到 INT 后调用
        if (pdl::isOk(status) && data.has_touch) {
            // finger_count 为按下点数；points[0..point_count) 包括抬起记录。
            // 根据 pressed 过滤触点，坐标方向/缩放由 BSP 或 GUI 处理。
        }
        // busy 不更新 GUI；其他错误应记录并交由板级决定是否重试/复位。
    }
}
// initialize 失败也可调用，用于重试清理失败后保留的 transport。
const auto cleanup = touch.deinitialize();
if (pdl::isError(cleanup) && cleanup != pdl::Status::not_initialized) {
    // 记录错误，在销毁总线前重试清理。
}
```

`readTouchData()` 最多输出 5 个点；CST7xx/8xxT 原运行协议最多 2 点。
`has_touch`、`key_count`、`has_gesture`、`has_proximity` 区分事件；纯按键或手势帧不会被误当作触摸释放。
合法零点触摸帧清空点数据；按下和抬起混合时 `finger_count` 只计算 `pressed` 点，不能用它当作 points 的遍历长度。
读取或 ACK 失败时，整个输出保持不变。非法点数、标志或校验和返回 `invalid_data`；已读的坏帧仍确认，避免持续占用 INT。
第一段事务失败时不盲目确认尚未读到的帧。已消费标记返回 `busy`。

按键 ID、手势代码保留原始编码，各组含义不同；应用负责映射。
CST7xx/8xxT 不沿用原示例以坐标伪造的压力，`strength` 为 0。其分辨率、传感器数量无法从所读信息验证，返回 0 表示不可用。
CST92xx 保留第一个触点与后续触点不同的坐标偏移、事件和压力编码。
CST66xx 校验原代码的 `0x55 + payload` 校验和；CST36xxES 原校验代码被注释，本驱动也不假造校验规则。

## 模式和诊断

| 功能 | 支持范围 |
| --- | --- |
| 初始化、信息快照、普通报点、手势、深度休眠 | 全部 8 组 |
| 低功耗模式 | CST66xx、CST36xxES、CST92xx |
| ESD 值/状态读取 | 除 CST7xx/8xxT 的原函数为空实现外，其余 6 组 |
| 接近感应启停 | CST36xxES、CST7xx |

`setWorkMode()` 只在总线命令成功后提交模式。多命令模式切换失败会使会话失效：先 `deinitialize()`，BSP 复位并等待，再 `initialize()`。
深度休眠的唤醒，以及 CST8xxT 离开手势模式，也必须按此流程操作；不把原来的 GPIO 复位藏进通用驱动。
`deinitialize()` 只释放 transport，不发送休眠命令。清理失败时保留所有权，以便重试。

ESD API 返回原始 heartbeat/status，返回 0 本身不等于传输失败。部分组有校验和；CST36xxES 需等待 200 ms，合法状态为 `0x20` / `0xA0`。
由 BSP 决定检测周期、连续不变的判定以及复位恢复，不在驱动内自动断电或重启。
CST3xx/226SE 的 proximity 地址/长度和 CST66xx 的启停字节在提供源码中存在歧义，CST3240/8xxT/92xx 的相应接口为空；这些启停操作返回 `unsupported`。

本次移植正常运行协议，不引入原配置 `HYN_POWER_ON_UPDATA=0` 下未启用的固件烧写流程和面板专用二进制。
工厂测试、raw/diff/baseline/calibration、bootloader/flash/module-ID 访问不提供 API：原平台扩展含空桩、依赖板级 IRQ、阈值或面板文件，缺少可验证的完整契约。
该目录也没有 `hyn_cst1xx.c`，只有固件头和外部声明，不能据此增加独立 CST1xx 实现。

## 构建与验证

完整 ESP-IDF 消费示例位于 `examples/hyn_touch`，默认引脚取自本项目 BSP，默认芯片组为 CST226SE。
它在任务中检查低 INT、读取并打印约 10 秒报点，然后清理设备与总线。更换屏幕时修改示例中的 `chipConfig` 和引脚。
在配置好的 ESP-IDF 终端，从仓库根目录执行（仅构建，不烧录）：

```powershell
idf.py -C components/peripheral_drivers_lib/examples/hyn_touch `
  -B "$PWD/build/hyn-touch-idf" `
  -D "SDKCONFIG=$PWD/build/hyn-touch-idf/sdkconfig" build
```

编译通过不代替实机的触点轨迹、I²C 波形、INT 时序与睡眠恢复验证。
