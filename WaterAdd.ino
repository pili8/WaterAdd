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
#include "config.h"  // 本地配置（WiFi/OTA 密码），不提交 git

byte uart_cmd[5] = {};           // 接收参数5位
byte send_cmd[7] = {};           // 发送参数7位
SoftwareSerial ESPserial(3, 1);  // RX/TX

Ticker beep_ticker;  // 定时器，声音短
Ticker dzji_ticker;  // 定时器，舵机运动
Ticker jxre_ticker;  // 定时器，舵机按至加热
Ticker tixk_ticker;  // 定时器，提醒
Ticker jiui_ticker;  // 定时器，计时器显示
Ticker OLED_ticker;  // 定时器，屏幕显示
Ticker safety_ticker;  // 兜底抬起定时器，防止舵机持续按压

OneButton KEY2(0, true);     // 按钮2，触发时低电平
OneButton KEY1(14, true);    // 按钮1
OneButton KEY13(13, false);  // 雷达，触发时高电平
OneButton KEY12(12, true);   // 接近开关，烧水壶，触发时低电平
#define KEY12Pin 12          // 接近开关，用于直接读取引脚电平
#define KEY22Pin 2           // 烧水指示器(红灯)，触发时低电平

#define beepPin 16  // 引脚_蜂鸣器
#define servo1 15   // 引脚_舵机
#define sda 4       // data引脚显示器
#define scl 5       // clock引脚显示器

int beepING = 0;     // 蜂鸣器模式；0为低电平触发，1为高电平触发。
#define up 0         // 舵机复位角度
int down = 85;       // 舵机按下角度
int down_max = 152;  // 舵机到底角度
int pos = down;      // 舵机临时转动角度
int dzji_retry = 0;  // 舵机按压重试次数：0=渐进步进，1=甩到130°，2=甩到150°

bool yuyb_on = 1;  // 是否开启语音播报
int jishi = 0;     // 计时器变量
bool yzuv = 0;     // 变量，水壶是否有水
bool lwda = 0;     //是否允许雷达开始工作

#define uvww_max 36                               // 水位最大值，按下xx秒。
int uvww_didh = 4;                                // 水位低档 ，百分比，最大10档
int uvww_gcdh = 8;                                // 水位高档 ，百分比，最大10档
int uvww_s = map(uvww_didh, 0, 10, 0, uvww_max);  // 将水位档位映射到实际时间。

U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, /* reset=*/U8X8_PIN_NONE, /* clock=*/scl, /* data=*/sda);
// U8G2 初始化头文件//

// WiFi 信息从 config.h 读取（本地文件，不提交 git）
const char *ssid = WIFI_SSID;
const char *password = WIFI_PASSWORD;

void dzji_down(int uvww, bool jxre)  // 舵机工作
{
  if (yzuv == 0) {                             // 变量，水壶是否有水
    if (digitalRead(KEY12Pin) == LOW) {        // 检测水壶
      uvww_s = map(uvww, 0, 10, 0, uvww_max);  //根据档位，换算秒数
      if (jxre == 1) {
        OLED(6, 0);            //加热图案,0表示一直显示
        dzji_retry = 0;        // 重置重试计数
        myservo1.write(down);  // 舵机
        jxre_ticker.attach_ms(200, dzji_pos);
        safety_ticker.once(60, safety_up);  // 60秒兜底抬起
      } else {
        u8g2.clearBuffer();
        u8g2.setFont(u8g2_font_inr49_mf);      // 显示档位
        String uvwwStr = String(uvww) + "0%";  // 转换为字符串
        u8g2.setCursor(0, 63);
        u8g2.println(uvwwStr);  //显示为30%
        u8g2.sendBuffer();

        myservo1.write(down);  // 舵机
        OLED(1, 500);          // 计时
        //不加热，则水位再增加3秒
        dzji_ticker.once(uvww_s + 2, [uvww_s]() {
          dzji_up(0);
        });
        safety_ticker.once(60, safety_up);  // 60秒兜底抬起
      }
    } else {
      // 【无水壶】
      jxre_ticker.once_ms(100, []() {  //延迟播报
        TX_yuyb(5);                    // 请放入水壶
      });
      OLED(5, 2000);
    }
  } else {
    // 【变量，水壶里还有水】
    jxre_ticker.once_ms(1500, []() {
      TX_yuyb(4);
    });
    OLED(7, 2000);
  }
}

void safety_up()  // 兜底抬起：任何场景下舵机持续按压超过60秒，强制抬起
{
  myservo1.write(up);
  pos = down;
}


void dzji_pos()  // 渐进按压至加热（7°粗调 + 3°精调）
{
  int step = (pos < 130) ? 7 : 3;  // 前 7°/次粗调，后 3°/次精调
  pos += step;
  if ((pos > down_max) || (digitalRead(KEY22Pin) == LOW)) {
    jxre_ticker.detach();                // 停止 ticker
    pos = down;                          // 重置
    if (digitalRead(KEY22Pin) == LOW) {  // 成功加热
      TX_yuyb(2);                        // 开始加热
      myservo1.write(down);              // 舵机
      OLED(1, 500);                      // 计时
      dzji_ticker.once(uvww_s, [uvww_s]() {
        dzji_up(0);
      });
    } else {  // 第一次渐进失败，进入第二次"甩"模式
      dzji_retry = 1;
      dzji_drop_fast(130);
    }
  } else {
    myservo1.write(pos);  // 按下后，下次再检测电平
  }
}

