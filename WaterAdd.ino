#include <Ticker.h>
#include <Servo.h>
Servo myservo1;  // 设置舵机名称
#include "momo.h"
#include <U8g2lib.h>
#include <OneButton.h>
// #include <Arduino.h>
#include <SoftwareSerial.h>
#include <ESP8266WiFi.h>
#include <ArduinoOTA.h>
#include <EEPROM.h>
#include "WaterAdd.h"  // 本地配置（WiFi/OTA 密码/巴法云）：值在 D:\AI\AiPC\vault\WaterAdd.h，不进仓库
#include <ESP8266WebServer.h>
ESP8266WebServer web_server(80);  // 网页控制服务（实现见 web.ino）

byte uart_cmd[5] = {};           // 接收参数5位
byte send_cmd[7] = {};           // 发送参数7位
SoftwareSerial ESPserial(3, 1);  // RX/TX

Ticker beep_ticker;  // 定时器，声音短
Ticker dzji_ticker;  // 定时器，舵机运动
Ticker jxre_ticker;  // 定时器，舵机渐进按压（重复型）
Ticker drop_ticker;  // 定时器，舵机「甩」（独立，不与重复型定时器混用）
Ticker tixk_ticker;  // 定时器，提醒
Ticker jiui_ticker;  // 定时器，计时器显示
Ticker OLED_ticker;  // 定时器，屏幕显示
Ticker safety_ticker;  // 兜底抬起定时器，防止舵机持续按压
Ticker kbeep_ticker;   // 水壶放下时的第二声提示（两短声）
Ticker voice_ticker;  // 延迟语音播报专用（原来借用 jxre_ticker，会让 op_busy()/网页阶段误判为"按压中" 1~2 秒）

OneButton KEY2(0, true);     // 按钮2，触发时低电平
OneButton KEY1(14, true);    // 按钮1
OneButton KEY13(13, false);  // 雷达 LD1030（10.525GHz X 波段）：有人移动时 O 输出 3.3V 高电平；高有效 + 内部上拉，与老固件 esp_Net-6.1 写法一致
OneButton KEY12(12, true);   // 接近开关，烧水壶，触发时低电平
#define KEY12Pin 12          // 接近开关，用于直接读取引脚电平
#define KEY22Pin 2           // 烧水指示器(红灯)，触发时低电平

#define beepPin 16  // 引脚_蜂鸣器
#define servo1 15   // 引脚_舵机
#define sda 4       // data引脚显示器
#define scl 5       // clock引脚显示器

int beepING = 0;     // 蜂鸣器模式；0为低电平触发，1为高电平触发。
#define up 0         // 舵机复位角度
#define FW_VERSION "4.9.21"  // 固件版本（唯一来源）：网页角标、/state.ver 都从这里取。改代码必须同步 +1，并在 README 记录、打 git tag
int down = 115;      // 舵机按下角度（2026-12-02 网页标定）
int down_max = 160;  // 舵机深压角度，渐进按压上限（2026-12-02 网页标定）
int drop1 = down_max - 3;  // 【甩】第 1 档角度 = 深压角度 -3°
int drop2 = down_max + 3;  // 【甩】第 2 档角度 = 深压角度 +3°
int pos = down;      // 舵机临时转动角度
int servo_now = 0;   // 舵机当前角度（供网页显示；Servo.read() 在 ESP8266 上不可靠，用变量跟踪）
int dzji_retry = 0;  // 舵机按压阶段：0=渐进，1=甩1档，2=甩2档，3=失败
int dzji_heat_only = 0;  // 只加热模式：压到加热灯亮后直接抬起（不放水）
int yun_pct_heat = 0;   // 云端命令模式：「打开」和百分比命令都按它执行。0=只接水，1=接水+加热（网页可设，EEPROM 地址0 持久化）
int cnt_style = 0;      // 放水倒计时样式：0=同屏（操作+百分比+倒数并存），1=分开（先百分比再倒数）
int cnt_mode = 0;       // 倒计时表头模式：0=放水，1=烧水（网页可设样式，模式由操作类型决定）
int cnt_level = 0;      // 本次放水档位（倒计时表头显示用）
int cnt_total = 0;      // 本次放水总秒数（倒计时起点）
int tixk_cnt = 0;       // 提醒响铃计数（独立于计时显示，避免共用串台）
bool night_mode = false;    // 夜间静音：23:00~07:00 语音模块不播报（EEPROM 持久化）
bool voice_muted = false;   // 语音模块静音（运行时，重启复位）
bool beep_muted  = false;   // 蜂鸣器静音（运行时，重启复位）
bool voice_auto  = false;   // 语音被夜间自动关闭（用于早上精确恢复）
bool beep_auto   = false;   // 蜂鸣器被夜间自动关闭
bool night_applied = false; // 本次会话是否已应用夜间静音
int schedule_hour = -1;     // 定时烧水小时（-1=关闭）
int schedule_min = 0;       // 定时烧水分钟
int schedule_last_day = -1; // 防重复触发：记录上次触发的日期
bool schedule_once = false; // 定时模式：true=仅一次（触发后自动关闭）

