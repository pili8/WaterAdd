# -*- coding: utf-8 -*-
# 雷达测试固件采样器：每秒读取 /?token= 页面，记录时间、上拉电平、去上拉电平、触发次数、判定
import re, sys, time, urllib.request, pathlib
sys.stdout.reconfigure(encoding='utf-8')
PW = re.search(r'#define\s+OTA_PASSWORD\s+"([^"]*)"', open(r'D:\AI\AiPC\ESP\WaterAdd\config.h', encoding='utf-8', errors='ignore').read()).group(1)
URL = f'http://192.168.8.143/?token={PW}'
LOG = pathlib.Path(r'D:\AI\AiPC\ESP\WaterAdd\build\probe_log.csv')
duration = int(sys.argv[1]) if len(sys.argv) > 1 else 480
# 1) 等设备上线（最多 120 秒）
t0 = time.time()
while time.time() - t0 < 120:
    try:
        urllib.request.urlopen(URL, timeout=3).read(); print(f'device online at {time.strftime("%H:%M:%S")}'); break
    except Exception:
        time.sleep(2)
else:
    print('device offline for 120s'); sys.exit(1)
# 2) 采样
LOG.write_text('time,pull,nopull,trig,verdict\n', encoding='utf-8')
end = time.time() + duration; n = 0; miss = 0
print(f'sampling {duration}s -> {LOG}')
while time.time() < end:
    try:
        h = urllib.request.urlopen(URL, timeout=4).read().decode('utf-8', 'ignore')
        txt = re.sub(r'<[^>]+>', ' ', h)
        g = lambda pat: (re.search(pat, txt).group(1) if re.search(pat, txt) else '?')
        pull = g(r'上拉时电平：\s*(HIGH|LOW)'); nopull = g(r'去上拉电平：\s*(HIGH|LOW)'); trig = g(r'触发次数：\s*(\d+)')
        verdict = g(r'(IDLE LOW[^<\n]*|FLOATING[^<\n]*|DRIVEN HIGH[^<\n]*|normal)')
        with LOG.open('a', encoding='utf-8') as f: f.write(f'{time.strftime("%H:%M:%S")},{pull},{nopull},{trig},{verdict}\n')
        n += 1
    except Exception:
        miss += 1
        with LOG.open('a', encoding='utf-8') as f: f.write(f'{time.strftime("%H:%M:%S")},ERR,ERR,ERR,\n')
    time.sleep(1)
print(f'done: {n} samples, {miss} missed -> {LOG}')
