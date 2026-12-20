

unsigned long last_kettle_event = 0;  // 上次水壶事件时间戳，用于 KEY12 抖动保护

// ---------- 屏幕点亮规则（短按 / 雷达共用，2026-12-11 定稿）----------
// · 到就亮：屏幕灭着时来了触发（短按或雷达）→ 点亮；人在附近活动 → 只续命不重绘（不闪）
// · 时钟 15 秒；壶里有烧开过的水 → 每次点亮先显示喝水图标 5 秒，再显示时钟（图标不续命）
// · 防烧屏：一次连续点亮满 60 秒强制熄灭；之后要雷达安静 ≥30 秒（人真的走了）才会再亮。正常超时熄灭不受此限
// · 雷达触发 = 模块高电平持续 0.8s 的上升沿；人在动时每 2~3 秒一次，所以"灭"必然意味着 ≥15 秒没人动
const unsigned long CLOCK_SEC = 15, ICON_SEC = 5, SCREEN_MAX_MS = 60000UL, QUIET_AFTER_CAP_MS = 30000UL;
unsigned long icon_start = 0;         // 图标阶段起始时刻
bool icon_active = false;             // 是否处于图标阶段（到点自然失效，不依赖截止时刻）
bool screen_capped = false;           // 因连续亮满上限被强制熄灭，等待安静期
unsigned long screen_lit_since = 0;   // 本次点亮开始时刻（跨"图标→时钟"连续计算）
unsigned long last_radar_ms = 0;      // 最近雷达触发时刻
unsigned long radar_gap_ms = 0;       // 本次触发距上一次触发的间隔（安静期判断用：人在旁边时它一直很小）
// bool clock_on_screen 声明在 WaterAdd.ino（拼接顺序：主文件在前，KEY.ino 的变量对主文件不可见）

void screenOff() {
  OLED_ticker.detach();  // 清掉可能残留的灭屏/切图定时器，防止它到点误杀下一次点亮
  clock_on_screen = false;
  u8g2.clearBuffer();
  u8g2.sendBuffer();
}

void showClock() {  // 时钟阶段：灭着→画；亮着→续命；续命时若已连续亮满上限→强制熄灭
  if (op_busy()) return;  // 操作进行中屏幕归倒计时/烧水画面，时钟不参与（防止迟到的切图回调把时钟画到倒计时上）
  if (!clock_on_screen) {
    screen_capped = false;
    // 屏幕没亮 → 画时钟
    u8g2.clearBuffer();
    if (yzuv == 2) {   // 确定有水：烧开过显示"水已烧好"，冷水显示"壶中有水"
      u8g2.setFont(u8g2_font_wqy16_t_gb2312a);
      u8g2.drawUTF8(24, 14, boiled ? "水已烧好" : "壶中有水");
    }
    u8g2.setFont(u8g2_font_logisoso32_tn);
    String ts = ntp_is_valid() ? ntp_time_str() : String("--:--");  // 没对时也点亮，别让雷达/短按的反馈消失
    int tw = u8g2.getStrWidth(ts.c_str());
    u8g2.setCursor(max(0, (128 - tw) / 2), 58);
    u8g2.print(ts);
    u8g2.sendBuffer();
    clock_on_screen = true;
    screen_lit_since = millis();
  } else if (millis() - screen_lit_since >= SCREEN_MAX_MS) {
    screen_capped = true;  // 连续亮满 60 秒：强制熄灭，等安静期
    screenOff();
    return;
  }
  // 续命：无论刚画还是已亮着，都重置 15 秒灭屏定时器
  OLED_ticker.detach();
  OLED_ticker.once_ms_scheduled(CLOCK_SEC * 1000, []() {  // 15 秒后灭屏：只在操作进行中才保留画面
    if (!op_busy()) screenOff();
    else { clock_on_screen = false; }
  });
}

