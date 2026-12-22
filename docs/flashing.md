# 编译与烧录指南（Water Add / ESP8266 D1 mini）

> 默认**只编译**：`python tools/ota_flash.py`
> 用户明确要求烧录时：`python tools/ota_flash.py --flash`（编译 + OTA 上传 + 等重启 + 验证）
> 下面是原理和踩过的坑，遇到问题再看。

## 1. 环境

| 项目 | 值 |
|---|---|
| 板子 | D1 mini（ESP-12E，ESP8266EX，4MB Flash） |
| FQBN | `esp8266:esp8266:d1_mini`（core 3.0.2，Flash 布局 4MB / FS 2MB / OTA 槽 ~1019KB） |
| 编译器 | Arduino IDE 自带 arduino-cli：`C:\Users\Gm\AppData\Local\Programs\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe` |
| 库 | OneButton、PubSubClient 2.8、U8g2（用户库目录 `D:\OneDrive\文档\Arduino\libraries`），其余随 core |
| 设备 IP | 2026-12-08 时为 `192.168.8.143`（DHCP，可能变；`--scan` 可按网页标题找） |
| 电脑 LAN IP | `192.168.8.20`（有线网卡；同时装有 Tailscale/ZeroTier/VMware，见第 4 节） |

Arduino IDE 自己的构建产物在 `build/debug/`（经常是过期的，**不要拿它烧**）；我们统一用 arduino-cli 输出到 `build/cli/WaterAdd.ino.bin`。

## 2. 编译

```
arduino-cli compile --fqbn esp8266:esp8266:d1_mini --build-path build\cli --warnings all D:\AI\AiPC\ESP\WaterAdd
```

看三行输出，任何一项越界都不要烧：

| 指标 | 2026-12-08 实测 | 红线 |
|---|---|---|
| Sketch uses（Flash） | 632 KB（60%） | < 1044 KB（OTA 槽上限） |
| Global variables（常驻 RAM） | 35.5 KB（43%） | 运行时剩余堆应 > 8 KB（网页调试页可看 `剩余内存`） |
| IRAM | 31,549 / 32,768（96%） | 不能再涨；剩余 4% 是乐鑫 SDK 占的，没有裁剪空间 |

已知的 4 条老警告（mqtt 未用参数已清、ntp snprintf 截断提示、WaterAdd 两处 lambda 捕获全局变量）是无害的；**新增警告要查**。

## 3. OTA 烧录（首选）

```
python tools/ota_flash.py                 # 只编译（默认），不烧
python tools/ota_flash.py --flash         # 编译 + OTA 上传 + 等重启 + 验证
python tools/ota_flash.py --flash -i 192.168.8.x  # 设备 IP 变了
python tools/ota_flash.py --scan          # 只找设备
```

脚本做的事：从 `config.h` 读 `OTA_PASSWORD`（不打印）→ 绑定电脑 LAN IP → 用 `tools/espota.py` 发握手 → 上传 → 等设备重启 → 抓首页确认 v4.8 页面特征 → 读 `/state` 打印剩余堆。

### 原理（必须知道，否则会误判）

ESP8266 的 ArduinoOTA 协议：
1. 电脑用 **UDP** 往设备的 `8266` 端口发一条邀请（含大小、MD5、电脑 IP、电脑端口）。
2. 设备回 `OK` 或要求 `AUTH`（MD5 挑战）。
3. 设备**主动 TCP 连回**电脑的临时端口，电脑在那条连接上推固件，设备边收边写到另一个 OTA 槽。
4. 设备回 `Result: OK` 后重启，引导程序切换到新槽。

所以：
- **TCP 8266 不监听是正常的**。`Test-NetConnection 设备 -Port 8266` 显示拒绝 ≠ OTA 没开。2026-12-08 就是据此误判了两轮。
- 判断 OTA 是否可用，只有一种办法：直接发握手，`tools/espota.py` 回 `No Answer` 才是没起来。
- 上传期间设备如果断电，旧固件不受影响（写的是另一个槽），重启后仍可再试。

### 设备侧 OTA 什么时候不启动

`ArduinoOTA.begin()` 只在 WiFi 连上后才调用。老固件（< v4.8.1）只在开机 45 秒内等 WiFi，超时就永远没有 OTA（网页照样能用，因为 WebServer 监听所有接口）。
- 现象：握手 `No Answer`。处理：断电重上电，等 30 秒再试。
- v4.8.1 起在 `loop()` 里补启动，连晚了自己会开，不再需要重启。

## 4. 本机网络坑

- **Tailscale 抢路由**：`route print` 会看到 `192.168.8.0/24` 同时有 Tailscale（metric 5，经 100.100.100.100）和网卡（metric 281）两条，流量默认走 Tailscale。表现是：`ping`/TCP 探测时好时坏，`UDP 选路法` 得到的是 100.x 地址。
  - 对策：所有探测和 espota 都**绑定 192.168.8.20**。`tools/espota.py` 已按 `-I` 绑定 UDP/TCP 套接字；`ota_flash.py` 默认就用 192.168.8.20（可用 `-I` 覆盖）。
- **Windows 防火墙**：设备要连回电脑的临时端口，python 需要入站放行（本机已放行；换电脑首次会被拦，表现为握手 OK 但 `No response from device`）。
- **ZeroTier / VMware 虚拟网卡**也会干扰选路，同上处理。

## 5. USB 烧录（兜底）

设备 USB（CH340）插电脑后会出现 `USB-SERIAL CH340 (COMx)`（本机历史出现过 COM5/6/7；`Get-PnpDevice -Class Ports` 可看）。

```
arduino-cli upload -p COMx --fqbn esp8266:esp8266:d1_mini build\cli\WaterAdd.ino.bin
```

什么时候需要 USB：设备起不来（boot loop）、WiFi 彻底连不上（会开热点 `WaterAdd`/`wateradd`，网页在 `192.168.4.1` 但没有 OTA）、或握手反复 `No Answer`。

## 6. 烧完必查

1. 页面能打开，顶部“在线”，调试页 `剩余内存` ≈ 30 KB 以上（2026-12-08 实测 36 KB）。
2. OLED 无花屏（I2C 已提到 400 kHz；花屏就退回 300k）。
3. 短按 KEY 亮时钟；三级水状态按 README v4.8.0 的顺序过一遍。
4. 日志（数据记录 → 使用日志）有 `[--:--] WiFi已连接 <家庭 WiFi>`，时间戳随后变成真实时间（NTP 同步）。

## 7. 固件红线（改代码前看）

- 网页模板必须留在 `PROGMEM` 并用 `send_P` 直发；**不要**用 `String` 拼整页（v4.7.1 的堆溢出事故）。
- `servo_write()` 不能递归（v4.7.1 修复过自递归）。
- 舵机抬起永远优先；任何新增延时回调都要先检查 `dzji_stopped`。
- IRAM 已 96%：不要再引入中断密集的库（第二个 SoftwareSerial、新的 Servo 实例等）。
- 安全规则见 `docs/principles.md`，架构见 `docs/architecture.md`。