// 当前操作追踪（完整事件记录：只在操作结束时写入一条汇总）
String cur_op = "";             // "放水" / "接水+加热" / "只加热"
int cur_op_level = 0;           // 档位
unsigned long cur_op_start = 0; // 开始时间 millis()
String cur_op_note = "";        // 附加说明（"（定时）"等）
bool dzji_heating_ok = false;   // 加热已确认（dzji_pos/dzji_drop_fast 检测到 KEY22 LOW 时置 true）
bool dzji_stopped = false;      // 已停止标志：dzji_up 置 true，dzji_down 复位；所有迟到回调必须检查此标志后直接返回

bool yuyb_on = 1;  // 是否开启语音播报
int jishi = 0;     // 计时器变量
int yzuv = 0;     // 壶中水状态：0=无水，1=可能有水（放水≥10秒后中途停止，首次操作只提示），2=确定有水（拦截接水/烧水）
#define WATER_MAYBE_SEC 10  // 放水途中停止：实际放水达到此秒数 → 判为"可能有水"
bool dzji_confirm = false;   // request_op 传入："可能有水"下用户已二次确认
int fault = 0;               // 故障标志供网页：0 无，1 持续加热超时（紧急，蜂鸣绕过静音）
int fault_seq = 0;           // 故障提醒序号：每次紧急蜂鸣 +1，网页据此在"知道了"后重新弹出
unsigned long fault_alarm_at = 0;  // 上次紧急蜂鸣时刻（每 5 分钟重复）
unsigned long servo_down_since = 0;  // 舵机离开 0° 的时刻（loop 第二道保险用）
bool ota_ready = false;  // OTA 服务是否已启动（开机 45 秒内没连上 WiFi 时，在 loop 里连上后补启动）
bool clock_on_screen = false;  // 时钟正在显示（声明在这里：WaterAdd.ino 在拼接顺序最前，KEY.ino 也要用）
bool boiled = false;     // 壶里的水是否烧开过（时钟提示"水已烧好"/"壶中有水"）
// 烧水学习（v4.9.14）：记两个原始时刻，不再用"放水结束"当烧水起点
unsigned long heat_start_ms = 0;   // 本次加热灯亮时刻（烧水计时起点，含放水段）
unsigned long water_start_ms = 0;  // 本次阀门开始动作时刻（放水计时起点）
uint16_t cur_water_sec = 0;        // 本次实际放水秒数（供学习，不用档位换算值）

int uvww_max = 36;    // 水位最大值（10档=100%的总放水秒数，EEPROM 地址10，默认36）
int uvww_didh = 4;                                // 水位低档 ，百分比，最大10档
int uvww_gcdh = 8;                                // 水位高档 ，百分比，最大10档
// 雷达诊断：原始电平（/state.rl，调试卡实时显示——人离开应为低、挥手应变高）与开机以来触发次数（/state.re）
int radar_raw = 0, radar_edges = 0;
// 雷达持续时长诊断（v4.9.18，临时）：每次触发记录高电平持续毫秒数到 /radar2.txt，用来区分"真人 2~5 秒"和"干扰短脉冲"
unsigned long radar_high_start = 0;   // 本轮高电平开始时刻（0 = 当前为低）
unsigned long radar_high_ms = 0;      // 本轮高电平持续毫秒
bool radar_high_open = false;         // 本轮是否还没结束
// 雷达原始波形采样（v4.9.20，临时）：每 100ms 读一次 GPIO13，跳变就记一笔，用来区分"没人时卡高"和"没人时正常低"
unsigned long rd_next_ms = 0;         // 下次采样时刻
int rd_prev_lvl = -1;                 // 上次采样电平（-1 = 还没采过）
unsigned long rd_run_start = 0;       // 当前电平段起始时刻
unsigned int rd_run_count = 0;        // 本次开机写入的采样行数（用来控制文件大小）
int default_level = 8;                           // 「默认档位」（EEPROM 地址11，1~10，默认8）：语音"开始自动烧水/开始接水"、云端"打开饮水机"都用它；网页「按键默认档位」行可设
int uvww_s = (uvww_didh * uvww_max + 5) / 10;  // 将水位档位映射到实际时间（四舍五入，避免截断）

// 加热检测成功后的统一入口：设标志 → 播报 → 分流（只加热抬起 / 接水+加热继续）
void dzji_heat_success() {
  if (dzji_stopped) return;  // 用户已停止：忽略迟到的加热检测回调
  heat_start_ms = millis();  // 烧水计时起点 = 加热灯亮：放水期间机器已经在加热，不能从放水结束才算
  dzji_heating_ok = true;
  TX_yuyb(2);
  if (dzji_heat_only) {
    dzji_up(0);
  } else {
    cnt_mode = 1;  // 烧水模式
    servo_write(down);  // 舵机从加热角度切到放水角度
    cnt_start(cnt_level, uvww_s, false);
    dzji_ticker.once_scheduled(uvww_s, [uvww_s]() {
      if (dzji_stopped) return;  // 迟到回调保护：用户已停止则不执行
      dzji_up(0);
    });
  }
}