void lightScreen(bool from_radar) {  // 短按 / 雷达的统一入口
  if (icon_active && millis() - icon_start < (unsigned long)ICON_SEC * 1000UL) {  // 图标阶段：雷达不续命（5 秒后自然切时钟）；短按 = 立即切到时钟看时间
    if (from_radar) return;
    unsigned long s = screen_lit_since;
    clock_on_screen = false;
    showClock();
    screen_lit_since = s;
    return;
  }
  // 强制熄灭后：要雷达安静满 30 秒（人走了）才再亮。原来算的是"距灭屏 30 秒"，人一直在旁边也会每 90 秒重新点亮一次
  if (from_radar && screen_capped && radar_gap_ms < QUIET_AFTER_CAP_MS) return;
  if (yzuv == 2 && boiled && !clock_on_screen) {
    // 新的一次点亮 + 有烧开过的水 → 先喝水图标 5 秒，再时钟（同一次点亮，连续计时）
    screen_capped = false;
    icon_start = millis(); icon_active = true;
    OLED(10, ICON_SEC * 1000);  // OLED() 内部会清 clock_on_screen 并排一个 5 秒清屏，下面把它改成"切时钟"
    clock_on_screen = true;
    screen_lit_since = millis();
    OLED_ticker.once_ms_scheduled(ICON_SEC * 1000, []() {
      if (op_busy()) return;  // 图标期间启动了接水/烧水：屏幕归操作画面，不再切时钟
      unsigned long s = screen_lit_since;
      clock_on_screen = false;  // 让 showClock 重画时钟
      showClock();
      screen_lit_since = s;  // 保留本次点亮的起点（连续亮上限跨图标/时钟计算）
    });
    return;
  }
  showClock();
}

//=========================按键1=========================================

void attachKEY1() {  //短按：操作中→停止并播报；提醒响铃中→只静音提醒；空闲→显示时钟（不受冷却限制）
  short_press();
  beep(100);  //蜂鸣器
  //  int currentAngle = myservo1.read();  // 读取舵机当前角度
  //   if (currentAngle != up) {  // 如果舵机当前角度不是复位角度，说明舵机正在工作
  //     dzji_up(2);  //舵机抬起复位，0中途停止，1,完成烧水，2中止并语音
  //       send_cmd[2] = 0x01;  // 编号  语音：已停止
  //   ESPserial.write(send_cmd, 7);
  //   } else {  // 如果舵机当前角度是复位角度，说明舵机没有工作
  //     //童锁
  //   }
}

void attachDoubleClickKEY1() {  //双击
  beep(200);
  request_op(uvww_didh, 0, false);  //低档放水，不加热（可能有水时第一次只提示）
}


void attachLongPressStartKEY1() {  //长按开始：触发一次低档接水+加热
  beep(400);
  request_op(uvww_didh, 1, false);  //低档放水，加热
}

void attachDuringLongPressKEY1() {  //长按保持：蜂鸣反馈（动作已在开始时触发，不再重复）
  beep(400);
}
//=========================按键2=========================================

void attachKEY2() {  //短按：操作中→停止并播报；提醒响铃中→只静音提醒；空闲→显示时钟（不受冷却限制）
  short_press();
  beep(100);  //蜂鸣器
}

void attachDoubleClickKEY2() {  //双击
  beep(200);
  request_op(uvww_gcdh, 0, false);  //高档放水，不加热
}

void attachLongPressStartKEY2() {  //长按开始：触发一次高档接水+加热
  beep(400);
  request_op(uvww_gcdh, 1, false);
}

void attachDuringLongPressKEY2() {  //长按保持：蜂鸣反馈
  beep(400);
}

//=========================按键KEY12，烧水壶=========================================
// 水壶提示音：拿起一声、放下两声，便于听感区分；都受蜂鸣静音/夜间静音控制（走 beep_raw 前先查 beep_muted）
void kettle_beep(bool placed) {
  if (beep_muted) return;
  beep_raw(80);
  if (placed) kbeep_ticker.once_ms_scheduled(220, []() { if (!beep_muted) beep_raw(80); });
}

