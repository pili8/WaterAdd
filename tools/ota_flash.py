#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Water Add 编译 / OTA 烧录（ESP8266 / D1 mini）

规则：**默认只编译，不烧录。** 只有明确加 --flash 才会 OTA（用户要求："我让你烧录的时候才烧"）。

用法（在项目根目录执行）：
  python tools/ota_flash.py                      # 只编译（打印体积/内存检查），不烧
  python tools/ota_flash.py --flash              # 编译 + OTA 上传 + 等重启 + 验证
  python tools/ota_flash.py --flash -i 192.168.8.143   # 指定设备 IP
  python tools/ota_flash.py --scan               # 只找设备（按网页标题 Water Add），不编译不烧
  python tools/ota_flash.py --flash --no-build -f build/old-fw/out/esp_Net-5.0-20250425.ino.bin   # 烧指定 bin（旧固件对照实验），不编译

要点（都是实际踩过的坑）：
  1. ESP8266 的 ArduinoOTA 用 UDP 8266 收握手，设备再主动 TCP 连回电脑。
     TCP 8266 本来就不监听 —— "connection refused" 是正常现象，不要用它判断 OTA 是否可用。
     判断方法只有一个：直接发握手，espota 回 "No Answer" 才是真的没起来。
  2. 密码从 config.h 的 OTA_PASSWORD 读取，不进命令行历史，不打印。
  3. 本机装了 Tailscale 时，192.168.8.0/24 的路由会被它抢走（metric 5 < 网卡 281）。
     所有探测和握手必须绑定局域网 IP（默认自动选 192.168.8.20，可用 -I 覆盖）。tools/espota.py
     是修过的版本：会按 -I 绑定 UDP/TCP 套接字，绕开路由劫持。
  4. 设备侧 OTA 服务只在 WiFi 连上后才启动；v4.8.1 起连晚了会在 loop 里补启动。
     老固件若握手 "No Answer"：断电重上电，等 30 秒再试。
  5. Windows 防火墙需允许 python 入站（设备要连回电脑的临时端口）。本机已放行。