U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/U8X8_PIN_NONE, /* clock=*/scl, /* data=*/sda);
// U8G2 初始化头文件//

// WiFi 信息从 config.h 读取（本地文件，不提交 git）
const char *ssid = WIFI_SSID;
const char *password = WIFI_PASS;  // _shared.h 里叫 WIFI_PASS（原 config.h 叫 WIFI_PASSWORD）

bool op_busy()  // 有操作在执行（按压/甩/放水倒计时/烧水监控任一）——命令、手动舵机、状态回显都用这个判断
{
  return jxre_ticker.active() || drop_ticker.active() || dzji_ticker.active() || jiui_ticker.active();
}

bool work_busy()  // 忙碌勿扰：操作进行中 或 完成提醒响铃中（屏幕时钟清理、定时烧水等"别打扰"的场景用）
{
  return op_busy() || tixk_ticker.active();
}

int short_press()  // 短按统一逻辑（物理键与网页 /key 共用）：1=已抬起舵机，2=已静音提醒（不改壶中水状态），0=显示时钟
{
  // 急停语义：操作进行中，或舵机不在 0°（手动调试按压）→ 一律立即抬起。物理键是唯一不依赖网络的"松开舵机"，任何状态都必须生效
  if (op_busy() || servo_now != up) { dzji_up(2); return 1; }
  if (tixk_ticker.active()) { tixk_ticker.detach(); return 2; }  // 提醒响铃中按一下 = 只关铃声（此时舵机已在 0°）
  lightScreen(false); return 0;  // 舵机在 0° 且无操作 → 才显示时钟（有烧开的水先图标 5 秒）
}

unsigned long web_last_hit = 0;  // 最近一次局域网客户端访问网页/接口的时刻（MQTT 僵尸检测：有人能访问 = 局域网是通的）

void servo_write(int angle)  // 舵机统一写入入口：记录当前角度供网页显示；记录离开 0° 的时刻供第二道保险
{
  if (angle != up && servo_now == up) servo_down_since = millis();
  servo_now = angle;
  myservo1.write(angle);
}

void log_complete(String result)  // 操作结束时写入一条完整记录
{
  if (cur_op.length() == 0) return;
  unsigned long elapsed = (millis() - cur_op_start) / 1000;
  String level_str = (cur_op == "只加热") ? "" : (" " + String(cur_op_level) + "档");
  log_event(cur_op + level_str + " → " + result + "，共" + String(elapsed) + "秒" + cur_op_note);
  cur_op = "";
  cur_op_note = "";
}

int servo_cap_s() { return uvww_max + 10; }  // 舵机绝对上限：离开 0° 不得超过 总接水秒数+10（所有操作、手动调试统一，不按档位）

int dzji_down(int uvww, int jxre)  // 舵机工作：0=放水，1=接水+加热，2=只加热；返回 0=已开始，1=未执行（被拒绝）
{
  dzji_stopped = false;  // 新操作开始，清除停止标志
  if (servo_now != up) servo_write(up);  // 手动按压没归零就启动新操作：先归零，避免第二道保险按旧时刻提前判超时
  bool confirmed = dzji_confirm; dzji_confirm = false;  // 由 request_op 传入："可能有水"状态下用户已二次确认
  cur_op = (jxre == 0 ? "接水" : (jxre == 1 ? "接水+加热" : "只加热"));
  cur_op_level = uvww;
  cur_op_start = millis();
  if (yzuv != 0 && jxre != 2 && !(yzuv == 1 && confirmed)) {  // 确定有水 → 拦截；可能有水且未确认 → 拦截（正常应先经 request_op 提示）。只加热不受限
    cur_op = "";  // 未实际执行：清掉操作名，避免之后误记"用户停止"日志、误显示在网页吸顶条
    if (voice_ticker.active()) TX_yuyb(4);     // 上一条延迟播报还没出：立即播报，不碰它
    else voice_ticker.once_ms_scheduled(1500, []() { TX_yuyb(4); });  // 延迟播报（独立定时器，不影响按压状态判断）
    OLED(7, 2000);
    return 1;
  }

  if (digitalRead(KEY12Pin) == LOW) {          // 检测水壶
    if (jxre != 2) boiled = false;             // 新加的是冷水
    uvww_s = (uvww * uvww_max + 5) / 10;       // 根据档位换算秒数（四舍五入）
    heat_start_ms = 0;                         // 新操作先清零烧水起点：由本次"加热灯亮"重新记录，避免沿用上一次起点误判加热异常
    water_start_ms = (jxre == 2) ? 0 : millis();  // 放水计时起点 = 阀门开始动作（深压段也在出水）；只加热没有放水，不记
    if (jxre >= 1) {
      dzji_heat_only = (jxre == 2);             // 只加热：压到加热灯亮后直接抬起
      cnt_level = uvww;                         // 记录档位（倒计时表头显示用）
      if (cnt_style != 0) {
        // 分开：交互顺序 档位百分比（约 1 秒确认）→ 加热图标（按压中）→ 倒计时（纯数字）
        clock_on_screen = false;
        u8g2.clearBuffer();
        u8g2.setFont(u8g2_font_inr49_mf);
        u8g2.setCursor(0, 63);
        u8g2.println(String(uvww) + "0%");
        u8g2.sendBuffer();
        OLED_ticker.once_ms_scheduled(2000, []() {  // 2 秒后转入加热图标（若仍在按压/甩）；用户反馈 1 秒太短
          if (jxre_ticker.active() || drop_ticker.active()) OLED(6, 0);
        });
      } else {
        // 同屏：不出现百分比，按压中直接显示加热图标，红灯亮后进入"烧水 80%"+倒计时
        OLED(6, 0);
      }
      dzji_retry = 0;                           // 重置按压阶段
      servo_write(down);                     // 舵机
      jxre_ticker.attach_ms_scheduled(200, dzji_pos);  // 【第一步】渐进按压
      safety_ticker.once_scheduled(servo_cap_s(), safety_up);  // 绝对上限（含点火按压/甩的时间）
    } else {
      cnt_mode = 0;  // 放水模式
      cnt_start(uvww, uvww_s + 2, true);  // 放水倒计时（含 2 秒补偿按压，数到 0 抬起；先显示百分比）

      servo_write(down);  // 舵机
      //不加热，则水位再增加3秒
      dzji_ticker.once_scheduled(uvww_s + 2, [uvww_s]() {
        if (dzji_stopped) return;  // 迟到回调保护
        dzji_up(0);
      });
      safety_ticker.once_scheduled(servo_cap_s(), safety_up);  // 绝对上限
    }
  } else {
    // 【无水壶】
    cur_op = "";  // 未实际执行：清掉操作名
    voice_ticker.once_ms_scheduled(100, []() {  //延迟播报（独立定时器）
      TX_yuyb(5);                               // 请放入水壶
    });
    OLED(5, 2000);
    return 1;
  }
  return 0;
}