//长按开始，水壶放下
void attachLongPressStart12() {
  bool is_bounce = (millis() - last_kettle_event < 1000);  // 1 秒内重复触发才算抖动（开关本身抖动已由 800ms 去抖过滤；原来 3 秒会把"拿起后马上放回"的提示音吞掉）
  last_kettle_event = millis();
  if (!is_bounce) {
    kettle_beep(true);  // 放下：两声
  }
  OLED(5, 1000);  //显示(停留xx毫秒)，1计时，2取消，3提醒，4图示，5,烧水壶,6加热
}

//长按结束，水壶拿出
void attachLongPressStop12() {
  bool is_bounce = (millis() - last_kettle_event < 1000);
  last_kettle_event = millis();
  dzji_up(4);  // 水壶移开：舵机抬起复位，清壶中水状态（状态同步必须执行）
  if (!is_bounce) {
    kettle_beep(false);  // 拿起：一声
  }
}


//=========================按键KEY13，雷达（LD1030，高有效，长按开始）=========================================
// 硬件：海凌科 LD1030（10.525GHz X 波段多普勒），V→VIN 5V、G→GND、O→GPIO13；有人移动时 O 输出 3.3V 高电平。
// OneButton 默认 pressTicks=800ms：高电平持续 0.8 秒才算一次触发；人在面前持续移动时电平保持高、不会重复触发，离开再回来才会。
// LD1030 上电稳定时间 10~20 秒（规格书 Tw），比 RCWL-0515 长 → 启动完成后 25 秒内忽略模块上电脉冲。
void attachLongPressStart13() {
  if (millis() - boot_ready_at < 25000UL) return;  // 开机 25 秒内忽略：LD1030 上电要 10~20 秒才稳定，这段电平不可信
  if (op_busy()) return;         // 操作进行中，雷达不干扰（完成提醒响铃中仍可亮屏看时钟）
  radar_gap_ms = last_radar_ms ? millis() - last_radar_ms : QUIET_AFTER_CAP_MS;  // 先算间隔再更新时刻；开机后首次触发视为已安静
  last_radar_ms = millis();
  radar_edges++;
  radar_log();           // 有人经过 → 记一笔（独立模块：60 秒门限、NTP 无效不记）
  lightScreen(true);     // 灭着→亮（有烧开的水先图标 5 秒）；亮着→续命；强制熄灭后需安静 30 秒
}

//长按结束
void attachLongPressStop13() {
}

void KEY_OneButton() {
  KEY12.setDebounceTicks(800);  // 接近开关电平消抖，滤掉绝大多数抖动
  KEY12.setPressTicks(500);     // 长按阈值，水壶场景无单击/双击，可以小一点
  // KEY13（雷达）保持 OneButton 默认阈值（去抖 50ms / 长按 800ms）——与旧版一致，实测可靠

  KEY1.attachClick(attachKEY1);
  KEY1.attachDoubleClick(attachDoubleClickKEY1);
  KEY1.attachLongPressStart(attachLongPressStartKEY1);
  KEY1.attachDuringLongPress(attachDuringLongPressKEY1);
  KEY2.attachClick(attachKEY2);
  KEY2.attachDoubleClick(attachDoubleClickKEY2);
  KEY2.attachLongPressStart(attachLongPressStartKEY2);
  KEY2.attachDuringLongPress(attachDuringLongPressKEY2);

  KEY12.attachLongPressStart(attachLongPressStart12);
  KEY12.attachLongPressStop(attachLongPressStop12);
  KEY13.attachLongPressStart(attachLongPressStart13);
  KEY13.attachLongPressStop(attachLongPressStop13);
}




