# Water Add —— 给 AI 助手的项目入口

ESP8266（D1 mini / ESP-12E）控制的饮水机：舵机按压水龙头/水壶开关，OLED 显示，语音播报，网页与巴法云控制。
工作目录：`D:\AI\AiPC\ESP\WaterAdd`。回复用中文。

## 先读这三份
- `docs/flashing.md` —— 编译与烧录（含本机网络坑、OTA 原理）
- `docs/principles.md` —— 安全原则、EEPROM 地址表、静音体系、Ticker 规范
- `docs/architecture.md` —— 模块与定时器架构

## 编译 / 烧录
```
python tools/ota_flash.py              # 只编译（默认）——体积/内存检查
python tools/ota_flash.py --flash      # 编译 + OTA 上传 + 等重启 + 验证
python tools/ota_flash.py --scan       # 找设备（默认 IP 192.168.8.143）
```
- **默认只编译，不烧录。只有用户明确说"烧录"才执行 `--flash`。**（用户要求）
- 只用 `arduino-cli`（路径见 docs/flashing.md）编译到 `build/cli/`；**不要**用 `build/debug/`（Arduino IDE 的过期产物）。
- OTA 握手走 UDP 8266，设备反向连电脑；**TCP 8266 不监听是正常的**，别用它判断 OTA 是否可用。
- 密码只从 `config.h` 读，不打印、不进命令行。
- 本机 Tailscale 抢了 192.168.8.0/24 路由，所有探测必须绑定 192.168.8.20（脚本已处理）。

## 改代码的红线
- 网页模板留在 PROGMEM + `send_P`；不要用 String 拼整页（曾导致堆溢出、设备失联）。
- `servo_write()` 不得递归；舵机抬起优先于一切；延时回调先查 `dzji_stopped`。
- 编译后看：Flash < 1044 KB、RAM 常驻 ~43%、IRAM 31,549/32,768（96%，不能再涨）。
- 编译输出里新增的 warning 要查清；已有 4 条老警告是无害的（见 docs/flashing.md）。
- EEPROM 地址 0–11 已分配（docs/principles.md），新增参数先查表。`default_level`（EEPROM 11）= 「默认档位」：语音"开始自动烧水/开始接水" 和云端"打开饮水机"都用它；`yun_pct_heat`（EEPROM 0）= 云端命令模式，对"打开"和百分比都生效。语音规则：少→低档，多→高档，没说多少→默认，一壶→10 档。`request_op()` 入口统一钳位 1~10。
- 网页端**没有**雷达按钮（ac41a5e 有意删除，硬件雷达 GPIO13 保留）；米家侧不做新功能。
- **版本号**：`FW_VERSION`（WaterAdd.ino 顶部）是唯一来源，网页角标和 `/state.ver` 都从它取。**每次改代码必须**：修订号 +1 → README「版本」加记录 → 提交 → `git tag vX.Y.Z`（与 GitHub 一致）；预览 `build/ui-preview-v2.html` 的角标手动改成同一个号。`ota_flash.py --flash` 烧完会比对设备版本与源码版本。

## 安全语义（v4.8.0 起，改动前务必理解）
- 壶中水三级状态 `yzuv`：0 无水 / 1 可能有水（放水 ≥10 秒后中途停止；首次操作只提示，10 秒内再次操作或网页确认才执行）/ 2 确定有水（拦截接水、烧水，只加热允许）。只有拿出水壶清零。
- 所有启动入口必须走 `request_op()`（`dzji_down()` 不直接调用）。
- 舵机绝对上限 = `uvww_max + 10` 秒（`servo_cap_s()`），含手动调试；loop 里有第二道保险。
- `op_busy()`（操作中）与 `work_busy()`（含完成提醒勿扰）不同；命令、手动舵机、状态回显用前者。
- 持续加热超时是紧急告警：蜂鸣绕过一切静音，网页红条，每 5 分钟重复，灯灭解除。

