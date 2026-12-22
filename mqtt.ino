// =====================================================================
//  巴法云 MQTT 远程控制（v4.4.0）
//
//  主题 <主题名>（见 vault\WaterAdd.h 的 BEMFA_TOPIC）（灯泡型，昵称「饮水机」）：亮度 = 烧水量百分比
//    off        → 停止（舵机立刻抬起，同短按按键）
//    on         → 「默认档位」（default_level，网页「按键默认档位」行可设，默认 8，与语音"开始自动烧水"共用），模式见下
//    on#亮度值  → 按百分比执行（灯泡型标准格式，APP 亮度条/小爱/米家都用它；也兼容纯数字 1~100），
//                 模式由网页「云端百分比命令」决定
//                 （yun_pct_heat 云端命令模式：0=只放水，1=放水+加热；对 on 同样生效）
//
//  认证方式二：独立 clientId（wateradd+芯片ID）+ appID/secretKey，
//  与 desktop_ctrl 的私钥 clientId 并存永不互踢。
//
//  五重防掉线（针对 desktop_ctrl 三四天掉线的根因修复）：
//    ① 重试永不封顶：5s 起指数退避到 30s；连续失败 10 次后放慢到 2 分钟一次（外网故障时少卡主循环）
//    ② 每 12 小时主动断开重连一次，清理服务端陈旧会话
//    ③ MQTT 断线超 10 分钟 且 局域网探测不通（10 分钟内无人访问网页、网关 DNS 无回应）→ 才强制 WiFi 重连；
//      外网断/巴法云故障时 WiFi 和网页、OTA 一律不动
//    ④ 心跳 30s，loop() 每圈调用；DNS 结果缓存 10 分钟（hostByName 超时 3s），连接用 IP 不再反复解析
//    ⑤ 回环屏蔽：忽略自己刚发布的状态回显（含订阅时的历史重放）
//
//  状态回显：工作中 = 档位百分比（或 on），停止/完成 = off（完成提醒响铃期间不算"工作中"）。
//  米家 / 小程序里显示的设备状态永远是真实的。
// =====================================================================
#include <PubSubClient.h>

const char *bemfaServer = "bemfa.com";
const int bemfaPort = 9501;

WiFiClient bemfaClient;
PubSubClient bemfa(bemfaClient);

unsigned long bemfaReconnectAt = 0;      // 上次重连尝试时刻（0=立即尝试）
unsigned long bemfaReconnectGap = 5000;  // 重连间隔（指数退避，上限 30s；连续失败 10 次后 2 分钟）
unsigned long bemfaDownSince = 0;        // 本次掉线起始时刻（0=在线）
unsigned long bemfaLastRefresh = 0;      // 上次强制刷新连接（12h 周期）
unsigned long bemfaLastPubAt = 0;        // 上次发布时刻（回环屏蔽窗口）
unsigned long bemfaLastStateAt = 0;      // 上次状态保底发布
char bemfaLastPubMsg[16] = "";             // 上次发布的消息（回环屏蔽比对，固定缓冲避免堆碎片）
int bemfaBusyLast = -1;                  // 上次忙碌状态（变化触发发布）
int bemfaPct = 0;                        // 最近云端命令对应的百分比（回显用）
int cloud_lvl = 0;                       // 待执行的云端档位（0 = 无）；拖动亮度条连发的命令只执行最后一个
unsigned long cloud_at = 0;              // 最后一条云端命令时刻（600ms 静默后执行）
IPAddress bemfaIp;                       // bemfa.com 解析结果（缓存，避免每次重连都阻塞做 DNS）
bool bemfaIpOk = false;
unsigned long bemfaIpAt = 0;             // 解析时刻（10 分钟后重新解析）
int bemfaFailN = 0;                      // 连续连接失败次数

// 工作状态判断：op_busy() = 有操作在执行（回显/命令用）；work_busy() 含完成提醒响铃（勿扰场景用），定义在 WaterAdd.ino

void bemfa_publish(const char *msg)  // 发布并记录（供回环屏蔽比对）
{
  if (!bemfa.connected()) return;
  if (bemfa.publish(BEMFA_TOPIC, msg)) {
    strlcpy(bemfaLastPubMsg, msg, sizeof(bemfaLastPubMsg));
    bemfaLastPubAt = millis();
    bemfaLastStateAt = millis();
  }
}

void bemfa_publish_pct(int pct)  // 发布亮度状态，用灯泡型标准格式 on#亮度值（巴法云 APP / 米家 / 小爱"亮度是多少"都按这个读）
{
  char buf[12];
  snprintf(buf, sizeof(buf), "on#%d", pct);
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
  (void)topic;  // 单主题订阅，不需要 topic
  String msg;
  msg.reserve(length + 1);  // 预分配，避免逐字节 realloc 造成堆碎片
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();
  if (msg.length() == 0) return;
  // ⑤ 回环屏蔽：自己刚发布的状态回显（5 秒窗口，顺带挡住重复命令连点）
  if (msg == bemfaLastPubMsg && millis() - bemfaLastPubAt < 5000UL) return;  // String 与 char[] 比较为内容比较

  if (msg == "off" || msg == "on#0") {  // 关闭（巴法云/小爱/米家"关"或亮度拖到 0）—— 停止不走收敛，立即执行
    cloud_lvl = 0;  // 丢弃还没执行的命令
    bemfaPct = 0;
    dzji_up(2);  // 停止：舵机立刻抬起（同短按按键，含语音播报）
    bemfa_publish("off");
    return;
  }
  int level = 0;
  if (msg == "on") {
    level = default_level;  // 「打开饮水机」= 默认档位
  } else {
    int pct = 0;
    if (msg.startsWith("on#")) {
      pct = msg.substring(3).toInt();  // 灯泡型亮度：on#亮度值[#rgb 或色温]，巴法云 APP 亮度条 / 小爱"亮度调到 80%" / 米家都是这个格式
    } else {
      pct = msg.toInt();  // 兼容纯数字 1~100（手动向主题发消息）
    }
    if (pct >= 1 && pct <= 100) level = constrain((pct + 5) / 10, 1, 10);  // 四舍五入到 1~10 档
  }
  if (level < 1) return;
  // 不立即执行：拖动亮度条 / 语音连发会一来一串，先记下，600ms 内没有新命令再执行最后一个（见 mqtt_loop）
  cloud_lvl = level;
  cloud_at = millis();
}

