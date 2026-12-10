// 雷达最小测试固件（临时，测完用 python tools\ota_flash.py --flash 烧回正式固件）
// 目的：把"雷达没人也读高"分成两类：① 线松/模块没电（引脚悬空）  ② 模块输出高（供电不对/模块坏）
// 做法：检测与用户旧代码完全一致（OneButton 高有效 + 长按开始 + 默认 0.8s，构造函数默认开内部上拉）；
//       另外每秒把上拉关掉再读一次：悬空脚会变低/乱跳，被模块驱动则读数不变。
#include <ESP8266WiFi.h>
#include <ArduinoOTA.h>
#include <ESP8266WebServer.h>
#include <OneButton.h>
#include <U8g2lib.h>
#include <Wire.h>
#include "config.h"   // WiFi / OTA 密码（从项目根目录复制，build/ 不进 git）

#define RADAR_PIN 13
#define beepPin 16
#define sda 4
#define scl 5

OneButton KEY13(RADAR_PIN, false);   // 与旧代码一致：高有效；pullupActive 默认 true → 内部上拉
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, scl, sda);
ESP8266WebServer server(80);

int lvlPull = 0, lvlFloat = 0, triggers = 0, flicker = 0;
String verdict = "";
int lastSum = -1;

void onRadar() {  // 与旧代码相同的触发点
  triggers++;
  digitalWrite(beepPin, LOW); delay(120); digitalWrite(beepPin, HIGH);  // 低电平触发的蜂鸣器，响一声
}

void draw() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(0, 10, "RADAR PROBE");
  u8g2.drawStr(0, 24, ("PULLUP: " + String(lvlPull ? "HIGH" : "LOW ")).c_str());
  u8g2.drawStr(0, 38, ("NO-PULL: " + String(lvlFloat ? "HIGH" : "LOW ")).c_str());
  u8g2.drawStr(0, 52, ("TRIG: " + String(triggers) + "  FLK:" + String(flicker)).c_str());
  u8g2.setFont(u8g2_font_5x7_tf);
  u8g2.drawStr(0, 63, verdict.c_str());
  u8g2.sendBuffer();
}

void sample() {
  pinMode(RADAR_PIN, INPUT_PULLUP); delayMicroseconds(200); int a = digitalRead(RADAR_PIN);
  pinMode(RADAR_PIN, INPUT);        // 去掉上拉：只靠外部驱动
  int ones = 0, n = 12;
  for (int i = 0; i < n; i++) { delayMicroseconds(300); ones += digitalRead(RADAR_PIN); }
  pinMode(RADAR_PIN, INPUT_PULLUP); delayMicroseconds(200); int b = digitalRead(RADAR_PIN);
  lvlPull = (a && b) ? 1 : 0;
  flicker = (ones > 0 && ones < n) ? flicker + 1 : flicker;  // 去掉上拉后读数不一致的次数
  lvlFloat = (ones >= n / 2) ? 1 : 0;
  if (!lvlPull && !lvlFloat) verdict = "IDLE LOW = normal";
  else if (lvlPull && !lvlFloat) verdict = "FLOATING: wire/power";
  else if (lvlPull && lvlFloat && flicker > 0) verdict = "FLOATING (noise)";
  else if (lvlPull && lvlFloat) verdict = lvlPull ? "DRIVEN HIGH: module/VIN" : "normal";
}

void setup() {
  pinMode(beepPin, OUTPUT); digitalWrite(beepPin, HIGH);
  u8g2.begin();
  KEY13.attachLongPressStart(onRadar);
  WiFi.mode(WIFI_STA); WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) delay(200);  // 最多等 20 秒
  ArduinoOTA.setHostname("Water Add");
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.begin();
  server.on("/", []() {
    if (server.arg("token") != String(OTA_PASSWORD)) { server.send(401, "text/plain", "denied"); return; }
    String s = "<!DOCTYPE html><meta charset=utf-8><meta name=viewport content='width=device-width'><meta http-equiv=refresh content='1'>";
    s += "<body style='font:26px sans-serif;padding:20px;line-height:1.6'>RADAR PROBE<br>";
    s += "上拉时电平：<b>" + String(lvlPull ? "HIGH（有人）" : "LOW（无人）") + "</b><br>";
    s += "去上拉电平：<b>" + String(lvlFloat ? "HIGH" : "LOW") + "</b><br>";
    s += "触发次数：" + String(triggers) + "　乱跳次数：" + String(flicker) + "<br>";
    s += "<b style='color:red'>" + verdict + "</b><br>heap " + String(ESP.getFreeHeap());
    server.send(200, "text/html; charset=utf-8", s);
  });
  server.begin();
}

void loop() {
  KEY13.tick();
  ArduinoOTA.handle();
  server.handleClient();
  static unsigned long last = 0;
  if (millis() - last > 1000) { last = millis(); sample(); }
  int sum = lvlPull * 1000 + lvlFloat * 100 + triggers * 2 + (flicker > 99 ? 1 : flicker % 2);
  if (sum != lastSum) { lastSum = sum; draw(); }
}
