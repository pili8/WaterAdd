// =====================================================================
//  使用日志 + 烧水系数（v4.5.1，LittleFS 持久化）
//
//  存两个文件：
//    /boil.dat  — 最近 100 次烧水系数（uint16_t × 100 = 200 字节）
//    /log.txt   — 使用记录（纯文本，网页展示用）
//
//  烧水系数 = 烧水秒数 / 放水秒数
//  不同档位放水量不同 → 烧水时间不同 → 用系数统一换算
//  例：4档放水14秒烧水280秒 → 系数=20；8档放水29秒 → 预估580秒
// =====================================================================
#include <LittleFS.h>

#define BOIL_MAX 100
#define LOG_MAX_LINES 500

// 烧水系数（×10 存整数，如 200 = 烧水时间是放水时间的 20 倍）
uint16_t boil_ratio[BOIL_MAX];
uint8_t boil_count = 0;
uint16_t boil_avg_ratio = 0;

bool fs_ready = false;

// ===== 初始化 =====
void log_init() {
  fs_ready = LittleFS.begin();
  if (!fs_ready) {
    fs_ready = LittleFS.format() && LittleFS.begin();
  }
  if (!fs_ready) return;

  File f = LittleFS.open("/boil.dat", "r");
  if (f) {
    boil_count = min((int)(f.size() / 2), BOIL_MAX);
    f.read((uint8_t *)boil_ratio, boil_count * 2);
    f.close();
  }
  log_update_avg();
}

// ===== 烧水系数 =====
void log_update_avg() {
  if (boil_count == 0) { boil_avg_ratio = 0; return; }
  uint32_t sum = 0;
  for (uint8_t i = 0; i < boil_count; i++) sum += boil_ratio[i];
  boil_avg_ratio = sum / boil_count;
}

void log_boil_complete(uint16_t boil_sec, uint16_t dispense_sec) {
  if (boil_sec < 10 || boil_sec > 1200) return;   // 排除异常值
  if (dispense_sec < 1) dispense_sec = 1;          // 只加热模式：放水=1 避免除零

  uint16_t ratio_x10 = (uint16_t)((boil_sec * 10L) / dispense_sec);
  if (ratio_x10 < 5 || ratio_x10 > 500) return;    // 系数 0.5~50，排除异常

  if (boil_count < BOIL_MAX) {
    boil_ratio[boil_count++] = ratio_x10;
  } else {
    memmove(boil_ratio, boil_ratio + 1, (BOIL_MAX - 1) * 2);
    boil_ratio[BOIL_MAX - 1] = ratio_x10;
  }
  log_update_avg();

  if (!fs_ready) return;
  File f = LittleFS.open("/boil.dat", "w");
  if (f) {
    f.write((uint8_t *)boil_ratio, boil_count * 2);
    f.close();
  }
}

// 预估烧水时间：当前档位的放水秒数 × 平均系数
uint16_t log_boil_estimate(uint16_t dispense_sec) {
  if (boil_avg_ratio == 0 || dispense_sec < 1) return 0;
  return (uint16_t)((boil_avg_ratio * (uint32_t)dispense_sec) / 10);
}

// 网页显示用：返回平均系数（×10）
uint16_t log_boil_avg() {
  return boil_avg_ratio;
}

uint8_t log_boil_count() {
  return boil_count;
}

// ===== 使用日志 =====
void log_event(const String &text) {
  if (!fs_ready) return;

  String line = "";
  if (ntp_is_valid()) {
    line = "[" + ntp_date_time_str() + "] ";
  } else {
    line = "[--:--] ";
  }
  line += text;

  File f = LittleFS.open("/log.txt", "a");
  if (f) {
    f.println(line);
    f.close();
    if (f.size() > 25600) truncate_keep_half("/log.txt", 12800);  // 超过 25KB 截断保留后半段
  }
}

// 文本日志截断：流式复制后半段（256B 缓冲），避免一次性分配大内存
void truncate_keep_half(const char *path, size_t keep) {
  File f2 = LittleFS.open(path, "r");
  if (!f2) return;
  if (f2.size() > keep * 2) f2.seek(f2.size() - keep); else { f2.close(); return; }
  File f3 = LittleFS.open("/log.tmp", "w");
  if (f3) {
    uint8_t buf[256];
    while (f2.available()) {
      size_t n = f2.read(buf, sizeof(buf));
      if (n == 0) break;
      f3.write(buf, n);
    }
    f3.close();
  }
  f2.close();
  LittleFS.remove(path);
  LittleFS.rename("/log.tmp", path);
}

// ===== 雷达记录（独立模块）：每次有人经过追加一行 "[MM-DD 周X] HH:MM" 到 /radar.txt =====
// 规则：60 秒内重复触发只记一次；NTP 无效不记；操作进行中雷达本身已忽略；超 80KB 截断保留后半段（约 1 个月）。与 /log.txt、/boil.dat 完全独立。
unsigned long radar_last_ms = 0;

void radar_log() {
  if (!ntp_is_valid()) return;
  if (radar_last_ms != 0 && millis() - radar_last_ms < 60000UL) return;
  radar_last_ms = millis();
  if (!fs_ready) return;
  File f = LittleFS.open("/radar.txt", "a");
  if (!f) return;
  f.print("[" + ntp_date_str() + "] " + ntp_time_str() + "\n");
  f.close();
  if (f.size() > 81920) truncate_keep_half("/radar.txt", 40960);  // 约 1 个月（每行约 20B）
}

String radar_read() {  // 网页只统计近 7 天 / 最多几十天，最多读末尾 6KB
  if (!fs_ready) return "文件系统未就绪";
  File f = LittleFS.open("/radar.txt", "r");
  if (!f) return "暂无记录";
  if (f.size() > 6144) f.seek(f.size() - 6144);
  String s;
  s.reserve(f.available() + 1);
  while (f.available()) s += (char)f.read();
  f.close();
  return s;
}

void radar_clear() {
  if (fs_ready) LittleFS.remove("/radar.txt");
}

// ===== 读取日志 =====
String log_read() {
  if (!fs_ready) return "文件系统未就绪";
  File f = LittleFS.open("/log.txt", "r");
  if (!f) return "暂无记录";
  if (f.size() > 3072) {
    f.seek(f.size() - 3072);
  }
  String s;
  s.reserve(f.available() + 1);  // 按实际要读的字节数预分配（而非文件总大小），避免大日志挤爆堆
  while (f.available()) s += (char)f.read();
  f.close();
  return s;
}