void draw_cnt_frame(int remain)  // 倒计时帧：同屏=操作名+百分比+倒数；分开=纯大数字
{
  clock_on_screen = false;  // 倒计时取代了时钟
  u8g2.clearBuffer();
  if (cnt_style == 0) {
    // 同屏：第一行"放水 80%"或"烧水 80%"（wqy16 居中）+ 下方倒计时数字（logisoso32 居中）
    u8g2.setFont(u8g2_font_wqy16_t_gb2312a);
    String hdr = String(cnt_mode == 1 ? "烧水 " : "放水 ") + String(cnt_level) + "0%";
    int hw = u8g2.getUTF8Width(hdr.c_str());
    u8g2.drawUTF8(max(0, (128 - hw) / 2), 12, hdr.c_str());
    u8g2.setFont(u8g2_font_logisoso32_tn);
    String secStr = String(remain);
    int tw = u8g2.getStrWidth(secStr.c_str());
    u8g2.setCursor(max(0, (128 - tw) / 2), 58);
    u8g2.print(secStr);
  } else {
    // 分开：纯大数字（logisoso62）
    u8g2.setFont(u8g2_font_logisoso62_tn);
    u8g2.setCursor(30, 63);
    u8g2.println(remain);
  }
  u8g2.sendBuffer();
}

void cnt_start(int level, int total, bool show_pct)  // 开始接水倒计时
{
  cnt_level = level;
  cnt_total = total;
  jishi = total;
  if (!show_pct || cnt_style == 0) {
    // 同屏模式（表头自带百分比）或已显示过百分比：直接画倒计时帧
    draw_cnt_frame(total);
  } else {
    // 分开模式且未显示过百分比：先大字显示档位约 1 秒
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_inr49_mf);
    u8g2.setCursor(0, 63);
    u8g2.println(String(level) + "0%");
    u8g2.sendBuffer();
  }
  jiui_ticker.attach_ms_scheduled(1000, jiui);
}

void jiui()  // 放水倒计时：每秒减一并刷新；到 0 的抬起由 dzji_ticker 独立保证
{
  if (jishi > 0) jishi--;
  draw_cnt_frame(jishi);
}

void OLED(int OLED_do, int ms)  // 显示模式，停留时长xx毫秒，0表示一直显示（放水倒计时改用 cnt_start）
{
  OLED_ticker.detach();
  clock_on_screen = false;  // 显式显示取代了时钟：允许下一次短按/雷达重新亮时钟（原来只靠 10 秒定时器清零，被 detach 后会卡住）
  u8g2.clearBuffer();  // 清空显存
  switch (OLED_do) {   // 屏幕显示内容
      case 2:
        u8g2.drawXBMP(32, 0, 64, 64, logo_2);  // 【标志logo图案】显示图案64*64
        break;
      case 3:
        u8g2.drawXBMP(32, 0, 64, 64, heuv_3);  // 【提醒喝水】
        break;

      case 4:
        u8g2.drawXBMP(32, 0, 64, 64, uibd_4);  // 加热失败
        break;

      case 5:
        u8g2.drawXBMP(32, 0, 64, 64, uvhu_5);  // 【烧水壶图案】
        break;

      case 6:
        u8g2.drawXBMP(32, 0, 64, 64, jxre_6);  // 【加热图案】
        break;

      case 7:
        u8g2.drawXBMP(32, 0, 64, 64, yzuv_7);  // 水壶有水
        break;
      case 8:
        u8g2.drawXBMP(32, 0, 64, 64, gztz_8);  // 狗头图案
        break;
      case 9:
        u8g2.drawXBMP(32, 0, 64, 64, xnlm_9);  // 【笑脸图案】
        break;
      case 10:
        u8g2.drawXBMP(32, 0, 64, 64, kafw_10);  // 【咖啡图案】
        break;
  }
  u8g2.sendBuffer();  // 发送内容到屏幕
  if (ms != 0) {
    OLED_ticker.once_ms_scheduled(ms, []() {
      u8g2.clearBuffer();
      u8g2.sendBuffer();  // 清空显存
    });
  }
}