void dzji_drop_fast(int target_angle)  // 甩的方式按压：抬起后直接跳到目标角度
{
  myservo1.write(up);  // 先抬起，让按键自然回弹
  jxre_ticker.once_ms(650, [target_angle]() {  // 650ms 后甩下
    myservo1.write(target_angle);
    jxre_ticker.once_ms(600, [target_angle]() {  // 600ms 后检测电平
      if (digitalRead(KEY22Pin) == LOW) {  // 成功加热
        TX_yuyb(2);
        OLED(1, 500);
        dzji_ticker.once(uvww_s, [uvww_s]() {
          dzji_up(0);
        });
      } else if (target_angle == 130) {  // 第二次失败，尝试最大角度
        dzji_retry = 2;
        dzji_drop_fast(150);
      } else {  // 第三次失败，报错
        dzji_up(1);
        TX_yuyb(6);  // 加热失败
        OLED(4, 8000);
        tixk(1, 600, 600, 3);
      }
    });
  });
}


void dzji_up(int stop)  // 舵机抬起复位，0完成烧水，1停止，2中止并语音
{
  myservo1.write(up);      // 舵机
  safety_ticker.detach();  // 取消兜底计时（舵机已抬起）
  pos = down;              // 重置舵机角度，防止 dzji_pos 中途中止后残留中间值
  jishi = 0;               // 清零计时器
  jxre_ticker.detach();
  dzji_ticker.detach();
  tixk_ticker.detach();
  jiui_ticker.detach();  // 停止 ticker
  OLED(2, 800);
  if (stop == 0) {
    yzuv = 1;                          // 水壶有水
    if (digitalRead(KEY22Pin) == LOW)  // 检测到正在加热，监测加热完成
    {
      jishi = 0;                           // 清零计时器
      jiui_ticker.attach_ms(1000, jiui2);  // 每隔一秒钟调用函数一次
    }
  } else {
    yzuv = 0;  // 中止，水壶无水
    if (stop == 2) {
      // 语音停止
      TX_yuyb(1);  // 已停止
    }
  }
}

void jiui2()  // 计时，监测加热是否完成
{
  jishi++;
  if (digitalRead(KEY22Pin) == HIGH) {
    // 检测到高电平，完成烧水
    jishi = 0;
    jiui_ticker.detach();                 // 停止计时器
    tixk(10 * 60, 600, 2 * 1000, 3 + 1);  // 长提醒，10分钟后提醒3次
    OLED(3, 3500);                        // 显示烧水完成的图示
    jxre_ticker.once_ms(1800, []() {      //延迟播报
      TX_yuyb(3);                         // 已完成烧水
    });
    return;  // 立即结束函数，不会继续执行后面的代码。
  }
  if (jishi > 600) {
    // 时间超过600秒,10分钟，持续加热，触发报警
    jishi = 0;
    jiui_ticker.detach();  // 停止计时器
    // dzji_up(1);
    // 文字提醒
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_wqy16_t_gb2312a);
    u8g2.drawUTF8(20, 20, "饮水机故障x");
    u8g2.drawUTF8(20, 50, "持续在加热!");
    u8g2.sendBuffer();
    tixk(1, 200, 200, 20 + 1);  // 紧急高频提醒
  }
}

void beep(int ms) {
  beep_ticker.detach();            // 停止
  digitalWrite(beepPin, beepING);  // 声音开
  beep_ticker.once_ms(ms, []() {
    digitalWrite(beepPin, !beepING);
  });  // 定时器,100毫秒后关声音
}

void tixk(int s, int ms, int intv, int num) {       // xx秒后开始提醒，时长xx毫秒，间隔xx毫秒，xx次停止
  tixk_ticker.once(s, [ms, intv, num]() {           // xx秒后开始提醒。// 匿名函数方式调用1//[]内为捕获变量
    tixk_ticker.attach_ms(intv + ms, [ms, num]() {  // 间隔xx毫秒。// 匿名函数方式调用2
      jishi++;
      if (jishi < num) {  // xx次停止。
        beep(ms);
      } else {
        //响铃之后
        tixk_ticker.detach();
        lwda = 1;  //允许雷达开始工作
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
  myservo1.write(down / 2);

  send_cmd[0] = 0xaa;
  send_cmd[1] = 0x55;
  send_cmd[2] = 0x00;
  send_cmd[3] = 0x00;
  send_cmd[4] = 0x00;
  send_cmd[5] = 0x55;
  send_cmd[6] = 0xaa;
  ESPserial.begin(9600);

  u8g2.begin();                           // 显示屏初始化
  u8g2.clearBuffer();                     // 清空显存
  u8g2.setFont(u8g2_font_logisoso62_tn);  // 显示档位
  u8g2.setCursor(47, 63);
  u8g2.println(8);  // 显示
  u8g2.sendBuffer();

  // OTA设置并启动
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
  }

  TX_yuyb(9);  // 已连接WIFI,语音
  beep(100);
  delay(100);
  u8g2.clearBuffer();
  u8g2.sendBuffer();   // 清空显存
  myservo1.write(up);  // 舵机复位
}

void loop() {
  KEY2.tick();
  KEY1.tick();
  KEY12.tick();
  KEY13.tick();
  RX_su();              //串口接受
  ArduinoOTA.handle();  // OTA升级
}
