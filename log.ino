// =====================================================================
//  使用日志 + 烧水学习（v4.9.14）
//
//  存三个文件：
//    /boil2.dat — 原始烧水样本（每条 6 字节 × 最多 200 条）
//    /log.txt   — 使用记录（纯文本，网页展示用）
//    /radar.txt — 雷达记录
//
//  每条样本 = {放水秒, 烧水秒, 档位, 点火方式}
//    放水秒：阀门实际开启时长（dzji_down 开始动作 → dzji_up 抬起），不用档位换算值
//    烧水秒：加热灯亮 → 灯灭（含放水段：先压到加热键、灯亮后机器一直在加热）
//    点火方式：0=渐进，1=甩1，2=甩2（深压行程不同，固定开销不同）
//
//  估算分层（从细到粗，自动选最细可用的）：
//    1) 同水量实测中位数：最近 9 条里水量接近（±15%）的 ≥3 条
//    2) 两参数拟合：t = a + b·w（a=固定开销，含深压段额外出水；b=每秒水量的烧水时间）
//       样本 ≥20 条、水量跨度 ≥15 秒、a≥0、b>0 才启用；同点火方式优先，否则全体
//    3) 全局平均比：t = 平均比 × w
//  旧 /boil.dat（只存比值）不再读取，也不删除。
// =====================================================================
#include <LittleFS.h>

// 提前定义：Arduino 自动生成的函数原型会插在文件前部，BoilFit 必须先可见
struct BoilFit { bool ok; float a; float b; };
static bool boil_fit_group(int8_t m, BoilFit *out);

#define BOIL_MAX 200
#define BOIL_FILE "/boil2.dat"
#define BOIL_MAGIC 0x324C4F42UL  // "BOL2"（小端）
#define LOG_MAX_LINES 500

struct BoilRec {
  uint16_t w;   // 实际放水秒数
  uint16_t t;   // 实际烧水秒数（灯亮 → 灯灭）
  uint8_t lv;   // 档位（仅显示/排查用，计算按 w）
  uint8_t m;    // 点火方式：0=渐进，1=甩1，2=甩2
};

BoilRec boil_rec[BOIL_MAX];
uint16_t boil_count = 0;
uint16_t boil_avg_ratio = 0;                     // 全局平均比 ×10（网页旧字段兼容）
uint16_t boil_last_w = 0, boil_last_t = 0;       // 最近一次样本（网页显示）
uint8_t boil_last_lv = 0, boil_last_m = 0;
uint8_t boil_est_src_code = 0;                   // 最近一次估算依据：0=无 1=平均 2=拟合 3=同水量实测

BoilFit boil_fit[4];                             // 0=全体，1=渐进，2=甩1，3=甩2

bool fs_ready = false;

// ===== 初始化 =====
void log_init() {
  fs_ready = LittleFS.begin();
  if (!fs_ready) {
    fs_ready = LittleFS.format() && LittleFS.begin();
  }
  if (!fs_ready) return;

  File f = LittleFS.open(BOIL_FILE, "r");
  if (f) {
    uint32_t magic = 0;
    if (f.size() >= 4 && f.read((uint8_t *)&magic, 4) == 4 && magic == BOIL_MAGIC) {
      uint16_t n = (f.size() - 4) / sizeof(BoilRec);
      boil_count = (n > BOIL_MAX) ? BOIL_MAX : n;
      f.read((uint8_t *)boil_rec, boil_count * sizeof(BoilRec));
    }
    f.close();
  }
  log_update_avg();
  log_update_fit();
  if (boil_count > 0) {  // 重启后「最近一次」仍可显示
    boil_last_w = boil_rec[boil_count - 1].w;
    boil_last_t = boil_rec[boil_count - 1].t;
    boil_last_lv = boil_rec[boil_count - 1].lv;
    boil_last_m = boil_rec[boil_count - 1].m;
  }
}

// ===== 全局平均比（Σt / Σw，按水量加权，避免小样本噪声）=====
void log_update_avg() {
  if (boil_count == 0) { boil_avg_ratio = 0; return; }
  uint32_t sw = 0, st = 0;
  for (uint16_t i = 0; i < boil_count; i++) {
    sw += boil_rec[i].w;
    st += boil_rec[i].t;
  }
  if (sw == 0) { boil_avg_ratio = 0; return; }
  uint32_t r = (st * 10UL + sw / 2) / sw;
  if (r < 1) r = 1;
  if (r > 5000) r = 5000;
  boil_avg_ratio = (uint16_t)r;
}

