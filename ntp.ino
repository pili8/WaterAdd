// =====================================================================
//  NTP 网络时间同步（v4.5.0）
//
//  启动时连 WiFi 后从 NTP 服务器获取标准时间，之后每 15 分钟
//  自动校准一次。WiFi 断开时内部时钟继续走（每天偏 1~2 秒）。
//
//  对外提供：
//    ntp_setup()     — setup() 末尾调用（异步获取首次时间）
//    ntp_loop()      — loop() 中调用（定期校准）
//    ntp_hour()      — 当前小时（0~23）
//    ntp_minute()    — 当前分钟（0~59）
//    ntp_time_str()  — "HH:MM" 字符串
//    ntp_is_valid()  — 是否已获取到有效时间
// =====================================================================
#include <WiFiUdp.h>

WiFiUDP ntp_udp;
unsigned long ntp_last_sync = 0;
unsigned long ntp_boot_offset = 0;   // NTP 时间 - millis() 偏移
bool ntp_valid = false;
const int NTP_SYNC_INTERVAL = 900000;  // 15 分钟（毫秒）

const char *ntp_server = "ntp1.aliyun.com";
const int ntp_timezone = 8;  // 北京时间 UTC+8

void ntp_setup() {
  ntp_udp.begin(8888);
  ntp_request();
}

void ntp_loop() {
  // NTP 有效时 15 分钟校准一次；无效时 60 秒重试（防 DNS 频繁阻塞）
  unsigned long interval = ntp_valid ? NTP_SYNC_INTERVAL : 60000;
  if (millis() - ntp_last_sync > interval) {
    ntp_request();
  }
  ntp_response();
}

void ntp_request() {
  if (WiFi.status() != WL_CONNECTED) return;

  static IPAddress timeServer; static bool ntp_resolved = false; static unsigned long resolve_at = 0;
  // 首次解析；之后每小时刷新一次（服务器换 IP 也能跟上）。3 秒超时：外网断时不至于每分钟卡 10 秒
  if (!ntp_resolved || millis() - resolve_at > 3600000UL) {
    IPAddress ip;
    if (WiFi.hostByName(ntp_server, ip, 3000)) {
      if (ip[0] != 0) { timeServer = ip; ntp_resolved = true; }
      resolve_at = millis();
    } else if (!ntp_resolved) return;  // 从没解析成功过：这次先不发；已有缓存则继续用旧地址
  }
  if (!ntp_resolved) return;

  // 发送 NTP 请求（48 字节，前 12 字节有值，其余清零）
  uint8_t packet[48] = {0};
  packet[0] = 0b11100011;  // LI, Version, Mode
  packet[1] = 0;           // Stratum
  packet[2] = 6;           // Polling Interval
  packet[3] = 0xEC;        // Peer Clock Precision

  ntp_udp.beginPacket(timeServer, 123);
  ntp_udp.write(packet, 48);
  ntp_udp.endPacket();
}

void ntp_response() {
  if (ntp_udp.parsePacket() == 0) return;

  uint8_t packet[48];
  ntp_udp.read(packet, 48);

  // 位移时间戳在第 40~43 字节（1900 年起的秒数）
  unsigned long high = word(packet[40], packet[41]);
  unsigned long low = word(packet[42], packet[43]);
  unsigned long secs_since_1900 = high << 16 | low;

  if (secs_since_1900 == 0) return;

  // 转换为 1970 年起的秒数，再加时区偏移
  unsigned long epoch = secs_since_1900 - 2208988800UL;
  epoch += ntp_timezone * 3600;

  // 记录偏移：当前 NTP 时间 - millis()
  ntp_boot_offset = epoch - millis() / 1000;
  ntp_valid = true;
  ntp_last_sync = millis();
}

unsigned long ntp_epoch() {
  if (!ntp_valid) return 0;
  return ntp_boot_offset + millis() / 1000;
}

int ntp_hour() {
  if (!ntp_valid) return -1;
  return (ntp_epoch() % 86400UL) / 3600;
}

int ntp_second() {  // 秒（仅雷达持续时长诊断用，正式记录不带秒）
  if (!ntp_valid) return -1;
  return ntp_epoch() % 60;
}

int ntp_minute() {
  if (!ntp_valid) return -1;
  return (ntp_epoch() % 3600) / 60;
}

String ntp_time_str() {
  if (!ntp_valid) return "";
  int h = ntp_hour();
  int m = ntp_minute();
  String s = (h < 10 ? "0" : "") + String(h) + ":" + (m < 10 ? "0" : "") + String(m);
  return s;
}

bool ntp_is_valid() {
  return ntp_valid;
}

#include <time.h>
static const char *const WD_STR[7] = {"日", "一", "二", "三", "四", "五", "六"};

String ntp_date_str() {  // "12-09 三"：记录标题用（方括号里的日期 + 单字星期，不写年份）
  if (!ntp_valid) return "--";
  time_t rawtime = ntp_epoch();
  struct tm *ti = gmtime(&rawtime);
  char buf[16];
  snprintf(buf, sizeof(buf), "%02d-%02d %s", ti->tm_mon + 1, ti->tm_mday, WD_STR[ti->tm_wday]);
  return String(buf);
}

String ntp_date_time_str() {  // "12-09 三 20:38"：使用日志标题
  if (!ntp_valid) return "--:--";
  time_t rawtime = ntp_epoch();
  struct tm *ti = gmtime(&rawtime);
  char buf[24];
  snprintf(buf, sizeof(buf), "%02d-%02d %s %02d:%02d", ti->tm_mon + 1, ti->tm_mday, WD_STR[ti->tm_wday], ti->tm_hour, ti->tm_min);
  return String(buf);
}