void safety_up()  // 兜底抬起（每次操作的硬上限）：操作进行中 → 走完整收尾（停倒计时、记日志、播报）；手动舵机 → 只抬起
{
  if (!dzji_stopped && cur_op.length() > 0) { dzji_up(3); return; }
  dzji_stopped = true;     // 阻止所有迟到回调
  servo_write(up);
  pos = down;
  jxre_ticker.detach();
  drop_ticker.detach();
  dzji_ticker.detach();
  jiui_ticker.detach();
}


void dzji_pos()  // 【第一步】渐进按压至加热（7°粗调 + 3°精调）
{
  if (dzji_stopped) return;  // 迟到回调保护：已停止则直接返回
  int step = (pos < 130) ? 7 : 3;  // 前 7°/次粗调，后 3°/次精调
  pos += step;
  if ((pos > down_max) || (digitalRead(KEY22Pin) == LOW)) {
    jxre_ticker.detach();                // 停止 ticker
    pos = down;                          // 重置
    if (digitalRead(KEY22Pin) == LOW) {  // 成功加热
      dzji_heat_success();
    } else {  // 【第二步】渐进压到极限仍没点燃 → 改用「甩」
      dzji_retry = 1;
      dzji_drop_fast(drop1);
    }
  } else {
    servo_write(pos);  // 按下后，下次再检测电平
  }
}

void dzji_drop_fast(int target_angle)  // 【第二步】甩：抬到复位角后一次拍到目标角
{
  if (dzji_stopped) return;  // 迟到回调保护
  servo_write(up);  // 先抬起，让按键自然回弹
  drop_ticker.once_ms_scheduled(650, [target_angle]() {  // 650ms 后甩下
    if (dzji_stopped) return;  // 迟到回调保护
    servo_write(target_angle);
    drop_ticker.once_ms_scheduled(600, [target_angle]() {  // 600ms 后第一次检测
      if (dzji_stopped) return;  // 迟到回调保护
      if (digitalRead(KEY22Pin) == LOW) {
        dzji_heat_success();
      } else {
        // 第一次没查到，再等 600ms 查第二次（红灯可能亮得慢）
        drop_ticker.once_ms_scheduled(600, [target_angle]() {  // 再等 600ms 第二次检测
          if (dzji_stopped) return;  // 迟到回调保护
          if (digitalRead(KEY22Pin) == LOW) {
            dzji_heat_success();
          } else if (target_angle == drop1) {  // 第 1 档没按到 → 再甩第 2 档
            dzji_retry = 2;
            dzji_drop_fast(drop2);
          } else {  // 渐进 + 两档甩都按不到 → 报错
            dzji_up(1);
            TX_yuyb(6);  // 加热失败
            OLED(4, 8000);
            tixk(1, 600, 600, 3, false);
          }
        });
      }
    });
  });
}