## 网页
- 固件页面在 `web.ino` 的 `DEBUG_PAGE`（PROGMEM 原始字符串，定界符 `R"=====(` / `)=====";`）。
- 设计预览：`build/ui-preview-v2.html`（含设备模拟器，可直接用浏览器打开看效果）。改页面时两边同步。
- 接口：`/radar` 返回雷达记录原文（每行 `[MM-DD 周X] HH:MM`，按时间顺序），`/clearradar` 只清雷达；页面 `loadRadar()` 负责按天聚合、统计与 24 小时分布。雷达记录写入在 KEY.ino `radar_trigger()`（由 `radar_tick()` 调用）→ `log.ino radar_log()`（60 秒门限、NTP 无效不记、超 16KB 截断）。**雷达模块是低有效（平时高电平、有人时拉低）**，固件用极性自适应采样 `radar_tick()`（开机 3~10 秒学"无人电平"，变化持续 ≥150ms = 有人，连续 3 分钟自动纠正），不用 OneButton；雷达只感应运动。旧版按高有效写却碰巧能用——改雷达逻辑前先看这段。
- 屏幕标志 `clock_on_screen`：任何显式显示（`OLED()`、`draw_cnt_frame()`、烧水监控、百分比屏）都必须把它清零，否则短按不再亮时钟（v4.8.15 修过一次）。
- `/state` 字段：heat kettle yzuv servo voice_muted beep_muted phase op lv remain over fault fseq heap boiled rd re ver（rd=雷达是否检测到有人，re=开机以来触发次数，调试卡实时显示）。调试卡第一部分是「内存/雷达状态」块，舵机控制在其后。
- **页面函数大多是单行写法，禁止在行中加 `//` 注释**（会吞掉该行后面的代码；编译能过、页面白屏）。注释写在函数前一行，用 `/* */` 或独立 `//` 行。改完页面必须跑 Node 脚本冒烟测试（`vm.Script` 解析 + 调用）。
- 页面脚本可用 Node 做冒烟测试（从 web.ino 抽 `<script>`，用假 fetch/DOM 跑），改完一定要跑。

## 工具
- `tools/ota_flash.py` 编译 / OTA（默认只编译，`--flash` 才烧）；`tools/espota.py` 修过的 espota（绑定 LAN IP）。
- `build/` 被 gitignore：放编译产物、预览、临时脚本。

## 已知问题（用户要求先记录、未授权不要修）
- （已修，待烧录验证）2026-12-08 用户实测：网页端 OLED 镜像"没有对齐"——u8g2 显存按 SSD1306 页格式、**LSB = 顶部行**，`drawOLED()` 原按 MSB 解析导致每 8 行带内翻转。已改为 `bit = y & 7`。
- 记录格式约定：方括号 = 标题（日期/时间，`MM-DD 周X HH:MM`，单字星期，不写年份），方括号后 = 正文。例：`[12-06 日 20:38] 接水+加热 4档 → 完成`、`[12-09 三] 7 次 07:12 07:45`。页面上的卡片叫「烧水记录」（原数据记录），「雷达记录」是独立模块（独立文件、独立清除）。
- 页面约定：**顶部操作条**只用于"操作进行中"和"持续加热故障"（需要随时按停止的重要提示）。实现：覆盖在标题行位置（`body.bar .hd{visibility:hidden}`），页面不推移、不遮挡其他内容。**位置/布局这类取舍先问用户**（v4.8.15 曾擅自改到底部被退回）；"烧水完成/可能有水/水壶不在"这类状态走「实时状态」卡三格下方的状态提示行（同一时刻一条，通栏），瞬时事件走底部 2.2 秒 toast。
- 页面交互约定（2026-12-09 用户反馈后改）：操作条顶部覆盖、不推移页面（用户要求按键位置不能变）；提示条在**底部**（bottom 80px，用户明确要求放底部，不要再挪）且用卡片配色；登录支持回车、失败有红字提示；网页 KEY 时序 = OneButton 默认（500ms 双击窗 / 800ms 长按 / 50ms 去抖）；KEY 模拟键用 Pointer 事件 + `touch-action:pan-y`，滑动不误触、取消后松手忽略。
