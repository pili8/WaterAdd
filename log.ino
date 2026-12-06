// =====================================================================
//  使用日志 + 烧水平均（v4.5.0，LittleFS 持久化）
//
//  存两个文件：
//    /boil.dat  — 最近 100 次烧水秒数（uint16_t × 100 = 200 字节）
//    /log.txt   — 最近 500 条使用记录（纯文本，网页展示用）
//
//  事件类型：WiFi连接 / 放水 / 烧水完成 / 加热失败 / 水壶事件
//  只有"烧水完成"的耗时参与平均值计算。
// =====================================================================
#include <LittleFS.h>

#define BOIL_MAX 100
#define LOG_MAX_LINES 500

uint16_t boil_history[BOIL_MAX];
uint8_t boil_count = 0;
uint16_t boil_avg_sec = 0;

bool fs_ready = false;

// ===== 初始化 =====
void log_init() {
  fs_ready = LittleFS.begin();
  if (!fs_ready) {
    // 首次使用需要格式化
    fs_ready = LittleFS.format() && LittleFS.begin();
  }
  if (!fs_ready) return;

  // 读取烧水历史
  File f = LittleFS.open("/boil.dat", "r");
  if (f) {
    boil_count = min((int)(f.size() / 2), BOIL_MAX);
    f.read((uint8_t *)boil_history, boil_count * 2);
    f.close();
  }
  log_update_avg();
}

// ===== 烧水平均 =====
void log_update_avg() {
  if (boil_count == 0) { boil_avg_sec = 0; return; }
  uint32_t sum = 0;
  for (uint8_t i = 0; i < boil_count; i++) sum += boil_history[i];
  boil_avg_sec = sum / boil_count;
}

void log_boil_complete(uint16_t seconds) {
  if (seconds < 10 || seconds > 1200) return;  // 排除异常值（<10秒或>20分钟）
  if (boil_count < BOIL_MAX) {
    boil_history[boil_count++] = seconds;
  } else {
    memmove(boil_history, boil_history + 1, (BOIL_MAX - 1) * 2);
    boil_history[BOIL_MAX - 1] = seconds;
  }
  log_update_avg();

  if (!fs_ready) return;
  File f = LittleFS.open("/boil.dat", "w");
  if (f) {
    f.write((uint8_t *)boil_history, boil_count * 2);
    f.close();
  }
}

uint16_t log_boil_avg() {
  return boil_avg_sec;
}

uint8_t log_boil_count() {
  return boil_count;
}

// ===== 使用日志（文本格式，网页展示） =====
// 格式：[HH:MM] 事件描述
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

    // 检查文件大小，超过约 25KB 时截断保留后半段
    File f2 = LittleFS.open("/log.txt", "r");
    if (f2 && f2.size() > 25600) {
      // 读取后半段
      f2.seek(f2.size() - 12800);
      String tail = f2.readString();
      f2.close();
      // 重写文件
      File f3 = LittleFS.open("/log.txt", "w");
      if (f3) {
        f3.print(tail);
        f3.close();
      }
    }
    if (f2) f2.close();
  }
}

// ===== 读取日志（网页接口用） =====
String log_read() {
  if (!fs_ready) return "文件系统未就绪";
  File f = LittleFS.open("/log.txt", "r");
  if (!f) return "暂无记录";
  // 只读最近 4KB（网页不需要全部）
  if (f.size() > 4096) {
    f.seek(f.size() - 4096);
  }
  String s = f.readString();
  f.close();
  return s;
}