void dzji_up(int stop)  // 舵机抬起复位：0 完成，1 加热失败，2 用户中止并语音，3 安全兜底超时，4 水壶移开
{
  // 先记录抬起前的阶段（下面会 detach 定时器、复位标志），用于判定壶中水状态
  bool was_heat_only = (dzji_heat_only != 0);
  bool in_countdown = jiui_ticker.active() && safety_ticker.active() && cnt_total > 0;  // 放水倒计时中
  bool in_boil = jiui_ticker.active() && !safety_ticker.active() && stop != 3;          // 烧水监控中（放水已完成）；兜底超时(3)时 safety 已触发，需按实际放水算
  int dispensed = (in_countdown || stop == 3) ? (cnt_total - jishi) : (in_boil ? cnt_total : 0);  // 本次实际放水秒数
  // 本次阀门实际开启总时长（供烧水学习）：不用档位换算值；只加热/无操作不算
  if (cur_op.length() > 0 && water_start_ms != 0) {
    unsigned long wd = (millis() - water_start_ms) / 1000UL;
    cur_water_sec = (uint16_t)(wd > (unsigned long)servo_cap_s() ? servo_cap_s() : wd);
    if (cur_water_sec < 1) cur_water_sec = 1;
  } else {
    cur_water_sec = 0;
  }

  dzji_stopped = true;     // 阻止迟到的甩检测回调（fire-and-forget 保护）
  servo_write(up);      // 舵机立即回 0°（放最前面，日志写入不能阻塞舵机动作）
  safety_ticker.detach();  // 取消兜底计时（舵机已抬起）
  if (stop == 2) {
    log_complete("用户停止");
  } else if (stop == 1) {
    log_complete("加热失败");
  } else if (stop == 3) {
    log_complete("安全兜底超时抬起");  // 总接水秒数+10 秒硬上限触发
  } else if (stop == 4) {
    log_complete("水壶已移开");
  } else {
    if (digitalRead(KEY22Pin) == HIGH) {
      log_complete("完成");
    }
  }
  pos = down;              // 重置舵机角度
  dzji_heat_only = 0;      // 复位只加热标志
  jishi = 0;               // 清零计时器
  cnt_total = 0;
  jxre_ticker.detach();
  drop_ticker.detach();
  dzji_ticker.detach();
  tixk_ticker.detach();
  jiui_ticker.detach();  // 停止 ticker
  OLED(2, 800);
  // 壶中水状态：0 无水 / 1 可能有水 / 2 确定有水。只有拿出水壶才清零；停止时按实际放水时间判定
  if (stop == 4) {
    yzuv = 0;
    boiled = false;
  } else if (was_heat_only) {
    // 只加热：不改变水状态
  } else if (stop == 0 || in_boil) {
    yzuv = 2;  // 正常完成 / 烧水途中停止：水已放满，确定有水
  } else if (dispensed >= WATER_MAYBE_SEC) {
    yzuv = 1;  // 放水途中停止且已放 ≥ 10 秒：可能有水
  }
  // dispensed < 10 秒：状态不变

  if (stop == 0) {
    // 加热已确认（标志）或当前红灯亮着 → 启动 jiui2 监控
    // 标志来自 dzji_pos/dzji_drop_fast 的检测，避免二次读取误判
    if (dzji_heating_ok || digitalRead(KEY22Pin) == LOW)
    {
      jishi = 0;                                // 清零计时器
      jiui_ticker.attach_ms_scheduled(1000, jiui2);  // 每隔一秒钟调用函数一次
    }
    dzji_heating_ok = false;  // 用完复位
  } else {
    if (stop == 2 || stop == 3) {
      // 语音停止（兜底超时也播报，让用户知道设备自己抬起了）
      TX_yuyb(1);  // 已停止
    }
  }
}

// 所有"开始接水/烧水/只加热"的入口（物理键、语音、网页、云端、定时）统一走这里
unsigned long boot_ready_at = 0;  // setup 结束（loop 首帧）时刻：雷达忽略窗口从这里算，避免 setup 阻塞 45 秒后窗口早已过期
unsigned long confirm_start = 0; int confirm_lv = 0, confirm_heat = -1;  // "可能有水"的二次确认窗口（记起始时刻，比较已过时长）

int request_op(int level, int heat, bool confirmed)  // 返回 0=已开始，1=被拒绝（确定有水/无水壶），2=已提示、等待 10 秒内再次确认
{
  level = constrain(level, 1, 10);  // 统一钳位：任何入口都不可能越界到 0 或 11 档
  if (yzuv == 1 && heat != 2 && !confirmed) {
    if (!(confirm_heat == heat && confirm_lv == level && millis() - confirm_start < 10000UL)) {
      confirm_lv = level; confirm_heat = heat; confirm_start = millis();
      OLED(7, 3000);            // 第一期：OLED 亮"水壶有水"图标 3 秒
      tixk(0, 120, 400, 3, false);  // + 三短声（第二期补语音）
      log_event("壶中可能有水，等待确认");
      return 2;
    }
    confirm_heat = -1;  // 10 秒内第二次同样操作 → 视为确认
    confirmed = true;   // 关键：把这次执行当作用户已确认，否则 dzji_down 仍会拒绝
  }
  if ((yzuv == 2 && heat != 2) || digitalRead(KEY12Pin) == HIGH) {
    if (op_busy()) {  // 正在跑的操作：只提示，绝不进 dzji_down（它会把 cur_op 清空，导致这次烧水记录丢失）
      OLED(7, 2000);
      if (voice_ticker.active()) TX_yuyb(4);
      else voice_ticker.once_ms_scheduled(1500, []() { TX_yuyb(4); });
    } else {
      dzji_down(level, heat);  // 空闲时走原路径（图标 + 语音）
    }
    return 1;
  }
  if (op_busy()) dzji_up(2);
  dzji_confirm = confirmed;
  return dzji_down(level, heat) == 0 ? 0 : 1;
}

