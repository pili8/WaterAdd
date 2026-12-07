// =====================================================================
//  巴法云 MQTT 远程控制（v4.4.0）
//
//  主题 waterAdd002（灯泡型，昵称「饮水机」）：亮度 = 烧水量百分比
//    off        → 停止（舵机立刻抬起，同短按按键）
//    on         → 默认档放水+加热（BEMFA_DEFAULT_LEVEL，config.h 可调）
//    数字 1~100 → 按百分比执行，模式由网页「云端百分比」开关决定
//                 （yun_pct_heat：0=只放水，1=放水+加热）
//
//  认证方式二：独立 clientId（wateradd+芯片ID）+ appID/secretKey，
//  与 desktop_ctrl 的私钥 clientId 并存永不互踢。
//
//  五重防掉线（针对 desktop_ctrl 三四天掉线的根因修复）：
//    ① 重试永不封顶：5s 起指数退避，上限 30s，掉线期间持续重连
//    ② 每 12 小时主动断开重连一次，清理服务端陈旧会话
//    ③ MQTT 断线超 10 分钟且 WiFi 显示正常 → 强制 WiFi 重连，破「僵尸连接」
//    ④ 心跳 60s，loop() 每圈调用，全程不阻塞主循环
//    ⑤ 回环屏蔽：忽略自己刚发布的状态回显（含订阅时的历史重放）
//
//  状态回显：工作中 = 档位百分比（或 on），停止/完成 = off。
//  米家 / 小程序里显示的设备状态永远是真实的。
// =====================================================================
#include <PubSubClient.h>

const char *bemfaServer = "bemfa.com";
const int bemfaPort = 9501;

WiFiClient bemfaClient;
PubSubClient bemfa(bemfaClient);

unsigned long bemfaReconnectAt = 0;      // 上次重连尝试时刻（0=立即尝试）
unsigned long bemfaReconnectGap = 5000;  // 重连间隔（指数退避，上限 30s）
unsigned long bemfaDownSince = 0;        // 本次掉线起始时刻（0=在线）
unsigned long bemfaLastRefresh = 0;      // 上次强制刷新连接（12h 周期）
unsigned long bemfaLastPubAt = 0;        // 上次发布时刻（回环屏蔽窗口）
unsigned long bemfaLastStateAt = 0;      // 上次状态保底发布
char bemfaLastPubMsg[16] = "";             // 上次发布的消息（回环屏蔽比对，固定缓冲避免堆碎片）
int bemfaBusyLast = -1;                  // 上次忙碌状态（变化触发发布）
int bemfaPct = 0;                        // 最近云端命令对应的百分比（回显用）

// 工作状态判断统一使用 WaterAdd.ino 的 work_busy()（按压/甩/计时/倒计时/提醒任一在跑）

void bemfa_publish(const char *msg)  // 发布并记录（供回环屏蔽比对）
{
  if (!bemfa.connected()) return;
  if (bemfa.publish(BEMFA_TOPIC, msg)) {
    strlcpy(bemfaLastPubMsg, msg, sizeof(bemfaLastPubMsg));
    bemfaLastPubAt = millis();
    bemfaLastStateAt = millis();
  }
}

void bemfa_publish_pct(int pct)  // 发布百分比（String 临时对象在 publish 内同步拷贝，安全）
{
  char buf[8];
  sprintf(buf, "%d", pct);
  bemfa_publish(buf);
}

void bemfa_publish_state()  // 状态回显：工作中=百分比或 on，停止/完成=off
{
  if (!work_busy()) bemfa_publish("off");
  else if (bemfaPct > 0) bemfa_publish_pct(bemfaPct);
  else bemfa_publish("on");
}