void TX_yuyb(int yuyb) {  // 串口发送，语音播报（受总静音和夜间静音控制，蜂鸣器不受影响）
  // 总静音：手动开关，优先级最高
  if (voice_muted) return;  // 语音模块静音（手动开关或夜间自动关闭）
  // TX_yuyb(1); //1已停止，2开始加热，3完成烧水，4无需加水，5放入水壶，6加热失败
  if (yuyb_on == 1)  // 开启语音播报
  {
    switch (yuyb) {
      case 1:
        send_cmd[2] = 0x01;
        break;

      case 2:
        send_cmd[2] = 0x02;
        break;

      case 3:
        send_cmd[2] = 0x03;
        break;

      case 4:
        send_cmd[2] = 0x04;
        break;

      case 5:
        send_cmd[2] = 0x05;
        break;

      case 6:
        send_cmd[2] = 0x06;
        break;

      case 7:
        send_cmd[2] = 0x07;
        break;

      case 8:
        send_cmd[2] = 0x08;
        break;
      case 9:
        send_cmd[2] = 0x09;
        break;
    }
    ESPserial.write(send_cmd, 7);  // 发送串口数据
  }
}

void RX_su() {  // 串口语音接收（逐字节对齐帧头：丢字节后可自愈重同步，根治偶发失效）
  while (ESPserial.available() >= 5) {
    if (ESPserial.peek() != (byte)0xaa) {
      ESPserial.read();  // 丢弃错位的杂字节，继续向后找帧头
      continue;
    }
    for (int i = 0; i <= 4; i++) {
      uart_cmd[i] = char(ESPserial.read());
    }
    if (uart_cmd[0] == 0xaa && uart_cmd[1] == 0x55 && uart_cmd[3] == 0x55 && uart_cmd[4] == 0xaa) {
      switch (uart_cmd[2]) {  // 0x01 cmd to get temp   AA 55 01 55 AA
        case 0x11:            // 语音唤醒：你好饮水机
          if (!op_busy()) OLED(8, 3000);      // 狗头图案（操作进行中不覆盖操作画面）
          break;
        case 0x00:  // 语音停止
          dzji_up(2);
          break;
        case 0x01:  // 开始自动烧水 → 「默认档位」接水+加热
          request_op(default_level, 1, false);
          break;
        case 0x02:  // 少烧一点水
          request_op(uvww_didh, 1, false);
          break;
        case 0x03:  // 多烧一点水
          request_op(uvww_gcdh, 1, false);
          break;
        case 0x20:           // 语音烧水百分比，
          request_op(10, 1, false);  // 水位1~10，是否加热01
          break;

        case 0x21:
          request_op(1, 1, false);
          break;

        case 0x22:
          request_op(2, 1, false);
          break;

        case 0x23:
          request_op(3, 1, false);
          break;

        case 0x24:
          request_op(4, 1, false);
          break;

        case 0x25:
          request_op(5, 1, false);
          break;

        case 0x26:
          request_op(6, 1, false);
          break;

        case 0x27:
          request_op(7, 1, false);
          break;

        case 0x28:
          request_op(8, 1, false);
          break;

        case 0x29:
          request_op(9, 1, false);
          break;

        case 0x31:          // 开始接水|开始自动放水|放水|冷水 → 「默认档位」只放水
          request_op(default_level, 0, false);
          break;

        case 0x32:          // 放一点水 → 低档只放水
          request_op(uvww_didh, 0, false);
          break;

        case 0x33:           // 放一壶水|一壶冷水
          request_op(10, 0, false);  // 水位1~10，是否加热01
          break;

        default:
          // 处理未知命令
          break;
      }
    }
    // 帧校验失败：这 5 字节作废，循环继续向后对齐（不再永久失步）
  }
}