void jiui2()  // 烧水监控：从加热灯亮起算总时长（含放水段），灯灭=烧开
{
  if (heat_start_ms == 0) heat_start_ms = millis();  // 灯已亮但本次没记到起点（如只接水时灯本来就亮）：从现在算，绝不用上一次的起点
  uint32_t elapsed = (millis() - heat_start_ms) / 1000UL;
  uint16_t wsec = est_water_sec();
  uint16_t est = log_boil_estimate(wsec, (uint8_t)dzji_retry);

  // 烧水倒计时：第一行中文提示 + 下方大数字（logisoso32，居中不出界）
  int display_sec;
  const char *label;
  if (est > 0 && elapsed < est) {
    display_sec = (int)(est - elapsed);
    label = "烧水中";
  } else if (est > 0) {
    display_sec = (int)elapsed;
    label = "已超时";
  } else {
    display_sec = (int)elapsed;
    label = "烧水中";
  }
  clock_on_screen = false;  // 烧水监控画面取代了时钟
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_wqy16_t_gb2312a);
  u8g2.drawUTF8(24, 14, label);
  u8g2.setFont(u8g2_font_logisoso32_tn);
  String secStr = String(display_sec);
  int tw = u8g2.getStrWidth(secStr.c_str());
  u8g2.setCursor(max(0, (128 - tw) / 2), 58);
  u8g2.print(secStr);
  u8g2.sendBuffer();

  if (digitalRead(KEY22Pin) == HIGH) {
    // 检测到高电平，完成烧水
    yzuv = 2;  // 水烧好了：确定有水
    boiled = true;
    uint16_t boil_sec = (uint16_t)(elapsed > 3600UL ? 3600UL : elapsed);
    if (cur_op != "只加热") log_boil_complete(cur_water_sec, boil_sec, (uint8_t)cnt_level, (uint8_t)dzji_retry);  // 只加热没有放水，不参与学习
    log_complete("烧水完成，烧水" + String(boil_sec) + "秒（系数" + String(log_boil_avg() / 10.0, 1) + "）");
    jiui_ticker.detach();                 // 停止计时器
    tixk(10 * 60, 600, 2 * 1000, 3 + 1, false);  // 长提醒，10分钟后提醒3次
    OLED(3, 3500);                        // 显示烧水完成的图示
    voice_ticker.once_ms_scheduled(1800, []() {  //延迟播报（独立定时器：原来借 jxre_ticker，完成后 1.8 秒内网页误显示"按压中"）
      TX_yuyb(3);                               // 已完成烧水
    });
    return;  // 立即结束函数
  }
  if (elapsed > 900) {
    // 从灯亮起超过 15 分钟仍在加热：正常满壶（放水 36 秒 + 烧水约 600 秒）留足余量，超了就是异常
    log_complete("加热异常，持续" + String(elapsed) + "秒");
    jiui_ticker.detach();  // 停止计时器
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_wqy16_t_gb2312a);
    u8g2.drawUTF8(20, 20, "饮水机故障");
    u8g2.drawUTF8(20, 50, "持续在加热!");
    u8g2.sendBuffer();
    fault = 1;  // 供网页告警；加热灯熄灭后由 loop 清除
    fault_seq++;
    fault_alarm_at = millis();
    tixk(1, 200, 200, 20 + 1, true);  // 紧急高频提醒：绕过夜间/手动静音（loop 每 5 分钟重复直到灯灭）
  }
}

void night_check()  // 夜间静音：动作式，23:00 关一次、07:00 恢复一次
{
  if (!night_mode || !ntp_is_valid()) return;
  int h = ntp_hour();
  bool in_night = (h >= 23 || h < 7);

  if (in_night && !night_applied) {           // 进入夜间（含夜间重启后的首圈）
    if (!voice_muted) { voice_muted = true; voice_auto = true; }
    if (!beep_muted)  { beep_muted  = true; beep_auto  = true; }
    night_applied = true;
    log_event("夜间静音：自动关闭语音与蜂鸣");
  } else if (!in_night && night_applied) {     // 离开夜间
    if (voice_auto) { voice_muted = false; voice_auto = false; }
    if (beep_auto)  { beep_muted  = false; beep_auto  = false; }
    night_applied = false;
    log_event("夜间静音：自动恢复");
  }
}

void beep(int ms) {  // 普通提示音：受蜂鸣静音 / 夜间静音控制
  if (beep_muted) return;
  beep_raw(ms);
}

