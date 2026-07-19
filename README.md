# Water Add V4.0 — 饮水机外挂

基于 ESP8266 的饮水机自动化外挂，通过舵机按压饮水机按键实现自动放水/烧水，配合 OLED 显示、语音播报、雷达感应、按键操作和 OTA 升级。

## 硬件组成

| 模块 | 引脚 | 说明 |
|---|---|---|
| 舵机 | 15 | 按压饮水机按键 |
| 蜂鸣器 | 16 | 声音提醒 |
| OLED SDA/SCL | 4 / 5 | SSD1306 128x64 I2C |
| 按钮 KEY1（低档） | 14 | 短按停止 / 双击放水 / 长按放水+加热 |
| 按钮 KEY2（高档） | 0 | 短按停止 / 双击放水 / 长按放水+加热 |
| 接近开关 KEY12 | 12 | 检测水壶是否放上 |
| 雷达 KEY13 | 13 | 感应提醒喝水 |
| 烧水指示 KEY22 | 2 | 检测饮水机是否在加热（红灯） |
| 语音模块串口 | RX=3 / TX=1 | SoftwareSerial 9600 |

## 操作说明

### 按键
- **短按 KEY1/KEY2**：停止当前操作
- **双击 KEY1**：低档放水（不加热）
- **长按 KEY1**：低档放水 + 加热
- **双击 KEY2**：高档放水（不加热）
- **长按 KEY2**：高档放水 + 加热

### 语音指令（通过串口接收）
- `你好饮水机`：唤醒
- `开始自动烧水` / `少烧一点水` / `多烧一点水`
- `烧水百分比 0~10`
- `开始放水` / `放一点水` / `放一壶水`
- `停止`

## 烧录前配置

1. 修改 [WaterAdd.ino](WaterAdd.ino) 顶部的 WiFi 信息：
   ```cpp
   const char *ssid = "YOUR_WIFI_SSID";
   const char *password = "YOUR_WIFI_PASSWORD";
   ```
2. 修改 OTA 密码：
   ```cpp
   ArduinoOTA.setPassword("YOUR_OTA_PASSWORD");
   ```
3. 根据实际硬件调整 `down`（舵机按下角度）、`down_max`（到底角度）等参数。

## 依赖库

通过 Arduino IDE 库管理器安装：
- `Ticker`
- `Servo`
- `U8g2`
- `OneButton`
- `SoftwareSerial`（内置）
- `ESP8266WiFi`（内置）
- `ArduinoOTA`（内置）

开发板：ESP8266 (Wemos D1 mini / NodeMCU 等)。

## 项目结构

```
WaterAdd/
├── WaterAdd.ino   # 主程序：setup/loop、舵机、计时、蜂鸣器、OLED
├── KEY.ino        # 按键回调、OLED 显示、语音串口、命令解析
└── momo.h         # OLED 图片位图数据
```

## 版本

- **v4.0**（2025-08-12 基线）：首次 git 化版本。包含 WiFi/OTA、水位检测、加热监测、雷达提醒、扩展语音命令等功能。