"""
import argparse, os, re, socket, subprocess, sys, time, random, urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_IP = '192.168.8.143'
DEFAULT_HOST = '192.168.8.20'
BIN = os.path.join(ROOT, 'build', 'cli', 'WaterAdd.ino.bin')
ESPOTA = os.path.join(ROOT, 'tools', 'espota.py')
ARDUINO_CLI = r'C:\Users\Gm\AppData\Local\Programs\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe'
FQBN = 'esp8266:esp8266:d1_mini'
VAULT = r'D:\AI\AiPC\vault'          # 密钥目录（仓库外）：WaterAdd.h + _shared.h
VAULT_HDR = os.path.join(VAULT, 'WaterAdd.h')
NEW_MARKERS = ['id="tbBtn"', 'id="live"', 'cfWater']   # v4.8 页面特征，用于确认烧录成功


def read_password():
    p = VAULT_HDR
    if not os.path.exists(p):
        sys.exit(f'找不到 {p}（密钥目录里的本项目配置，见 D:\\AI\\AiPC\\vault\\README.md）')
    m = re.search(r'#define\s+OTA_PASSWORD\s+"([^"]*)"', open(p, encoding='utf-8', errors='ignore').read())
    if not m:
        sys.exit(f'{p} 里没有 #define OTA_PASSWORD "..."')
    return m.group(1)


def lan_ip(device_ip, override=None):
    """电脑在设备所在网段的局域网 IP：优先 -I 指定；否则用 UDP 选路法取该网段的源地址。"""
    if override:
        return override
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.bind(('0.0.0.0', 0))
        # 先试默认 LAN 地址是否就在设备网段
        dev_net = device_ip.rsplit('.', 1)[0]
        if DEFAULT_HOST.startswith(dev_net + '.'):
            return DEFAULT_HOST
        s.connect((device_ip, 8266))
        return s.getsockname()[0]
    finally:
        s.close()


def tcp_open(ip, port, host, timeout=1.0):
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM); s.settimeout(timeout)
    try:
        s.bind((host, 0)); s.connect((ip, port)); return True
    except Exception:
        return False
    finally:
        s.close()


def scan(host, device_ip):
    """在设备网段找网页标题为 Water Add 的设备（TCP 80），必须绑定局域网 IP。"""
    import concurrent.futures
    net = device_ip.rsplit('.', 1)[0]
    ips = [f'{net}.{i}' for i in range(1, 255)]
    found = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=128) as ex:
        for ip, ok in zip(ips, ex.map(lambda ip: tcp_open(ip, 80, host, 0.6), ips)):
            if not ok:
                continue
            try:
                html = urllib.request.urlopen(f'http://{ip}/', timeout=4).read().decode('utf-8', 'ignore')
                if '<title>Water Add' in html:
                    found.append((ip, 'v4.8+' if 'id="tbBtn"' in html else '旧版', len(html)))
            except Exception:
                pass
    return found


def build():
    cli = ARDUINO_CLI if os.path.exists(ARDUINO_CLI) else 'arduino-cli'
    if not os.path.exists(VAULT_HDR):
        sys.exit(f'找不到 {VAULT_HDR}（密钥目录，见 D:\\AI\\AiPC\\vault\\README.md）')
    # 密钥目录用 compiler.*.extra_flags 注入头文件搜索路径（arduino-cli 的 FQBN 里塞不了 -I，
    # build.extra_flags 会被平台定义整体覆盖，只有 compiler.*.extra_flags 是追加）
    inc = '-I' + VAULT.replace('\\', '/')
    cmd = [cli, 'compile', '--fqbn', FQBN,
           '--build-property', f'compiler.cpp.extra_flags={inc}',
           '--build-property', f'compiler.c.extra_flags={inc}',
           '--build-path', os.path.join(ROOT, 'build', 'cli'), '--warnings', 'all', ROOT]
    print('>> 编译：', ' '.join(cmd))
    r = subprocess.run(cmd, capture_output=True, text=True, encoding='utf-8', errors='replace')
    tail = (r.stdout + r.stderr)
    for line in tail.splitlines():
        if any(k in line for k in ('Sketch uses', 'Global variables', 'IRAM', 'error', 'undefined reference')):
            print('  ', line.strip())
    if r.returncode != 0:
        sys.exit(f'编译失败（exit {r.returncode}）')


def verify(ip, pw):
    print('>> 等待设备重启...')
    for _ in range(30):
        time.sleep(3)
        try:
            html = urllib.request.urlopen(f'http://{ip}/', timeout=5).read().decode('utf-8', 'ignore')
            ok = all(m in html for m in NEW_MARKERS)
            print(f'   设备已回来：页面 {len(html)} 字节，新固件特征：{"✓ 全部命中" if ok else "未命中（可能烧的是旧 bin）"}')
            try:
                import json
                st = json.loads(urllib.request.urlopen(f'http://{ip}/state?token={pw}', timeout=5).read().decode('utf-8'))
                print(f'   /state: heap={st.get("heap")} B, yzuv={st.get("yzuv")}, phase={st.get("phase")!r}, fault={st.get("fault")}')
                m = re.search(r'#define\s+FW_VERSION\s+"([^"]+)"', open(os.path.join(ROOT, 'WaterAdd.ino'), encoding='utf-8', errors='ignore').read())
                src_ver = m.group(1) if m else '?'
                print(f'   版本：设备 {st.get("ver")} / 源码 {src_ver}  ' + ('✓ 一致' if st.get("ver") == src_ver else '✗ 不一致（烧的不是当前源码编译的？）'))
            except Exception as e:
                print('   /state 读取失败：', e)
            return ok
        except Exception:
            pass
    print('   设备 90 秒内没有回来 —— 若 USB 还连着，看一下串口/ boot 是否正常。')
    return False


def ping_ok(ip):
    """Windows ping 一次；回包行含 TTL= 即为通（ESP8266 的 LWIP 默认响应 ICMP）。"""
    try:
        r = subprocess.run(['ping', '-n', '1', '-w', '1000', ip], capture_output=True, text=True, encoding='gbk', errors='replace', timeout=5)
        return 'TTL=' in (r.stdout or '')
    except Exception:
        return False


def verify_plain(ip, pw):
    """烧的不是当前源码（如旧固件对照实验）：用 ping 等设备回来，HTTP 只作参考，不作成败判据。"""
    print('>> 等待设备重启（ping 探测，最多 60 秒）...')
    got = 0
    for _ in range(60):
        time.sleep(1)
        got = got + 1 if ping_ok(ip) else 0
        if got >= 3:
            break
    if got < 3:
        print('   设备 60 秒内没有 ping 通 —— 若 USB 还连着，看一下串口；否则检查它是否连上了 WiFi。')
        return False
    print('   设备已回来（ping 通）。')
    try:
        html = urllib.request.urlopen(f'http://{ip}/', timeout=5).read().decode('utf-8', 'ignore')
        ok = all(m in html for m in NEW_MARKERS)
        print(f'   HTTP 页面 {len(html)} 字节，新固件特征：{"✓ 全部命中" if ok else "未命中（烧的是旧固件，符合预期）"}')
    except Exception:
        print('   HTTP 无响应（旧固件可能没有网页服务，符合预期）。')
    return True


def main():
    ap = argparse.ArgumentParser(description='Water Add 编译 / OTA 烧录（默认只编译，--flash 才烧）')
    ap.add_argument('-i', '--ip', default=DEFAULT_IP, help=f'设备 IP（默认 {DEFAULT_IP}）')
    ap.add_argument('-I', '--host', default=None, help='电脑局域网 IP（默认自动，Tailscale 环境下会选 192.168.8.20）')
    ap.add_argument('-f', '--file', default=BIN, help='固件 bin（默认 build/cli/WaterAdd.ino.bin）')
    ap.add_argument('--scan', action='store_true', help='只找设备，不编译不烧')
    ap.add_argument('--build', action='store_true', help='已废弃：默认总会编译（保留兼容）')
    ap.add_argument('--no-build', action='store_true', help='不编译，直接烧 -f 指定的 bin（如烧旧固件做对照实验；验证改为 ping）')
    ap.add_argument('--flash', action='store_true', help='编译后执行 OTA 烧录（不加则只编译）')
    a = ap.parse_args()
    host = lan_ip(a.ip, a.host)
    print(f'电脑局域网 IP：{host}   设备：{a.ip}')
    if a.scan:
        for ip, ver, n in scan(host, a.ip):
            print(f'  找到 {ip}  {ver}  页面 {n} 字节')
        return
    if not a.no_build:
        build()
    if not a.flash:
        print(f'>> 已编译，未烧录：{a.file}  {os.path.getsize(a.file)} 字节\n   要烧录请加 --flash')
        return
    age = int(time.time() - os.path.getmtime(a.file))
    print(f'固件：{a.file}  {os.path.getsize(a.file)} 字节  （{age} 秒前编译）')
    if age > 6 * 3600:
        print('   提示：bin 超过 6 小时，确认是最新的（或加 --build）')
    pw = read_password()
    cmd = [sys.executable, ESPOTA, '-i', a.ip, '-I', host, '-p', '8266', '-P', str(random.randint(20000, 60000)), '-a', pw, '-f', a.file, '-r']
    print('>> 发送 OTA 握手并上传（UDP 8266 → 设备回连电脑）...')
    t0 = time.time()
    try:
        r = subprocess.run(cmd, capture_output=True, text=True, encoding='utf-8', errors='replace', timeout=240)
    except subprocess.TimeoutExpired:
        sys.exit('   超时：设备没有回应握手。老固件请断电重上电，等 30 秒再试。')
    out = (r.stdout + '\n' + r.stderr).replace(pw, '***')
    last = [l for l in out.splitlines() if l.strip()][-3:]
    for l in last:
        print('  ', l.strip()[:160])
    if r.returncode != 0 or ('Result: OK' not in out and '100% Done' not in out):
        if 'No Answer' in out:
            sys.exit('   设备没有回应 OTA 握手：它上面没有运行 OTA 服务（老固件开机 45 秒内没连上 WiFi）。断电重上电后重试；v4.8.1+ 不再有此问题。')
        sys.exit(f'   烧录失败（exit {r.returncode}）')
    if 'Result: OK' not in out:
        print('   上传已到 100%（设备未回显 Result 行），以后续验证为准')
    print(f'   上传完成，用时 {time.time() - t0:.0f} 秒')
    ok = verify_plain(a.ip, pw) if a.no_build else verify(a.ip, pw)
    sys.exit(0 if ok else 2)


if __name__ == '__main__':
    try:
        sys.stdout.reconfigure(encoding='utf-8')
    except Exception:
        pass
    main()