// ===== 两参数最小二乘：t = a + b·w =====
// 保护：样本不足、水量跨度太小、a<0、b<=0 一律视为不可用（退回单参数）
static bool boil_fit_group(int8_t m, BoilFit *out) {
  out->ok = false;
  uint16_t n = 0, minw = 0xFFFF, maxw = 0;
  double sw = 0, st = 0, sww = 0, swt = 0;
  for (uint16_t i = 0; i < boil_count; i++) {
    if (m >= 0 && boil_rec[i].m != (uint8_t)m) continue;
    double w = boil_rec[i].w, t = boil_rec[i].t;
    n++;
    sw += w; st += t; sww += w * w; swt += w * t;
    if (boil_rec[i].w < minw) minw = boil_rec[i].w;
    if (boil_rec[i].w > maxw) maxw = boil_rec[i].w;
  }
  if (n < 20) return false;
  if ((uint16_t)(maxw - minw) < 15) return false;
  double den = (double)n * sww - sw * sw;
  if (den > -1e-6 && den < 1e-6) return false;
  double b = ((double)n * swt - sw * st) / den;
  double a = (st - b * sw) / (double)n;
  if (b <= 0 || a < 0) return false;  // 负截距：没有固定开销，两参数没有意义
  out->ok = true;
  out->a = (float)a;
  out->b = (float)b;
  return true;
}

void log_update_fit() {
  boil_fit_group(-1, &boil_fit[0]);
  boil_fit_group(0, &boil_fit[1]);
  boil_fit_group(1, &boil_fit[2]);
  boil_fit_group(2, &boil_fit[3]);
}

// ===== 记录一次烧开：原始两秒 + 档位 + 点火方式 =====
void log_boil_complete(uint16_t water_sec, uint16_t boil_sec, uint8_t level, uint8_t method) {
  if (water_sec < 1 || water_sec > 200) return;
  if (boil_sec < 10 || boil_sec > 3600) return;
  // 比值闸门 0.5~50：挡住“灯没亮就开烧 / 灯一直没灭”的异常样本
  uint32_t ratio_x10 = (uint32_t)boil_sec * 10UL / water_sec;
  if (ratio_x10 < 5 || ratio_x10 > 500) return;

  if (boil_count < BOIL_MAX) {
    boil_count++;
  } else {
    memmove(boil_rec, boil_rec + 1, (BOIL_MAX - 1) * sizeof(BoilRec));
  }
  BoilRec *r = &boil_rec[boil_count - 1];
  r->w = water_sec;
  r->t = boil_sec;
  r->lv = level;
  r->m = method;

  boil_last_w = water_sec;
  boil_last_t = boil_sec;
  boil_last_lv = level;
  boil_last_m = method;

  log_update_avg();
  log_update_fit();

  if (!fs_ready) return;
  File f = LittleFS.open(BOIL_FILE, "w");
  if (!f) return;
  uint32_t magic = BOIL_MAGIC;
  f.write((uint8_t *)&magic, 4);
  f.write((uint8_t *)boil_rec, boil_count * sizeof(BoilRec));
  f.close();
}

// 同水量桶：从最新往回找最多 cap 条，|w - 目标| ≤ 15%
static uint8_t collect_bucket(uint16_t w, int8_t m, uint16_t *out, uint8_t cap) {
  uint8_t n = 0;
  uint16_t tol = (w * 15) / 100;
  if (tol < 2) tol = 2;  // ±15% 才算同水量：8 档(29秒)与 10 档(36秒)差 7 秒，不会互相混入
  for (int i = (int)boil_count - 1; i >= 0 && n < cap; i--) {
    if (m >= 0 && boil_rec[i].m != (uint8_t)m) continue;
    uint16_t d = (boil_rec[i].w > w) ? (boil_rec[i].w - w) : (w - boil_rec[i].w);
    if (d > tol) continue;
    out[n++] = boil_rec[i].t;
  }
  return n;
}

static uint16_t median_small(uint16_t *a, uint8_t n) {
  for (uint8_t i = 1; i < n; i++) {
    uint16_t v = a[i];
    int8_t j = (int8_t)i - 1;
    while (j >= 0 && a[j] > v) { a[j + 1] = a[j]; j--; }
    a[j + 1] = v;
  }
  return a[n / 2];
}

