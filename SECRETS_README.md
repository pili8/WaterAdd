# 敏感配置在哪

**本项目不含任何密码、密钥。** 所有敏感值都放在仓库外的密钥目录里。

## 位置

```
D:\AI\AiPC\vault\
├── _shared.h      # WiFi 名称/密码（所有 ESP 项目共用）
└── WaterAdd.h     # 本项目专用：OTA/网页密码、巴法云 UID/APPID/SECRETKEY/主题、默认档位
```

说明见 `D:\AI\AiPC\vault\README.md`。

## 怎么编译

直接用 `python tools/ota_flash.py` —— 脚本会自动把 vault 目录加进头文件搜索路径：

```
--build-property compiler.cpp.extra_flags=-ID:/AI/AiPC/vault
--build-property compiler.c.extra_flags=-ID:/AI/AiPC/vault
```

> 注意：不要试图用 FQBN 的 `build.extra_flags`，它会被平台定义整体覆盖；也不要指望目录名恰好叫 `libraries` 被自动发现。只有 `compiler.*.extra_flags` 是**追加**的。

## 换电脑 / 重装系统

vault 只在本机，需要手动拷贝一份过去。没有它无法编译本项目。