void beep_raw(int ms) {  // 不受任何静音控制的发声（仅故障报警用）
  beep_ticker.detach();            // 停止
  digitalWrite(beepPin, beepING);  // 声音开
  beep_ticker.once_ms_scheduled(ms, []() {
    digitalWrite(beepPin, !beepING);
  });
}

void tixk(int s, int ms, int intv, int num, bool force) {  // xx秒后开始提醒，时长xx毫秒，间隔xx毫秒，xx次停止；force=绕过静音（仅故障报警）
  tixk_cnt = 0;                                 // 独立计数，不与倒计时/加热计时串台
  tixk_ticker.once_scheduled(s, [ms, intv, num, force]() {  // xx秒后开始提醒
    tixk_ticker.attach_ms_scheduled(intv + ms, [ms, num, force]() {  // 间隔xx毫秒
      tixk_cnt++;
      if (tixk_cnt < num) {  // xx次停止。
        if (force) beep_raw(ms); else beep(ms);
      } else {
        //响铃之后
        tixk_ticker.detach();
          }
    });
  });
}

/*===========================================================================================================================
   void setup() {
   ======================================= */

void setup() {

  KEY_OneButton();
  pinMode(KEY22Pin, INPUT_PULLUP);
  pinMode(beepPin, OUTPUT);
  digitalWrite(beepPin, !beepING);  // 蜂鸣器.设为不发声
  myservo1.attach(servo1);          // 舵机引脚
  servo_write(down / 2);

  send_cmd[0] = 0xaa;
  send_cmd[1] = 0x55;
  send_cmd[2] = 0x00;
  send_cmd[3] = 0x00;
  send_cmd[4] = 0x00;
  send_cmd[5] = 0x55;
  send_cmd[6] = 0xaa;
  ESPserial.begin(9600);

  u8g2.setBusClock(400000);                  // I2C 400kHz：整屏刷新从 ~100ms 降到 ~25ms，减少主循环卡顿（SSD1306 支持；若花屏改回 100000）
  u8g2.begin();                           // 显示屏初始化
  u8g2.clearBuffer();                     // 清空显存
  u8g2.setFont(u8g2_font_logisoso62_tn);  // 显示档位
  u8g2.setCursor(47, 63);
  u8g2.println(8);  // 显示
  u8g2.sendBuffer();

  log_init();  // LittleFS 初始化 + 读取烧水历史（必须在首次 log_event 之前）

  // OTA设置并启动
  // 不再设置 WIFI_NONE_SLEEP：保持 ESP8266 默认的信标间隙休眠（与用户旧固件一致）。2026-12-09 实测：射频常开会让盒顶紧挨着的
  // RCWL-0515 雷达模块持续输出高电平（没人也"有人"），雷达失效。网页延迟略增可接受。
  WiFi.begin(ssid, password);
  unsigned long wifi_start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    u8g2.clearBuffer();  // 清空显存
    for (int j = 1; j <= 2; j += 1)
    // for循环，j的初始值为1，当初始值小于等于8时，j值增加
    {
      u8g2.drawXBMP(32, 0, 64, 64, manlogo2);  // 开屏LOGO
      u8g2.sendBuffer();
      delay(200);
      u8g2.drawXBMP(32, 0, 64, 64, manlogo1);
      u8g2.sendBuffer();
      delay(200);
    }
    if (millis() - wifi_start > 45000) break;  // 45秒超时，跳出后继续运行（仅失去 OTA 能力）
  }
  if (WiFi.status() == WL_CONNECTED) {
    ArduinoOTA.setHostname("Water Add");
    ArduinoOTA.setPassword(OTA_PASSWORD);
    ArduinoOTA.begin();
    ota_ready = true;
    log_event("WiFi已连接 " + String(ssid));
    TX_yuyb(9);  // 已连接WIFI,语音（只在实际连上时播；45 秒超时进热点模式时不说这句）
  }

  beep(100);
  delay(100);
  u8g2.clearBuffer();
  u8g2.sendBuffer();   // 清空显存
  servo_write(up);  // 舵机复位

  EEPROM.begin(16);
  yun_pct_heat = (EEPROM.read(0) == 1) ? 1 : 0;  // 云端百分比命令模式（0=只接水，1=接水+加热）
  cnt_style = (EEPROM.read(1) == 0) ? 0 : 1;     // 倒计时样式（0=同屏，1=分开；默认分开）
  night_mode = (EEPROM.read(2) == 1);             // 夜间静音
  schedule_hour = (int8_t)EEPROM.read(3);         // 定时烧水小时（-1=关闭）
  schedule_min = EEPROM.read(4);                  // 定时烧水分钟
  schedule_once = (EEPROM.read(9) == 1);          // 定时模式：true=仅一次
  // mute_all 不存 EEPROM：运行时控制变量，重启后默认关闭

  // 舵机角度（EEPROM 5=down，6=down_max；有效范围校验，无效保持默认）
  int eep_down = EEPROM.read(5);
  int eep_max = EEPROM.read(6);
  if (eep_down >= 30 && eep_down <= 180) down = eep_down;
  if (eep_max >= 50 && eep_max <= 180 && eep_max > down) down_max = eep_max;
  drop1 = down_max - 3;  // 甩角度重新推导
  drop2 = down_max + 3;

  // 按键默认档位（EEPROM 7=低档，8=高档）
  int eep_didh = EEPROM.read(7);
  int eep_gcdh = EEPROM.read(8);
  if (eep_didh >= 1 && eep_didh <= 10) uvww_didh = eep_didh;
  if (eep_gcdh >= 1 && eep_gcdh <= 10 && eep_gcdh > uvww_didh) uvww_gcdh = eep_gcdh;

  // 「默认档位」（EEPROM 11，1~10，默认 8；无效值保持默认）
  int eep_default = EEPROM.read(11);
  if (eep_default >= 1 && eep_default <= 10) default_level = eep_default;

  // 总放水时间（EEPROM 10=uvww_max，10~120秒）
  int eep_maxwater = EEPROM.read(10);
  if (eep_maxwater >= 10 && eep_maxwater <= 120) uvww_max = eep_maxwater;

  ntp_setup();   // NTP 时间同步（异步，不阻塞启动）

  web_setup();   // 启动网页控制服务
  mqtt_setup();  // 巴法云 MQTT（异步连接，不阻塞启动）
  boot_ready_at = millis();  // 到这里才算出厂启动完成，雷达忽略窗口从这一刻算
}