// ===== 估算用的"本次水量（秒）"：屏幕倒计时与网页 /state 共用这一个口径 =====
// 优先本次实际放水；只加热没有放水（cur_water_sec=0）→ 用上一次实际放水量，再退回档位换算值
uint16_t est_water_sec() {
  if (cur_water_sec) return cur_water_sec;
  if (boil_last_w) return boil_last_w;
  return (uint16_t)uvww_s;
}

// ===== 预估烧水总时长（灯亮 → 灯灭，含放水段）=====
// method = 点火方式（0/1/2）；返回 0 表示还没有可用数据
uint16_t log_boil_estimate(uint16_t water_sec, uint8_t method) {
  boil_est_src_code = 0;
  if (water_sec < 1) return 0;

  // 1) 同水量实测中位数（同点火方式优先）
  uint16_t buf[9];
  uint8_t n = collect_bucket(water_sec, (int8_t)method, buf, 9);
  if (n < 3) n = collect_bucket(water_sec, -1, buf, 9);
  if (n >= 3) {
    boil_est_src_code = 3;
    return median_small(buf, n);
  }

  // 2) 两参数拟合（同点火方式优先，否则全体）
  int8_t idx = (method <= 2) ? (int8_t)(method + 1) : 0;
  BoilFit *fit = NULL;
  if (boil_fit[idx].ok) fit = &boil_fit[idx];
  else if (boil_fit[0].ok) fit = &boil_fit[0];
  if (fit) {
    long est = lroundf(fit->a + fit->b * (float)water_sec);
    if (est < 10) est = 10;
    if (est > 3600) est = 3600;
    boil_est_src_code = 2;
    return (uint16_t)est;
  }

  // 3) 全局平均比
  if (boil_avg_ratio == 0) return 0;
  uint32_t est = (uint32_t)boil_avg_ratio * water_sec / 10UL;
  if (est < 10) est = 10;
  if (est > 3600) est = 3600;
  boil_est_src_code = 1;
  return (uint16_t)est;
}

// ===== 清除全部学习样本（清日志时调用）=====
void log_boil_clear() {
  if (fs_ready) { LittleFS.remove(BOIL_FILE); LittleFS.remove("/boil.dat"); }  // 顺带清掉 v4.9.13 以前的旧系数文件
  boil_count = 0;
  boil_avg_ratio = 0;
  boil_last_w = 0;
  boil_last_t = 0;
  boil_last_lv = 0;
  boil_last_m = 0;
  for (uint8_t i = 0; i < 4; i++) boil_fit[i].ok = false;
  boil_est_src_code = 0;
}

// 网页显示用
uint16_t log_boil_avg() {
  return boil_avg_ratio;
}

uint16_t log_boil_count() {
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
  if (!f3) { f2.close(); return; }   // 建不了临时文件就放弃：绝不能把原文件删了
  {
    uint8_t buf[256];
    while (f2.available()) {
      size_t n = f2.read(buf, sizeof(buf));
      if (n == 0) break;
      f3.write(buf, n);
    }
    f3.close();
  }
  f2.close();
  // 直接改名覆盖：littlefs 的 rename 会在一次提交里替换同名文件，失败时原文件还在，不会丢日志
  if (!LittleFS.rename("/log.tmp", path)) LittleFS.remove("/log.tmp");
}

// ===== 雷达记录（独立模块）：每次有人经过追加一行 "[MM-DD 周X] HH:MM" 到 /radar.txt =====
// 规则：60 秒内重复触发只记一次；NTP 无效不记；操作进行中雷达本身已忽略；超 80KB 截断保留后半段（约 1 个月）。与 /log.txt、/boil2.dat 完全独立。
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