void bemfa_callback(char *topic, byte *payload, unsigned int length)  // 收到云端命令
{
  String msg;
  msg.reserve(length + 1);  // 预分配，避免逐字节 realloc 造成堆碎片
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();
  if (msg.length() == 0) return;
  // ⑤ 回环屏蔽：自己刚发布的状态回显（5 秒窗口，顺带挡住重复命令连点）
  if (msg == bemfaLastPubMsg && millis() - bemfaLastPubAt < 5000UL) return;  // String 与 char[] 比较为内容比较

  if (msg == "off") {
    bemfaPct = 0;
    dzji_up(2);  // 停止：舵机立刻抬起（同短按按键，含语音播报）
    bemfa_publish("off");
  } else if (msg == "on") {
    bemfaPct = BEMFA_DEFAULT_LEVEL * 10;
    if (work_busy()) dzji_up(2);  // 有任务在跑 → 先停止（防多组 ticker 冲突）
    dzji_down(BEMFA_DEFAULT_LEVEL, 1);  // 打开 = 默认档放水+加热
    bemfa_publish_pct(bemfaPct);
  } else {
    int pct = msg.toInt();  // 数字 1~100 = 烧水量百分比
    if (pct >= 1 && pct <= 100) {
      int level = (pct + 5) / 10;  // 四舍五入到 1~10 档
      if (level < 1) level = 1;
      if (level > 10) level = 10;
      bemfaPct = level * 10;
      if (work_busy()) dzji_up(2);  // 有任务在跑 → 先停止
      dzji_down(level, yun_pct_heat);  // 模式由网页设置：0=只放水，1=放水+加热
      bemfa_publish_pct(bemfaPct);
    }
  }
}

void bemfa_connect()  // 连接（认证方式二：独立 clientId + appID/secretKey）
{
  String cid = String("wateradd") + String(ESP.getChipId(), HEX);
  if (bemfa.connect(cid.c_str(), BEMFA_APPID, BEMFA_SECRETKEY)) {
    bemfaReconnectGap = 5000;
    bemfaDownSince = 0;
    bemfaBusyLast = -1;    // 触发下一圈重新发布状态
    bemfa_publish_state();  // 先发布当前状态……
    bemfa.subscribe(BEMFA_TOPIC);  // ……再订阅（历史重放会被回环屏蔽吞掉）
  } else {
    bemfaReconnectGap *= 2;
    if (bemfaReconnectGap > 30000UL) bemfaReconnectGap = 30000UL;
  }
}

void mqtt_setup()  // setup() 末尾调用（首次连接由 mqtt_loop 异步完成，不阻塞启动）
{
  bemfa.setServer(bemfaServer, bemfaPort);
  bemfa.setCallback(bemfa_callback);
  bemfaLastRefresh = millis();
  bemfaReconnectAt = 0;
}

void mqtt_loop()  // loop() 中调用：重连、心跳、状态回显
{
  if (WiFi.status() != WL_CONNECTED) return;  // WiFi 断开时等它恢复，MQTT 不抢跑

  if (!bemfa.connected()) {
    if (bemfaDownSince == 0) bemfaDownSince = millis();
    // ① 永不封顶的重连
    if (bemfaReconnectAt == 0 || millis() - bemfaReconnectAt >= bemfaReconnectGap) {
      bemfaReconnectAt = millis();
      bemfa_connect();
    }
    // ③ 僵尸 WiFi 检测：掉线超 10 分钟且 WiFi 显示正常 → 强制 WiFi 重连
    if (millis() - bemfaDownSince > 600000UL) {
      WiFi.disconnect();
      WiFi.begin(ssid, password);
      bemfaDownSince = millis();  // 重置计时，避免连续踢 WiFi
    }
    return;
  }

  bemfaDownSince = 0;
  bemfa.loop();  // ④ 心跳与收消息

  // 状态回显：忙碌状态变化时立即发布（物理按键停止、60秒兜底、任务完成全覆盖）
  bool busy = work_busy();
  if ((busy ? 1 : 0) != bemfaBusyLast) {
    bemfaBusyLast = busy ? 1 : 0;
    bemfa_publish_state();
  }
  // 30 秒保底发布
  if (millis() - bemfaLastStateAt > 30000UL) bemfa_publish_state();

  // ② 每 12 小时主动断开重连一次，清理服务端陈旧会话
  if (millis() - bemfaLastRefresh > 43200000UL) {
    bemfaLastRefresh = millis();
    bemfa.disconnect();  // 主动断开，下一圈走重连
  }
}