void loop() {
  KEY2.tick();
  KEY1.tick();
  KEY12.tick();
  KEY13.tick();
  radar_raw = digitalRead(13);  // 雷达原始电平（调试卡显示用）
  radar_diag_tick();            // 雷达持续时长诊断（v4.9.18 临时）：电平变化时记一条持续毫秒
  radar_sample_tick();          // 雷达原始波形采样（v4.9.20 临时）：每 100ms 采一次，跳变记一笔
  RX_su();              //串口接受
  wifi_retry_tick();  // 热点兜底模式下继续尝试连家里 WiFi（连上自动关热点）
  if (!ota_ready && WiFi.status() == WL_CONNECTED) {  // 开机 45 秒内没连上 WiFi 的补启动：连上后再开 OTA，否则永远只能 USB 烧录
    ArduinoOTA.setHostname("Water Add");
    ArduinoOTA.setPassword(OTA_PASSWORD);
    ArduinoOTA.begin();
    ota_ready = true;
    log_event("WiFi 已连上，OTA 服务补启动");
  }
  ArduinoOTA.handle();  // OTA升级
  web_loop();    // 处理网页请求
  mqtt_loop();   // 巴法云 MQTT 维护（重连/心跳/状态回显）
  ntp_loop();    // NTP 时间同步维护（15 分钟校准）
  night_check();  // 夜间静音：动作式检查（开销可忽略）

  // 定时烧水检查（每圈检查，只在精确匹配时触发一次）；确定有水由 dzji_down 拦截，可能有水无人确认 → 跳过
  if (schedule_hour >= 0 && ntp_is_valid() && !work_busy() && yzuv != 2) {
    if (ntp_hour() == schedule_hour && ntp_minute() == schedule_min) {
      int today = ntp_epoch() / 86400;  // 今天是第几天（防止同一分钟重复触发）
      if (today != schedule_last_day) {
        schedule_last_day = today;
        if (yzuv == 1) {
          log_event("定时烧水跳过：壶中可能有水");
          OLED(7, 3000);
        } else {
          int rq = request_op(default_level, 1, false);  // 用「默认档位」，不再固定 8 档
          if (rq == 0) {
            cur_op_note = "（定时烧水）";  // 真正开始后才挂备注：被拒绝时不会残留到下一次手动操作的日志里
            if (schedule_once) {  // 仅一次：执行成功后才关闭（被拒绝时保留，明天还能试）
              schedule_hour = -1;
              eep_save(3, 255);
            }
          }
        }
      }
    }
  }

  // 第二道保险（独立于 Ticker，loop 每圈检查）：舵机离开 0° 不得超过 总接水秒数+10 秒，无论如何都要抬起
  if (servo_now != up && millis() - servo_down_since > (unsigned long)servo_cap_s() * 1000UL) {
    log_event("舵机离开0°超时，第二道保险抬起");
    if (cur_op.length() > 0) dzji_up(3);
    else { servo_write(up); dzji_stopped = true; }
  }
  // 持续加热故障：加热灯熄灭即解除（网页吸顶条随之恢复）；未解除则每 5 分钟重复紧急蜂鸣 + 重绘故障画面
  if (fault == 1) {
    if (digitalRead(KEY22Pin) == HIGH) {
      fault = 0;
      log_event("持续加热故障解除：加热灯已熄灭");
    } else if (millis() - fault_alarm_at > 300000UL) {
      fault_alarm_at = millis();
      fault_seq++;
      u8g2.clearBuffer();
      u8g2.setFont(u8g2_font_wqy16_t_gb2312a);
      u8g2.drawUTF8(20, 20, "饮水机故障");
      u8g2.drawUTF8(20, 50, "持续在加热!");
      u8g2.sendBuffer();
      tixk(1, 200, 200, 20 + 1, true);
    }
  }
}