// ===== 雷达持续时长诊断（v4.9.18 临时，排查后删除）=====
// 目的：区分"真人触发（LD1030 走人后高电平保持 2~5 秒）"和"干扰短脉冲（可能只有几百毫秒）"。
// 做法：loop 里每次电平变化记一笔，高电平结束时写一行 "[MM-DD 周X] HH:MM:SS ms=NNNN" 到 /radar2.txt。
// 不参与任何判断（不改亮屏、不改雷达记录），只采样；超 80KB 截断保留后半段。
void radar_diag_tick() {
  unsigned long now = millis();
  if (radar_raw == 1) {
    if (!radar_high_open) {  // 上升沿：开始计时
      radar_high_open = true;
      radar_high_start = now;
    }
    return;
  }
  if (radar_high_open) {  // 下降沿：这一轮高电平结束，写一笔持续时长
    radar_high_open = false;
    radar_high_ms = now - radar_high_start;
    if (!ntp_is_valid() || !fs_ready) return;
    File f = LittleFS.open("/radar2.txt", "a");
    if (!f) return;
    f.print("[" + ntp_date_str() + "] " + ntp_time_str() + ":" + (ntp_second() < 10 ? "0" : "") + String(ntp_second()) + " ms=" + String(radar_high_ms) + "\n");
    f.close();
    if (f.size() > 81920) truncate_keep_half("/radar2.txt", 40960);
  }
}

// 诊断数据读取：只返回最近 N 行（按行截断，避免一次读进大文件）
void handleRadar2()  // /radar2?token=：雷达持续时长诊断数据
{
  if (!web_auth()) return;
  if (!fs_ready) { web_server.send(200, "text/plain", ""); return; }
  File f = LittleFS.open("/radar2.txt", "r");
  if (!f) { web_server.send(200, "text/plain", ""); return; }
  size_t sz = f.size();
  size_t start = sz > 20000 ? sz - 20000 : 0;  // 只取尾部 20KB（约最近几千条）
  f.seek(start);
  String s = "";
  while (f.available() && s.length() < 20000) s += (char)f.read();
  f.close();
  if (start > 0) {  // 丢掉可能被截断的第一行
    int nl = s.indexOf('\n');
    if (nl >= 0) s = s.substring(nl + 1);
  }
  web_server.send(200, "text/plain", s);
}

// ===== 雷达原始波形采样（v4.9.20 临时，排查后删除）=====
// 每 100ms 读一次 GPIO13；电平一变就写一行 "[MM-DD 周X] HH:MM:SS lvl=N 持续ms=NNNN"，写 /rd.txt。
// 目的：区分 ① 没人时电平卡在高（模块/供电问题）  ② 没人时正常回落、只是偶发跳高（干扰）。
// 每次开机最多写 20000 行（约 400KB，够 30 分钟以上），只为观察，不参与任何判断。
void radar_sample_tick() {
  unsigned long now = millis();
  if (now < rd_next_ms) return;
  rd_next_ms = now + 100;
  int lvl = digitalRead(13);
  if (rd_prev_lvl < 0) {  // 首次采样：只记起点
    rd_prev_lvl = lvl;
    rd_run_start = now;
    return;
  }
  if (lvl == rd_prev_lvl) return;  // 没有变化，不记
  unsigned long run = now - rd_run_start;
  rd_prev_lvl = lvl;
  rd_run_start = now;
  if (!fs_ready || rd_run_count >= 20000) return;
  if (!ntp_is_valid()) return;
  File f = LittleFS.open("/rd.txt", "a");
  if (!f) return;
  f.print("[" + ntp_date_str() + "] " + ntp_time_str() + ":" + (ntp_second() < 10 ? "0" : "") + String(ntp_second()) +
          " lvl=" + String(lvl) + " 持续ms=" + String(run) + "\n");
  f.close();
  rd_run_count++;
}

void handleRd()  // /rd?token=：雷达原始波形采样数据（v4.9.20 临时）
{
  if (!web_auth()) return;
  if (!fs_ready) { web_server.send(200, "text/plain", ""); return; }
  File f = LittleFS.open("/rd.txt", "r");
  if (!f) { web_server.send(200, "text/plain", ""); return; }
  size_t sz = f.size();
  size_t start = sz > 40000 ? sz - 40000 : 0;
  f.seek(start);
  String s = "";
  while (f.available() && s.length() < 40000) s += (char)f.read();
  f.close();
  if (start > 0) { int nl = s.indexOf('\n'); if (nl >= 0) s = s.substring(nl + 1); }
  web_server.send(200, "text/plain", s);
}

void rd_clear() {  // 清空波形采样文件（换一轮测试时用）
  rd_run_count = 0;
  if (fs_ready) LittleFS.remove("/rd.txt");
}

void radar_clear() {
  if (fs_ready) LittleFS.remove("/radar.txt");
}

// ===== 读取日志 =====