bool bemfa_resolve()  // 解析 bemfa.com 并缓存 10 分钟（DNS 超时 3 秒，只在缓存失效时阻塞一次）；之后连接直接用 IP
{
  if (bemfaIpOk && millis() - bemfaIpAt < 600000UL) return true;
  IPAddress ip;
  if (WiFi.hostByName(bemfaServer, ip, 3000) == 1) {
    bemfaIp = ip; bemfaIpOk = true; bemfaIpAt = millis();
    bemfa.setServer(bemfaIp, bemfaPort);
    return true;
  }
  return false;
}

void bemfa_fail()  // 连接失败退避：5s 起翻倍到 30s；连续失败 10 次（约 3.5 分钟）后放慢到 2 分钟一次，减轻对主循环的阻塞
{
  bemfaFailN++;
  bemfaReconnectGap *= 2;
  if (bemfaReconnectGap > 30000UL) bemfaReconnectGap = 30000UL;
  if (bemfaFailN >= 10) bemfaReconnectGap = 120000UL;
  if (bemfaFailN % 10 == 0) bemfaIpOk = false;  // 长时间连不上：丢弃缓存 IP，下次重新解析（服务器可能换了地址）
}

bool lan_alive()  // 局域网是否可达：10 分钟内有人访问过网页 = 通；否则向网关发一次 DNS 查询（1.5 秒超时），有回应 = 通
{
  if (millis() - web_last_hit < 600000UL) return true;
  WiFiUDP probe;
  if (!probe.begin(0)) return false;
  static const uint8_t q[] = {0x12, 0x34, 0x01, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                              6, 'b', 'e', 'm', 'f', 'a', 3, 'c', 'o', 'm', 0, 0x00, 0x01, 0x00, 0x01};
  probe.beginPacket(WiFi.gatewayIP(), 53);
  probe.write(q, sizeof(q));
  probe.endPacket();
  unsigned long t = millis();
  while (millis() - t < 1500) {
    if (probe.parsePacket() > 0) { probe.stop(); return true; }
    delay(2);
  }
  probe.stop();
  return false;
}

void bemfa_connect()  // 连接（认证方式二：独立 clientId + appID/secretKey）
{
  if (!bemfa_resolve()) { bemfa_fail(); return; }
  String cid = String("wateradd") + String(ESP.getChipId(), HEX);
  if (bemfa.connect(cid.c_str(), BEMFA_APPID, BEMFA_SECRETKEY)) {
    bemfaReconnectGap = 5000;
    bemfaFailN = 0;
    bemfaDownSince = 0;
    bemfaBusyLast = -1;    // 触发下一圈重新发布状态
    bemfa_publish_state();  // 先发布当前状态……
    bemfa.subscribe(BEMFA_TOPIC);  // ……再订阅（历史重放会被回环屏蔽吞掉）
  } else {
    bemfa_fail();
  }
}

void mqtt_setup()  // setup() 末尾调用（首次连接由 mqtt_loop 异步完成，不阻塞启动）
{
  // 服务器地址在首次 DNS 解析成功后设置（见 bemfa_resolve）
  bemfa.setKeepAlive(30);      // ④ 心跳 30s（PubSubClient 默认 15s，30s 够用且更省流量）
  bemfa.setSocketTimeout(3);   // 等 CONNACK 最多 3 秒（默认 15 秒会长时间卡住主循环）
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
    // ③ 僵尸 WiFi 检测：掉线超 10 分钟 且 局域网探测不通 → 才强制 WiFi 重连（外网断/巴法云故障时不动 WiFi，否则会周期性踢掉网页和 OTA）
    if (millis() - bemfaDownSince > 600000UL) {
      if (!lan_alive()) {
        log_event("MQTT 长时间断线且局域网无响应，重连 WiFi");
        WiFi.disconnect();
        WiFi.begin(ssid, password);
      }
      bemfaDownSince = millis();  // 重置计时，避免连续踢 WiFi
    }
    return;
  }

  bemfaDownSince = 0;
  bemfa.loop();  // ④ 心跳与收消息

  // 云端命令收敛：600ms 内没有新命令才执行最后一个——拖亮度条 / 语音连发不会让舵机反复起停
  if (cloud_lvl > 0 && millis() - cloud_at >= 600) {
    int level = cloud_lvl;
    cloud_lvl = 0;
    log_event("云端命令 → " + String(level) + "档");
    int r = request_op(level, yun_pct_heat, false);  // 模式按「云端命令模式」：0=只放水，1=放水+加热
    if (r == 2) return;  // 壶中可能有水：10 秒内再下一次命令即确认，不回显
    if (r == 1) { bemfa_publish("off"); return; }  // 被拒绝（确定有水 / 无水壶）：回显保持关闭，米家不误显示"开"
    bemfaPct = level * 10;
    bemfa_publish_pct(bemfaPct);
  }

  // 状态回显：忙碌状态变化时立即发布（物理按键停止、兜底抬起、任务完成全覆盖）；完成提醒响铃期间不算"工作中"
  bool busy = op_busy();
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
