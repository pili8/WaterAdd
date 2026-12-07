// =====================================================================
//  网页控制（v4.3.0 起为固件常驻功能，全部代码在本文件内）
//
//  页面功能（UI 参照 lan_ctrl 设计体系：深色卡片 + 瓦片 + 应用内解锁）：
//    ① 设备状态：加热灯（KEY22）/ 水壶在位 / 壶中存水，每 500ms 刷新
//    ② 舵机标定：滑块 / 微调 / 数值输入 / 预设快捷键（复位·放水·深压，值从固件注入）
//    ③ 设备控制：放水（不加热）/ 接水+加热（档位1~10，显示折算秒数）/ 停止
//
//  访问方式：设备上电连家里 WiFi，OLED 显示本机 IP，手机同一局域网
//  浏览器打开该 IP；WiFi 连不上时自动开热点 WaterAdd（密码 wateradd）。
//
//  登录验证（token 方式）：控制接口 /set /cmd /stop /state 必须携带
//  token 参数（= config.h 的 OTA_PASSWORD）。页面本身是公开外壳，
//  首次打开弹出应用内样式化解锁卡；验证通过后 token 存 localStorage，
//  一次解锁长期有效；也支持 URL 带 ?token= 直达（自动存入并从地址栏抹掉）。
// =====================================================================

// 网页模板（存于 Flash；0/115/160/36 在请求时替换为当前标定值）
static const char DEBUG_PAGE[] PROGMEM = R"=====(
<!DOCTYPE html><html lang="zh"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no">
<title>Water Add</title><style>
:root{--bg:#FBFAF7;--card:#FFF;--cm:#F0EDE6;--txt:#1F1B17;--txt2:#4A4440;--txt3:#8A847C;--bd:#E5E0D8;--bd2:#D0CABC;--blue:#0061A4;--bs:#E0EDF7;--red:#C2410C;--rs:#FDEBE5;--warn:#B45309;--ws:#FEF3C7;--grn:#15803D;--gs:#E5F8EC;--sw:#C4BEB4;--sh:0 1px 2px rgba(31,27,23,.05)}
body.dark{--bg:#15130F;--card:#1E1B16;--cm:#282420;--txt:#EDEAE4;--txt2:#B5AFA5;--txt3:#7A746A;--bd:#333028;--bd2:#454136;--blue:#6AB4E8;--bs:rgba(106,180,232,.14);--red:#FF8A7A;--rs:rgba(255,138,122,.14);--warn:#F5A623;--ws:rgba(245,166,35,.14);--grn:#5BC98A;--gs:rgba(91,201,138,.14);--sw:#454136;--sh:0 1px 2px rgba(0,0,0,.3)}
*{margin:0;padding:0;box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html{font-size:15px}
body{background:var(--bg);color:var(--txt);font-family:-apple-system,'PingFang SC','Segoe UI',sans-serif;font-size:13.5px;line-height:1.55;padding:0 16px 60px;max-width:440px;margin:0 auto;transition:background .25s,color .25s}
.hd{padding:20px 4px 14px;display:flex;align-items:center;justify-content:space-between}
.hd .t{font-size:1.25em;font-weight:700}
.hd-r{display:flex;align-items:center;gap:12px}
.hd .live{display:flex;align-items:center;gap:4px;font-size:.72em;color:var(--txt2)}
.dot{width:7px;height:7px;border-radius:50%;background:var(--grn)}
.tb{width:38px;height:38px;border-radius:10px;border:1px solid var(--bd);background:var(--card);cursor:pointer;display:flex;align-items:center;justify-content:center;font-size:16px;color:var(--txt2)}
.stats{display:grid;grid-template-columns:1fr 1fr 1fr;gap:8px;margin-bottom:12px}
.st{background:var(--card);border:1px solid var(--bd);border-radius:8px;padding:10px 6px 8px;text-align:center;transition:color .3s,border-color .3s}
.st svg{width:30px;height:30px;margin-bottom:6px}
.st svg path{fill:none;stroke:var(--txt3);stroke-width:1.8;stroke-linecap:round;stroke-linejoin:round;transition:all .3s}
.st .v{font-size:.8em;font-weight:700;color:var(--txt3)}
.st .l{font-size:.62em;color:var(--txt3);margin-top:2px}

.st.on svg path{fill:var(--ac);stroke:var(--ac)}
.st.on svg.ico-lined .k-body{fill:var(--ac);stroke:var(--ac);stroke-width:1}
.st.on svg.ico-lined .k-hd{fill:none;stroke:var(--ac);stroke-width:2.4}
.st.on svg.ico-lined .k-lid{fill:none;stroke:var(--ac);stroke-width:2.2;stroke-linecap:round}
.st.on .v{color:var(--ac)}
.card{background:var(--card);border:1px solid var(--bd);border-radius:12px;padding:16px;margin-bottom:12px;box-shadow:var(--sh)}
.ch{display:flex;justify-content:space-between;margin-bottom:12px;padding-bottom:10px;border-bottom:1px solid var(--bd)}
.ch .t{font-size:.88em;font-weight:700}
.ch .s{font-size:.7em;color:var(--txt3)}
.lvl{display:flex;align-items:baseline;justify-content:center;gap:5px;padding:4px 0 10px}
.svtag{font-size:.55em;color:var(--txt3);font-weight:400;margin-left:3px;vertical-align:middle}
.lvl .n{font-size:2.4em;font-weight:800;letter-spacing:-.03em;line-height:1}
.lvl em{font-style:normal;font-size:.85em;color:var(--txt2);font-weight:600}
.lvl .i{font-size:.74em;color:var(--txt2)}
input[type=range]{width:100%;height:28px;accent-color:var(--blue);-webkit-appearance:none;background:transparent}
input[type=range]::-webkit-slider-runnable-track{height:4px;border-radius:2px;background:var(--bd2)}
input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:20px;height:20px;border-radius:50%;background:var(--card);border:2px solid var(--blue);box-shadow:0 1px 4px rgba(0,0,0,.2);margin-top:-8px}
.btn{border:1px solid var(--bd);cursor:pointer;border-radius:8px;font-family:inherit;font-weight:600;font-size:.84em;min-height:44px;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:1px;transition:all .15s;background:var(--card);color:var(--txt)}
.btn:active{background:var(--cm);transform:scale(.97)}
.btn .bs{font-weight:400;font-size:.62em;color:var(--txt2)}
.bp{background:var(--blue);border-color:var(--blue);color:#fff}
.bw{background:var(--warn);border-color:var(--warn);color:#fff}
.bd2{background:var(--red);border-color:var(--red);color:#fff}
.bsb{background:var(--bs);border-color:transparent;color:var(--blue)}
.bsr{background:var(--rs);border-color:transparent;color:var(--red)}
.bs2{min-height:36px;padding:6px 14px;border-radius:6px;font-size:.78em;flex-direction:row;gap:6px}
.bl{width:100%}
.acts{display:grid;grid-template-columns:1fr 1fr 1fr;gap:8px;margin-top:12px}
.sect{background:var(--card);border:1px solid var(--bd);border-radius:12px;margin-bottom:12px;box-shadow:var(--sh);overflow:hidden}
.sh2{display:flex;align-items:center;padding:14px 16px;cursor:pointer;gap:10px}
.sh2:active{background:var(--cm)}
.sh2 .ic{width:34px;height:34px;border-radius:8px;display:flex;align-items:center;justify-content:center;font-size:15px;flex-shrink:0}
.sh2 .if{flex:1;min-width:0}
.sh2 .nm{font-size:.86em;font-weight:700}
.sh2 .ds{font-size:.66em;color:var(--txt3)}
.sh2 .cv{color:var(--txt3);font-size:12px;transition:transform .2s}
.sect.open .sh2 .cv{transform:rotate(180deg)}
.sb{display:none;border-top:1px solid var(--bd);padding:0 16px 16px}
.sect.open .sb{display:block}
.row{display:flex;align-items:center;justify-content:space-between;padding:12px 0}
.row+.row{border-top:1px solid var(--bd)}
.row .lb{font-size:.84em;font-weight:500}
.row .lb small{display:block;font-size:.66em;color:var(--txt2);font-weight:400;margin-top:1px}
.sw{width:44px;height:26px;border-radius:13px;background:var(--sw);cursor:pointer;position:relative;transition:background .2s;flex-shrink:0}
.sw::after{content:'';position:absolute;top:2px;left:2px;width:22px;height:22px;border-radius:50%;background:#fff;box-shadow:0 1px 3px rgba(0,0,0,.25);transition:left .2s}
.sw.on{background:var(--grn)}
.sw.on::after{left:20px}
.seg{display:flex;background:var(--cm);border-radius:6px;padding:2px;gap:2px}
.sg{flex:1;padding:6px 4px;border-radius:5px;border:none;background:transparent;color:var(--txt2);font-family:inherit;font-size:.72em;font-weight:600;text-align:center;cursor:pointer;transition:all .2s;white-space:nowrap}
.sg.act{background:var(--card);color:var(--txt);box-shadow:0 1px 3px rgba(0,0,0,.1)}
.ig{display:flex;gap:8px;align-items:flex-end}
.if2{flex:1;text-align:center}
.if2 .fl{font-size:.64em;color:var(--txt3);margin-bottom:4px;font-weight:500}
input[type=number]{background:var(--card);color:var(--txt);border:1px solid var(--bd2);border-radius:6px;padding:8px 6px;text-align:center;font-family:inherit;font-size:1.05em;font-weight:600;width:100%;outline:none;transition:border-color .2s;-moz-appearance:textfield}
input[type=number]::-webkit-inner-spin-button{-webkit-appearance:none}
input[type=number]:focus{border-color:var(--blue)}
.tmrow{display:flex;align-items:center;justify-content:flex-end;margin:2px 0 6px}
.tmrow input[type=time]{background:var(--card);color:var(--txt);border:1.5px solid var(--bd2);border-radius:9px;padding:6px 10px;font-family:inherit;font-size:1.15em;font-weight:700;text-align:center;outline:none;letter-spacing:.03em;font-variant-numeric:tabular-nums;width:204px;box-sizing:border-box}
.tmrow input[type=time]:focus{border-color:var(--blue)}
.tmrow input{width:56px}
.fold{border-top:1px solid var(--bd);margin-top:12px;padding-top:10px}
.fold-hd{display:flex;align-items:center;justify-content:space-between;cursor:pointer;padding:2px 0 6px}
.fold-t{font-size:.78em;font-weight:600;color:var(--txt2);display:flex;flex-direction:column;gap:1px}
.fold-t small{font-size:.8em;color:var(--txt3);font-weight:400}
.fold-cv{font-size:.7em;color:var(--txt3);transition:transform .2s}
.fold.open .fold-cv{transform:rotate(180deg)}
.fold-bd{display:none;padding-top:6px}
.fold.open .fold-bd{display:block}
.fold-tip{text-align:center;color:var(--txt3);font-size:.62em;margin-top:8px}
.logs{font-family:Menlo,Consolas,monospace;font-size:.64em;color:var(--txt2);line-height:2;background:var(--bg);border-radius:6px;padding:10px 12px;height:126px;max-height:126px;overflow-y:auto;border:1px solid var(--bd);white-space:pre-wrap}
/* OLED 镜像 */
.mirror{background:var(--card);border:1px solid var(--bd);border-radius:12px;padding:14px 16px 12px;margin-bottom:12px;box-shadow:var(--sh)}
.mh{display:flex;align-items:center;justify-content:space-between;margin-bottom:10px}
.mh .t{font-size:.86em;font-weight:700;display:flex;align-items:center;gap:8px}
.mh .t .dot{width:6px;height:6px;border-radius:50%;background:var(--grn);box-shadow:0 0 6px var(--grn)}
.mh .t .dot.off{background:var(--txt3);box-shadow:none}
.live-grid{display:grid;grid-template-columns:1fr 1fr 1fr;gap:8px}
/* 模拟按键 KEY1/KEY2 */
.subttl{text-align:center;font-size:.66em;color:var(--txt2);margin-bottom:9px;font-weight:600}
.subttl span{color:var(--txt3);font-weight:400;font-size:.92em}
.keyrow{display:flex;gap:12px;justify-content:center;align-items:center;margin-bottom:8px}
.keybtn{width:100px;height:58px;border-radius:14px;border:2px solid var(--bd2);background:linear-gradient(145deg,var(--card) 0%,var(--cm) 100%);color:var(--txt);display:flex;flex-direction:column;align-items:center;justify-content:center;gap:0;cursor:pointer;user-select:none;-webkit-user-select:none;touch-action:none;transition:all .12s;font-family:inherit;box-shadow:0 3px 6px rgba(31,27,23,.12),inset 0 1px 0 rgba(255,255,255,.3)}
.keybtn .kn{font-size:.78em;font-weight:800}
.keybtn .kd{font-size:.56em;color:var(--txt2)}
.keybtn .kl{font-size:.5em;color:var(--txt3)}
.keybtn.down{background:var(--bs);border-color:var(--blue);transform:translateY(2px);box-shadow:0 1px 3px rgba(31,27,23,.08),inset 0 1px 2px rgba(0,0,0,.1)}
.sep{border-top:1px solid var(--bd);margin:14px 0 10px}
/* 底部功能区 */
.fnrow{display:grid;grid-template-columns:1fr 1fr;gap:10px;margin-top:14px;padding-top:12px;border-top:1px solid var(--bd)}
.fnitem{display:flex;align-items:center;justify-content:space-between;gap:6px;background:var(--cm);border:1px solid var(--bd);border-radius:8px;padding:9px 10px;min-width:0;overflow:hidden}
.fnlbl{font-size:.72em;font-weight:600;line-height:1.2;min-width:0;flex:1}
.fnlbl small{display:block;font-size:.62em;color:var(--txt3);font-weight:400;margin-top:2px;line-height:1.35}
.fnbtn{border:1px solid var(--bd2);background:linear-gradient(145deg,var(--card) 0%,var(--cm) 100%);border-radius:8px;padding:0 10px;min-height:32px;font-family:inherit;font-size:.7em;font-weight:700;color:var(--txt);cursor:pointer;white-space:nowrap;box-shadow:0 2px 4px rgba(31,27,23,.1);transition:all .12s;flex-shrink:0}
.fnbtn:active{transform:translateY(1px);box-shadow:0 1px 2px rgba(31,27,23,.08)}
.lg3{display:grid;grid-template-columns:1fr 1fr 1fr;gap:8px;margin-top:10px}
.live-left{grid-column:span 2;display:flex;flex-direction:column;align-items:center;justify-content:center;background:var(--card);border:1px solid var(--bd);border-radius:8px;padding:7px;min-height:0}
#oled{width:100%;display:block;margin:0 auto;border-radius:4px;background:#000;border:none}
/* 舵机实时角度卡 */
.soundrow{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin-top:10px;padding-top:10px;border-top:1px solid var(--bd)}
.soundrow .fnitem{display:flex;align-items:center;justify-content:space-between;gap:6px;background:var(--card);border:1px solid var(--bd);border-radius:8px;padding:10px 11px;min-width:0}
.soundrow .fnico{width:17px;height:17px;flex:0 0 17px;fill:var(--txt2);color:var(--txt2);transition:fill .2s,color .2s}
.soundrow .fnitem:has(.sw:not(.on)) .fnico{fill:var(--bd2);color:var(--bd2)}
.soundrow .fnitem:has(.sw:not(.on)) .fnlbl{color:var(--txt3)}
.soundrow .fnlbl{font-size:.72em;font-weight:600;line-height:1.2;min-width:0;flex:1}
.soundrow .fnlbl small{display:block;font-size:.62em;color:var(--txt3);font-weight:400;margin-top:2px}
.stopbtn{width:100%;margin-top:10px;min-height:40px;border-radius:9px;border:1px solid rgba(194,65,12,.3);background:var(--rs);color:var(--red);font-family:inherit;font-size:.8em;font-weight:600;cursor:pointer;transition:all .12s}
.stopbtn:active{background:#fbd9cf;transform:translateY(1px)}
.sv-mini{display:flex;flex-direction:column;align-items:center;justify-content:center;padding:6px 2px;gap:1px}
.sv-mini .sv-svg{width:78px;height:78px;margin-bottom:2px}
.sv-mini .v{font-size:.8em;font-weight:700;color:var(--blue)}
.sv-mini .l{font-size:.62em;color:var(--txt3);margin-top:2px}






.sv{font-size:2.4em;font-weight:800;text-align:center;letter-spacing:-.03em;padding:2px 0 8px}
.adj{display:grid;grid-template-columns:repeat(6,1fr);gap:5px;margin-top:10px}
.adj3{display:grid;grid-template-columns:repeat(3,1fr);gap:5px;margin-top:6px}
.adj .btn,.adj3 .btn{min-height:34px;padding:2px 4px;font-size:.72em;border-radius:6px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.pin-o{position:fixed;inset:0;background:rgba(0,0,0,.5);z-index:100;display:flex;align-items:center;justify-content:center}
.pin-m{background:var(--card);border:1px solid var(--bd);border-radius:14px;padding:24px;width:300px;text-align:center}
.pin-m h3{font-size:1em;margin-bottom:16px;font-weight:500}
.pin-i{background:var(--cm);color:var(--txt);border:1px solid var(--bd);border-radius:8px;padding:10px;font-size:1.1em;width:100%;text-align:center;letter-spacing:4px;outline:none}
.pin-i:focus{border-color:var(--blue)}
.pin-i.error{border-color:var(--red);animation:shk .3s}
@keyframes shk{0%,100%{transform:translateX(0)}25%{transform:translateX(-4px)}75%{transform:translateX(4px)}}
.pin-b{display:flex;gap:10px;margin-top:14px}
.pin-b .btn{flex:1;min-height:42px}
.cf-o{position:fixed;inset:0;background:rgba(0,0,0,.5);z-index:100;display:none;align-items:center;justify-content:center}
.cf-m{background:var(--card);border:1px solid var(--bd);border-radius:14px;padding:24px;width:300px;text-align:center}
.cf-m h3{font-size:1em;margin-bottom:8px;font-weight:600}
.cf-m p{font-size:.74em;color:var(--txt2);margin-bottom:16px;line-height:1.6}
.cf-b{display:flex;gap:10px}
.cf-b .btn{flex:1;min-height:42px}
.toast{position:fixed;top:20px;left:50%;transform:translateX(-50%);background:var(--card);border:1px solid var(--bd);border-radius:10px;padding:10px 20px;font-size:.86em;z-index:200;max-width:90vw}
.tok{border-color:var(--grn);color:var(--grn)}
.ter{border-color:var(--red);color:var(--red)}
</style></head><body>
<div class="pin-o" id="gate">
<div class="pin-m">
<h3>&#128274; Water Add</h3>
<input type="password" class="pin-i" id="pw" placeholder="密码" autofocus>
<div class="pin-b">
<button class="btn" onclick="pw.value=''">清除</button>
<button class="btn bp" onclick="login()">解锁</button>
</div>
</div></div>
<div id="app" style="display:none">
<div class="hd">
<div class="t">Water Add</div>
<div class="hd-r">
<div class="live"><div class="dot"></div>在线</div>
<button class="tb" onclick="toggleTheme()" id="tBtn">&#9728;&#65039;</button>
</div>
</div>

<!-- 实时监视：OLED 镜像(2列) + 舵机(1列) + 状态三格，全部统一灰边白底 -->
<div class="card">
<div class="ch"><span class="t"><span class="dot" id="m_dot" style="display:inline-block;width:6px;height:6px;border-radius:50%;background:var(--grn);margin-right:6px"></span>&#128250; 实时监视</span></div>
<div class="live-grid">
<div class="live-left">
<canvas id="oled" width="256" height="128"></canvas>
</div>
<div class="st sv-mini">
<svg class="sv-svg" viewBox="0 0 56 56">
<path d="M 10 28 A 18 18 0 0 1 46 28" fill="none" stroke="var(--txt3)" stroke-width="1.5" stroke-dasharray="2,3"/>
<rect x="16" y="36" width="24" height="14" rx="2.5" fill="var(--cm)" stroke="var(--txt3)" stroke-width="1"/>
<rect x="10" y="39" width="5" height="5" rx="1" fill="var(--cm)" stroke="var(--txt3)" stroke-width=".5"/>
<rect x="41" y="39" width="5" height="5" rx="1" fill="var(--cm)" stroke="var(--txt3)" stroke-width=".5"/>
<rect x="23" y="28" width="10" height="10" fill="var(--cm)" stroke="var(--txt3)" stroke-width=".5"/>
<circle cx="28" cy="28" r="4" fill="#fff" stroke="var(--txt2)" stroke-width="1.5"/>
<line id="svArm" x1="28" y1="28" x2="28" y2="8" stroke="var(--blue)" stroke-width="3" stroke-linecap="round"/>
<circle cx="28" cy="28" r="2" fill="var(--blue)"/>
</svg>
<div class="v"><span id="svDeg">--</span>&deg;<span class="svtag">舵机</span></div>
</div>
</div>
<div class="lg3">
<div class="st" id="g_heat" style="--ac:var(--red)"><svg viewBox="0 0 24 24"><path d="M8.5 14.5A2.5 2.5 0 0 0 11 12c0-1.38-.5-2-1-3-1.072-2.143-.224-4.054 2-6 .5 2.5 2 4.9 4 6.5 2 1.6 3 3.5 3 5.5a7 7 0 1 1-14 0c0-1.153.433-2.294 1-3a2.5 2.5 0 0 0 2.5 2.5z"/></svg><div class="v" id="v_heat">--</div><div class="l">加热灯</div></div>
<div class="st" id="g_kettle" style="--ac:var(--grn)"><svg class="ico-lined" viewBox="0 0 24 24"><g transform="translate(-1.1 -1.0) scale(1.09)"><path class="k-body" d="M4 7.4c0-.9.7-1.6 1.6-1.6h9.8c.9 0 1.6.7 1.6 1.6v7c0 3.1-2.5 5.6-5.6 5.6h-1.8C6.5 20 4 17.5 4 14.4z"/><path class="k-hd" d="M17.4 10.2h1.2c1.6 0 2.8 1.2 2.8 2.8s-1.2 2.8-2.8 2.8h-1.2"/><path class="k-lid" d="M9 4.4h4"/></g></svg><div class="v" id="v_kettle">--</div><div class="l">水壶</div></div>
<div class="st" id="g_yzuv" style="--ac:var(--blue)"><svg viewBox="0 0 24 24"><path d="M12 22a7 7 0 0 0 7-7c0-2-1-3.9-3-5.5s-3.5-4-4-6.5c-.5 2.5-2 4.9-4 6.5C6 11.1 5 13 5 15a7 7 0 0 0 7 7z"/></svg><div class="v" id="v_yzuv">--</div><div class="l">存水</div></div>
</div>
<div class="soundrow">
<div class="fnitem">
<svg class="fnico" viewBox="0 0 24 24"><path d="M11 5.5 6.5 9H3v6h3.5L11 18.5z"/><path d="M15 9.5a3.5 3.5 0 0 1 0 5" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round"/><path d="M17.8 6.8a7.5 7.5 0 0 1 0 10.4" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round"/></svg><div class="fnlbl">语音播报</div>
<div class="sw on" id="sw_voice" onclick="toggleMute('voice',this)"></div>
</div>
<div class="fnitem">
<svg class="fnico" viewBox="0 0 24 24"><path d="M18 8.5a6 6 0 1 0-12 0c0 6.5-2.5 8.5-2.5 8.5h17S18 15 18 8.5z"/><path d="M13.7 20.5a2 2 0 0 1-3.4 0" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round"/></svg><div class="fnlbl">蜂鸣提示</div>
<div class="sw on" id="sw_beep" onclick="toggleMute('beep',this)"></div>
</div>
</div>
</div>
<div class="card">
<div class="ch"><span class="t">&#128167; 取水烧水</span><span class="s">按键或滑块操作</span></div>

<!-- 快捷操作：模拟真实按键 -->
<div class="subttl">快捷操作 <span>短按停止 / 双击接水 / 长按烧水</span></div>
<div class="keyrow">
<button class="keybtn" id="wk1"><span class="kn">KEY1</span><span class="kd">低档</span><span class="kl">4档</span></button>
<button class="keybtn" id="wk2"><span class="kn">KEY2</span><span class="kd">高档</span><span class="kl">8档</span></button>
</div>

<div class="sep"></div>
<div class="subttl" style="margin-top:2px">精确控制 <span>自选档位</span></div>
<div class="lvl"><span class="n"><span id="lvv">4</span></span><em>档</em><span class="i" id="lvi">&#8776; 14.4 秒</span></div>
<input type="range" id="lv" min="1" max="10" step="1" value="4" oninput="lvd(this.value)">
<div class="acts">
<button class="btn bsb" onclick="cmd(0)">接水<span class="bs">压完自动停</span></button>
<button class="btn" onclick="cmd(2)">只加热<span class="bs">灯亮即抬</span></button>
<button class="btn bw" onclick="cmd(1)">烧水<span class="bs">接水+加热</span></button>
</div>
<button class="stopbtn" onclick="stp()">&#9209; 停止（立即抬起）</button>

<!-- 底部功能区：静音开关 + 雷达点按 -->

</div>
<div class="sect" id="sect_data">
<div class="sh2" onclick="this.parentElement.classList.toggle('open')">
<div class="ic" style="background:var(--gs)">&#128202;</div>
<div class="if"><div class="nm">数据记录</div><div class="ds">烧水统计 &#183; 使用日志</div></div>
<span class="cv">&#9660;</span>
</div>
<div class="sb" style="padding-top:12px">
<div class="stats" style="margin-bottom:8px">
<div class="st"><div class="v" style="color:var(--warn);font-size:.92em" id="b_avg">--</div><div class="l">平均耗时</div></div>
<div class="st"><div class="v" style="color:var(--blue);font-size:.92em" id="b_cnt">--</div><div class="l">烧水次数</div></div>
<div class="st"><div class="v" style="color:var(--grn);font-size:.92em" id="b_ratio">--</div><div class="l">烧水比</div></div>
</div>
<div style="display:flex;justify-content:space-between;align-items:center;gap:8px;margin-bottom:8px">
<span style="font-size:.6em;color:var(--txt3);min-width:0">烧水比 = 烧水时间 &#247; 接水时间 &#183; 越用越准</span>
<a href="javascript:void(0)" style="font-size:.62em;color:var(--txt3);text-decoration:underline;flex-shrink:0" onclick="clearLog()">清除记录</a>
</div>
<div class="logs" id="logbox">加载中...</div>
</div>
</div>
<div class="sect" id="sect_set">
<div class="sh2" onclick="this.parentElement.classList.toggle('open')">
<div class="ic" style="background:var(--bs)">&#9881;&#65039;</div>
<div class="if"><div class="nm">设备设定</div><div class="ds">保存在设备 &#183; 重启不丢失</div></div>
<span class="cv">&#9660;</span>
</div>
<div class="sb" style="padding-top:12px">

<div class="row" style="flex-direction:column;align-items:stretch;gap:8px">
<div class="lb">按键默认档位</div>
<div class="ig">
<div class="if2"><div class="fl">KEY1 低档（默认4）</div><input type="number" id="lvl_low" min="1" max="10" value="4"></div>
<div class="if2"><div class="fl">KEY2 高档（默认8）</div><input type="number" id="lvl_high" min="1" max="10" value="8"></div>
<button class="btn bsb bs2" style="flex:0 0 60px" onclick="saveLevels()">保存</button>
</div>
</div>

<div class="row">
<div class="lb">夜间静音<small>23:00~07:00 语音不播报</small></div>
<div class="sw" id="nm_sw" onclick="this.classList.toggle('on');setNight(this.classList.contains('on')?1:0)"></div>
</div>

<div class="row" style="flex-direction:column;align-items:stretch;gap:6px">
<div class="lb">屏幕倒计时</div>
<div class="seg" style="width:204px;align-self:flex-end">
<button class="sg" id="cs0" onclick="setcnt(0)">同屏</button>
<button class="sg act" id="cs1" onclick="setcnt(1)">分开</button>
</div>
</div>

<div class="row" style="flex-direction:column;align-items:stretch;gap:6px;border-bottom:none">
<div class="row" style="gap:10px;padding-bottom:6px;justify-content:space-between">
<div class="lb" style="flex:0 0 auto;white-space:nowrap">定时烧水</div>
<div class="seg" style="flex:0 0 204px">
<button class="sg act" id="sch_daily" onclick="schMode(1)">每天</button>
<button class="sg" id="sch_once" onclick="schMode(2)">仅一次</button>
<button class="sg" id="sch_off" onclick="schMode(0)">关闭</button>
</div>
</div>
<div class="tmrow"><input type="time" id="sch_time" value="07:00" onchange="schApply()"></div>
</div>

<div style="border-top:1px solid var(--bd);margin-top:8px;padding-top:10px;text-align:right">
<a href="javascript:void(0)" style="font-size:.64em;color:var(--txt3);text-decoration:underline" onclick="cfReset.style.display='flex'">恢复出厂设置</a>
</div>

</div>
</div>
<div class="sect" id="sect_dbg">
<div class="sh2" onclick="this.parentElement.classList.toggle('open')">
<div class="ic" style="background:var(--ws)">&#127918;</div>
<div class="if"><div class="nm">调试 &#183; 标定</div><div class="ds">舵机控制与角度保存</div></div>
<span class="cv">&#9660;</span>
</div>
<div class="sb" style="padding-top:12px">
<div class="sv" id="deg">115&deg;</div>
<input type="range" id="ang" min="0" max="180" step="1" value="115" oninput="go(this.value)">
<div class="adj">
<button class="btn bs2" onclick="rel(-10)">&#8722;10</button>
<button class="btn bs2" onclick="rel(-5)">&#8722;5</button>
<button class="btn bs2" onclick="rel(-1)">&#8722;1</button>
<button class="btn bs2" onclick="rel(1)">+1</button>
<button class="btn bs2" onclick="rel(5)">+5</button>
<button class="btn bs2" onclick="rel(10)">+10</button>
</div>
<div class="adj3">
<button class="btn bs2" id="btnUp" onclick="go(CFG.up)">复位 0&deg;</button>
<button class="btn bs2" id="btnDown" onclick="go(CFG.down)">接水 115&deg;</button>
<button class="btn bs2" id="btnMax" onclick="go(CFG.downmax)">深压 160&deg;</button>
</div>
<div class="fold">
<div class="fold-hd" onclick="this.parentElement.classList.toggle('open')">
<span class="fold-t">保存标定值<small>角度与水量写入设备，重启不丢失</small></span>
<span class="fold-cv">&#9660;</span>
</div>
<div class="fold-bd">
<div class="ig">
<div class="if2"><div class="fl">接水角度（默认115）</div><input type="number" id="sv_down" min="0" max="180" value="115"></div>
<div class="if2"><div class="fl">深压角度（默认160）</div><input type="number" id="sv_max" min="0" max="180" value="160"></div>
<button class="btn bsb bs2" style="flex:0 0 60px" onclick="saveServo()">保存</button>
</div>
<div class="ig" style="margin-top:8px">
<div class="if2"><div class="fl">总接水秒数（默认36）</div><input type="number" id="sv_maxwater" min="10" max="120" value="36"></div>
<button class="btn bsb bs2" style="flex:0 0 60px" onclick="saveMaxWater()">保存</button>
</div>
<div class="fold-tip">甩角度 = 深压角 &#177;3&#176; &#183; 10档=100%=总秒数</div>
</div>
</div>
</div>
</div>
</div>
<div class="cf-o" id="cfReset">
<div class="cf-m">
<h3>&#9888;&#65039; 恢复出厂设置</h3>
<p>舵机角度、按键档位、定时烧水、<br>夜间静音、屏幕样式全部恢复默认<br><br>使用日志和烧水统计不受影响</p>
<div class="cf-b">
<button class="btn" onclick="cfReset.style.display='none'">取消</button>
<button class="btn bd2" onclick="cfReset.style.display='none';doReset()">确认恢复</button>
</div>
</div></div>
<div class="cf-o" id="cfClear">
<div class="cf-m">
<h3>&#9888;&#65039; 清除所有记录</h3>
<p>烧水统计和使用日志将被清空<br>烧水预估将重置为默认值 5 分钟</p>
<div class="cf-b">
<button class="btn" onclick="cfClear.style.display='none'">取消</button>
<button class="btn bd2" onclick="cfClear.style.display='none';doClear()">确认清除</button>
</div>
</div></div>
<script>
var T=localStorage.wa_t||'',cur=0,UW=36,PM=0,CS=1;
var CFG={up:0,down:115,downmax:160,maxwater:36,low:4,high:8,style:1};
function loadCfg(){
  api('/cfg').then(function(r){return r.json()}).then(function(j){
    CFG=j;
    if(btnDown) btnDown.textContent='\u653e\u6c34 '+j.down+'\u00b0';
    if(btnMax)  btnMax.textContent='\u6df1\u538b '+j.downmax+'\u00b0';
    if(sv_down) sv_down.value=j.down;
    if(sv_max)  sv_max.value=j.downmax;
    if(sv_maxwater) sv_maxwater.value=j.maxwater;
    if(lvl_low) lvl_low.value=j.low;
    if(lvl_high) lvl_high.value=j.high;
    UW=j.maxwater;
    cntUI(j.style);
    cur=j.down; deg.textContent=j.down+'\u00b0'; ang.value=j.down;
  }).catch(function(){});
}
var q=new URLSearchParams(location.search);
if(q.get('token')){T=q.get('token');localStorage.wa_t=T;history.replaceState(null,'','/');}
function api(p){return fetch(p+(p.indexOf('?')<0?'?':'&')+'token='+encodeURIComponent(T));}
function toast(m,ok){var t=document.createElement('div');t.className='toast '+(ok?'tok':'ter');t.textContent=m;document.body.appendChild(t);setTimeout(function(){t.remove()},2200);}
function go(a){a=Math.min(180,Math.max(0,Math.round(+a||0)));cur=a;deg.textContent=a+'\u00B0';ang.value=a;api('/set?a='+a).catch(function(){});}
function rel(d){go(cur+d);}
function lvd(v){lvv.textContent=v;lvi.textContent='\u2248 '+(v*UW/10).toFixed(1)+' 秒';}
function cmd(h){api('/cmd?level='+lv.value+'&heat='+h).then(function(r){return r.text()}).then(function(s){toast(s,true)}).catch(function(){toast('网络错误',false)});}
function stp(){api('/stop').then(function(r){return r.text()}).then(function(s){toast(s,true)}).catch(function(){toast('网络错误',false)});}
function setcnt(v){api('/setcnt?m='+v).then(function(r){return r.text()}).then(function(s){toast(s,true);cntUI(v)}).catch(function(){toast('网络错误',false)});}
function cntUI(v){CS=v;cs0.className='sg'+(v==0?' act':'');cs1.className='sg'+(v==1?' act':'');}
function setNight(v){api('/night?on='+v).then(function(r){return r.text()}).then(function(s){toast(s,true)}).catch(function(){toast('网络错误',false)});}
function toggleMute(dev,el){
  el.classList.toggle('on');
  var on = el.classList.contains('on') ? 1 : 0;
  api('/mute?dev='+dev+'&muted='+(on?0:1)).then(function(r){return r.text()}).then(function(s){toast(s,true)}).catch(function(){toast('网络错误',false)});
}
function nmUI(v){nm_sw.className='sw'+(v?' on':'');}
function saveServo(){api('/setservo?down='+sv_down.value+'&max='+sv_max.value).then(function(r){return r.text()}).then(function(s){toast(s,true)}).catch(function(){toast('网络错误',false)});}
function saveMaxWater(){api('/setmaxwater?s='+sv_maxwater.value).then(function(r){return r.text()}).then(function(s){toast(s,true);UW=+sv_maxwater.value}).catch(function(){toast('网络错误',false)});}
function saveLevels(){api('/setlevel?low='+lvl_low.value+'&high='+lvl_high.value).then(function(r){return r.text()}).then(function(s){toast(s,true)}).catch(function(){toast('网络错误',false)});}
function clearLog(){cfClear.style.display='flex';}
function doClear(){api('/clearlog').then(function(r){return r.text()}).then(function(s){toast(s,true);loadBoil();loadLog()}).catch(function(){toast('网络错误',false)});}
var schModeVal = 1;
function schApply(){
  var tv=(sch_time.value||'07:00').split(':');
  var h=parseInt(tv[0]||'7',10), m=parseInt(tv[1]||'0',10);
  var once = (schModeVal==2)?1:0;
  if(schModeVal==0) h=-1;
  api('/schedule?h='+h+'&m='+m+'&once='+once).then(function(r){return r.text()}).then(function(s){
    if(schModeVal==0) toast('定时已关闭',true);
    else toast('定时已设 '+((h<10?'0':'')+h)+':'+((m<10?'0':'')+m)+(once?'（仅一次）':'（每天）'),true);
  }).catch(function(){toast('网络错误',false)});
}
function schMode(m){
  schModeVal = m;
  sch_off.className='sg'+(m==0?' act':'');
  sch_daily.className='sg'+(m==1?' act':'');
  sch_once.className='sg'+(m==2?' act':'');
  schApply();
}
function loadSch(){api('/schedule').then(function(r){return r.json()}).then(function(j){
  if(j.h>=0){
    var hh=(j.h<10?'0':'')+j.h, mm=(j.m<10?'0':'')+j.m;
    sch_time.value=hh+':'+mm;
    schModeVal = j.once?2:1;
  }else{
    schModeVal = 0;
  }
  sch_off.className='sg'+(schModeVal==0?' act':'');
  sch_daily.className='sg'+(schModeVal==1?' act':'');
  sch_once.className='sg'+(schModeVal==2?' act':'');
}).catch(function(){});}
function loadBoil(){api('/boil').then(function(r){return r.json()}).then(function(j){var ratio=(j.avg/10).toFixed(1);b_avg.textContent=ratio>0?(ratio*3.6).toFixed(1)+'分':'--';b_cnt.textContent=j.count;b_ratio.textContent=j.avg>0?ratio:'--';}).catch(function(){});}
function loadLog(){api('/log').then(function(r){return r.text()}).then(function(s){var _ls=(s||'').split('\n').filter(function(x){return x.trim().length});_ls.reverse();logbox.textContent=_ls.length?_ls.join('\n'):'暂无记录'}).catch(function(){logbox.textContent='加载失败'});}
/* ===== 模拟按键：短按/双击/长按 ===== */
function keyApi(btn, act){
  api('/key?btn='+btn+'&act='+act).then(function(r){return r.text()}).then(function(s){toast(s,true)}).catch(function(){toast('网络错误',false)});
}
function bindSimKey(el, btn){
  var t1=0,t2=0,longFired=false,lastUp=0,pending=false;
  function start(e){e.preventDefault();longFired=false;el.classList.add('down');t1=setTimeout(function(){longFired=true;keyApi(btn,'long')},800);}
  function end(){
    el.classList.remove('down');clearTimeout(t1);
    if(longFired)return;
    var now=Date.now();
    if(now-lastUp<400){pending=false;clearTimeout(t2);keyApi(btn,'double');}
    else{pending=true;clearTimeout(t2);t2=setTimeout(function(){if(pending){pending=false;keyApi(btn,'short');}},400);}
    lastUp=now;
  }
  function cancel(){clearTimeout(t1);clearTimeout(t2);el.classList.remove('down');pending=false;}
  el.addEventListener('mousedown',start);
  el.addEventListener('touchstart',start,{passive:false});
  el.addEventListener('mouseup',end);
  el.addEventListener('touchend',end);
  el.addEventListener('mouseleave',cancel);
  el.addEventListener('touchcancel',cancel);
}
function doRadar(){
  api('/radar').then(function(r){return r.text()}).then(function(s){toast(s,true)}).catch(function(){toast('网络错误',false)});
}
function doReset(){
  api('/resetdefault').then(function(r){return r.text()}).then(function(s){
    toast(s,true);
    setTimeout(function(){location.reload()},900);
  }).catch(function(){toast('网络错误',false)});
}
function toggleTheme(){document.body.classList.toggle('dark');tBtn.textContent=document.body.classList.contains('dark')?'\ud83c\udf19':'\u2600\ufe0f';try{localStorage.setItem('wa_th',document.body.classList.contains('dark')?'d':'l')}catch(e){}}
function login(){T=pw.value;api('/state').then(function(r){if(r.ok){localStorage.wa_t=T;gate.style.display='none';app.style.display='';tick();setInterval(tick,500);loadSch();loadBoil();loadLog();startMirror();bindSimKey(document.getElementById('wk1'),1);bindSimKey(document.getElementById('wk2'),2);loadCfg();}else{pw.classList.add('error');setTimeout(function(){pw.classList.remove('error')},400);pw.value='';}}).catch(function(){toast('网络错误',false)});}
function tick(){api('/state').then(function(r){return r.json()}).then(function(j){
g_heat.classList.toggle('on',!!j.heat);v_heat.textContent=j.heat?'加热中':'待机';
g_kettle.classList.toggle('on',!!j.kettle);v_kettle.textContent=j.kettle?'在位':'不在';
g_yzuv.classList.toggle('on',!!j.yzuv);v_yzuv.textContent=j.yzuv?'有水':'无水';
if(typeof j.voice_muted!=='undefined'){var _v=document.getElementById('sw_voice');if(_v)_v.className='sw'+(j.voice_muted?'':' on');}
if(typeof j.beep_muted!=='undefined'){var _b=document.getElementById('sw_beep');if(_b)_b.className='sw'+(j.beep_muted?'':' on');}
if(j.servo!==undefined){
  var a=Math.max(0,Math.min(180,+j.servo||0));
  svDeg.textContent=a;
  var rad=(a-90)*Math.PI/180,cx=28,cy=28,len=19;
  svArm.setAttribute('x2',(cx+len*Math.cos(rad)).toFixed(1));
  svArm.setAttribute('y2',(cy+len*Math.sin(rad)).toFixed(1));
}
}).catch(function(){});}

/* ===== OLED 镜像：拉取显存 → 逐像素绘制 ===== */
var octx=oled.getContext('2d'),mTimer=null,mFail=0;
octx.fillStyle='#000';octx.fillRect(0,0,256,128);
function drawOLED(u8){
  if(!u8||u8.length<1024)return;
  // 2 倍分辨率：每个 OLED 位画成 2x2 方块；用 fillRect 同步绘制，避免 putImageData 异步读回不一致
  octx.fillStyle='#000';octx.fillRect(0,0,256,128);
  octx.fillStyle='#fff';
  for(var y=0;y<64;y++){
    var page=y>>3,bit=7-(y&7),base=page*128;
    for(var x=0;x<128;x++){
      if((u8[base+x]>>bit)&1) octx.fillRect(x*2,y*2,2,2);
    }
  }
}
function pollMirror(){
  if(document.hidden)return;
  fetch('/screen?token='+encodeURIComponent(T)).then(function(r){return r.arrayBuffer()}).then(function(ab){drawOLED(new Uint8Array(ab));mFail=0;var _d=document.getElementById('m_dot');if(_d)_d.className='dot'}).catch(function(){if(++mFail>=3){var _d2=document.getElementById('m_dot');if(_d2)_d2.className='dot off'}});
}
function startMirror(){if(mTimer)clearInterval(mTimer);mTimer=setInterval(pollMirror,500);pollMirror();}
document.addEventListener('visibilitychange',function(){if(!document.hidden)pollMirror();});

if(T){api('/state').then(function(r){if(r.ok){gate.style.display='none';app.style.display='';tick();setInterval(tick,500);loadSch();loadBoil();loadLog();startMirror();bindSimKey(document.getElementById('wk1'),1);bindSimKey(document.getElementById('wk2'),2);loadCfg();}});}
cntUI(CS);
try{if(localStorage.wa_th==='d'){document.body.classList.add('dark');tBtn.textContent='\ud83c\udf19'}}catch(e){}
document.getElementById('pw').addEventListener('keydown',function(e){if(e.key==='Enter')login();});
</script></body></html>
)=====";

void web_oled_ip(const char *line1, const char *line2)  // 屏幕显示地址（保持显示，被业务画面自然覆盖）
{
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_9x15_mr);
  u8g2.setCursor(0, 22);
  u8g2.print(line1);
  u8g2.setCursor(0, 48);
  u8g2.print(line2);
  u8g2.sendBuffer();
}

void eep_save(int addr, uint8_t val)  // 值未变则不写，减少无谓擦写
{
  if (EEPROM.read(addr) != val) {
    EEPROM.write(addr, val);
    EEPROM.commit();
  }
}

bool web_auth()  // token 验证：请求需带 token 参数（= config.h 的 OTA 密码）
{
  if (web_server.arg("token") == OTA_PASSWORD) return true;
  web_server.send(401, "text/plain", "no token");
  return false;
}

void handleRoot()  // 首页：直接从 Flash 发送，不复制到 RAM（模板 31KB > 可用堆）
{
  web_server.send_P(200, "text/html", DEBUG_PAGE);
}

void handleSet()  // /set?a=角度&token=：舵机转到 -180~180（部分舵机支持负角度）
{
  if (!web_auth()) return;
  if (work_busy()) {
    web_server.send(409, "text/plain", "操作进行中，请先停止");
    return;
  }
  int a = constrain(web_server.arg("a").toInt(), 0, 180);
  servo_write(a);  // 统一入口，同步更新 servo_now 供网页显示
  safety_ticker.once_scheduled(60, safety_up);  // 60 秒无操作自动抬起
  web_server.send(200, "text/plain", String(a));
}

void handleCmd()  // /cmd?level=1~10&heat=0/1/2&token=：放水、接水+加热、只加热（完全走现有业务函数）
{
  if (!web_auth()) return;
  int level = constrain(web_server.arg("level").toInt(), 1, 10);
  int heat = constrain(web_server.arg("heat").toInt(), 0, 2);  // 0=放水，1=接水+加热，2=只加热
  String r;
  if (yzuv == 1 && heat != 2) {  // 与 dzji_down 内部判定一致（只加热不受存水限制）
    r = "水壶里还有水，先停止或更换";
  } else if (digitalRead(KEY12Pin) == HIGH) {
    r = "没检测到水壶，请放好";
  } else {
    if (work_busy()) dzji_up(2);  // 有任务在跑 → 先停止再执行新命令（防多组 ticker 冲突）
    dzji_down(level, heat);
    r = String("已执行：") + level + (heat == 2 ? "档只加热" : (heat ? "档接水+加热" : "档放水"));
  }
  web_server.send(200, "text/plain", r);
}

void handleStop()  // /stop?token=：停止（同短按按键，含语音播报）
{
  if (!web_auth()) return;
  dzji_up(2);
  web_server.send(200, "text/plain", "已停止");
}

void handleState()  // /state?token=：状态回显（加热灯 / 水壶 / 存水 / 舵机角度），网页每 500ms 轮询
{
  if (!web_auth()) return;
  int heat = (digitalRead(KEY22Pin) == LOW) ? 1 : 0;    // 加热红灯亮（低电平有效）
  int kettle = (digitalRead(KEY12Pin) == LOW) ? 1 : 0;  // 水壶在位（低电平有效）
  String s = String("{\"heat\":") + heat + ",\"kettle\":" + kettle + ",\"yzuv\":" + (yzuv ? 1 : 0) + ",\"servo\":" + servo_now + ",\"voice_muted\":" + (voice_muted ? 1 : 0) + ",\"beep_muted\":" + (beep_muted ? 1 : 0) + "}";
  web_server.send(200, "application/json", s);
}

void handleSetmode()  // /setmode?m=0|1&token=：云端百分比命令模式（EEPROM 持久化，重启不丢）
{
  if (!web_auth()) return;
  int m = (web_server.arg("m") == "1") ? 1 : 0;
  yun_pct_heat = m;
  eep_save(0, m);
  web_server.send(200, "text/plain", m ? "云端百分比：接水+加热" : "云端百分比：只接水");
}

void handleSetcnt()  // /setcnt?m=0|1&token=：倒计时样式（EEPROM 持久化，重启不丢）
{
  if (!web_auth()) return;
  int m = (web_server.arg("m") == "1") ? 1 : 0;
  cnt_style = m;
  eep_save(1, m);
  // 倒计时正在运行时立即重绘当前帧（不等下一秒）
  if (jiui_ticker.active() && cnt_total > 0) {
    draw_cnt_frame(jishi);
  }
  web_server.send(200, "text/plain", m ? "倒计时样式：分开显示" : "倒计时样式：同屏显示");
}

void handleLog()  // /log?token=：读取使用记录
{
  if (!web_auth()) return;
  web_server.send(200, "text/plain; charset=utf-8", log_read());
}

void handleBoil()  // /boil?token=：烧水统计
{
  if (!web_auth()) return;
  String s = "{\"avg\":" + String(log_boil_avg()) + ",\"count\":" + String(log_boil_count()) + "}";
  web_server.send(200, "application/json", s);
}

void handleNight()  // /night?on=0|1&token=：夜间静音开关
{
  if (!web_auth()) return;
  if (web_server.hasArg("on")) {
    night_mode = (web_server.arg("on") == "1");
  } else {
    night_mode = !night_mode;
  }
  if (!night_mode) {                       // 关闭夜间静音功能：恢复被自动关掉的
    if (voice_auto) { voice_muted = false; voice_auto = false; }
    if (beep_auto)  { beep_muted  = false; beep_auto  = false; }
    night_applied = false;
  }
  eep_save(2, night_mode ? 1 : 0);
  web_server.send(200, "text/plain", night_mode ? "夜间静音：已开启（23:00~07:00）" : "夜间静音：已关闭");
}

void handleSchedule()  // /schedule?h=7&m=0&once=0|1&token=：定时烧水（h=-1 关闭）
{
  if (!web_server.hasArg("h")) {
    if (!web_auth()) return;
    String s = "{\"h\":" + String(schedule_hour) + ",\"m\":" + String(schedule_min) + ",\"once\":" + String(schedule_once ? 1 : 0) + "}";
    web_server.send(200, "application/json", s);
    return;
  }
  if (!web_auth()) return;
  schedule_hour = web_server.arg("h").toInt();
  schedule_min = web_server.arg("m").toInt();
  if (web_server.hasArg("once")) schedule_once = (web_server.arg("once") == "1");
  if (schedule_hour < 0 || schedule_hour > 23) schedule_hour = -1;
  if (schedule_min < 0 || schedule_min > 59) schedule_min = 0;
  bool _dirty = false;
  if (EEPROM.read(3) != (uint8_t)schedule_hour) { EEPROM.write(3, (uint8_t)schedule_hour); _dirty = true; }
  if (EEPROM.read(4) != (uint8_t)schedule_min)  { EEPROM.write(4, (uint8_t)schedule_min);  _dirty = true; }
  if (EEPROM.read(9) != (schedule_once ? 1 : 0)){ EEPROM.write(9, schedule_once ? 1 : 0);  _dirty = true; }
  if (_dirty) EEPROM.commit();
  if (schedule_hour >= 0) {
    log_event("定时烧水已设置 " + String(schedule_hour) + ":" + String(schedule_min < 10 ? "0" : "") + String(schedule_min) + (schedule_once ? "（仅一次）" : "（每天）"));
    web_server.send(200, "text/plain", "定时已设置");
  } else {
    web_server.send(200, "text/plain", "定时已关闭");
  }
}

void handleSetServo()  // /setservo?down=115&max=160&token=：保存舵机角度到 EEPROM
{
  if (!web_auth()) return;
  int d = web_server.arg("down").toInt();
  int m = web_server.arg("max").toInt();
  if (d < 30 || d > 180 || m < d || m > 180) {
    web_server.send(400, "text/plain", "参数无效（down:30-180, max:50-180, max>down）");
    return;
  }
  down = d;
  down_max = m;
  drop1 = down_max - 3;
  drop2 = down_max + 3;
  if (EEPROM.read(5) != (uint8_t)d || EEPROM.read(6) != (uint8_t)m) {
    EEPROM.write(5, (uint8_t)d);
    EEPROM.write(6, (uint8_t)m);
    EEPROM.commit();
  }
  web_server.send(200, "text/plain", "舵机角度已保存: down=" + String(d) + ", max=" + String(m));
}

void handleSetLevel()  // /setlevel?low=4&high=8&token=：保存按键默认档位到 EEPROM
{
  if (!web_auth()) return;
  int l = web_server.arg("low").toInt();
  int h = web_server.arg("high").toInt();
  if (l < 1 || l > 10 || h < 1 || h > 10 || h <= l) {
    web_server.send(400, "text/plain", "参数无效（low:1-10, high:1-10, high>low）");
    return;
  }
  uvww_didh = l;
  uvww_gcdh = h;
  if (EEPROM.read(7) != (uint8_t)l || EEPROM.read(8) != (uint8_t)h) {
    EEPROM.write(7, (uint8_t)l);
    EEPROM.write(8, (uint8_t)h);
    EEPROM.commit();
  }
  web_server.send(200, "text/plain", "档位已保存: low=" + String(l) + ", high=" + String(h));
}

void handleSetMaxWater()  // /setmaxwater?s=36&token=：保存总放水时间到 EEPROM
{
  if (!web_auth()) return;
  int s = web_server.arg("s").toInt();
  if (s < 10 || s > 120) {
    web_server.send(400, "text/plain", "参数无效（s:10-120秒）");
    return;
  }
  uvww_max = s;
  eep_save(10, (uint8_t)s);
  web_server.send(200, "text/plain", "总放水时间已保存: " + String(s) + "秒（10档100%）");
}

void handleClearLog()  // /clearlog?token=：清除所有记录，重置系数为默认值
{
  if (!web_auth()) return;
  if (fs_ready) {
    LittleFS.remove("/log.txt");
    LittleFS.remove("/boil.dat");
  }
  boil_count = 0;
  boil_avg_ratio = 200;  // 默认系数 20.0
  web_server.send(200, "text/plain", "所有记录已清除，预估重置为默认值");
}

void handleMute()  // /mute?dev=voice|beep&on=0|1：分别控制语音/蜂鸣器
{
  if (!web_auth()) return;
  String dev = web_server.arg("dev");
  bool beepdev = (dev == "beep");
  bool cur = beepdev ? beep_muted : voice_muted;
  bool muted;
  if (web_server.hasArg("muted")) muted = (web_server.arg("muted") == "1");
  else muted = !cur;

  if (beepdev) { beep_muted = muted; beep_auto = false; }   // 手动操作即清除"自动关闭"标记
  else         { voice_muted = muted; voice_auto = false; }

  web_server.send(200, "text/plain", muted ? (beepdev ? "蜂鸣已静音" : "语音已静音")
                                          : (beepdev ? "蜂鸣已开启" : "语音已开启"));
}

void handleScreen()  // /screen?token=：直接发送 OLED 显存原始字节（1024B，零拷贝零编码）
{
  if (!web_auth()) return;
  uint8_t *buf = u8g2.getBufferPtr();
  if (!buf) {
    web_server.send(503, "text/plain", "no buffer");
    return;
  }
  web_server.setContentLength(1024);
  web_server.sendHeader("Cache-Control", "no-store");
  web_server.send(200, "application/octet-stream", "");
  // 用 WiFiClient 直接写出，不经 sendContent 的 String 拷贝
  WiFiClient c = web_server.client();
  c.write(buf, 1024);
  c.flush();
}

void handleKey()  // /key?btn=1|2&act=short|double|long&token=：模拟物理按键（完全走固件原有回调逻辑）
{
  if (!web_auth()) return;
  int btn = web_server.arg("btn").toInt();
  String act = web_server.arg("act");
  int level = (btn == 2) ? uvww_gcdh : uvww_didh;  // 1=低档，2=高档
  String r = "OK";

  if (act == "short") {                 // 短按：有任务→停止；空闲→显示时钟
    if (work_busy()) { dzji_up(2); r = "已停止"; }
    else { showClock(false); r = "显示时钟"; }
    beep(100);
  } else if (act == "double") {         // 双击：放水
    beep(200);
    if (yzuv == 1) { r = "水壶里还有水"; }
    else if (digitalRead(KEY12Pin) == HIGH) { r = "没检测到水壶"; }
    else { if (work_busy()) dzji_up(2); dzji_down(level, 0); r = String(level) + "档接水"; }
  } else if (act == "long") {           // 长按：接水+加热
    beep(400);
    if (yzuv == 1) { r = "水壶里还有水"; }
    else if (digitalRead(KEY12Pin) == HIGH) { r = "没检测到水壶"; }
    else { if (work_busy()) dzji_up(2); dzji_down(level, 1); r = String(level) + "档烧水"; }
  } else {
    r = "未知动作";
  }
  web_server.send(200, "text/plain", r);
}

void handleRadar()  // /radar?token=：模拟雷达人体感应（走 showClock 的三层防闪逻辑）
{
  if (!web_auth()) return;
  if (work_busy()) { web_server.send(200, "text/plain", "操作中，忽略"); return; }
  showClock(true);
  web_server.send(200, "text/plain", "雷达已触发");
}

void handleResetDefault()  // /resetdefault?token=：所有设定恢复出厂默认（不含日志）
{
  if (!web_auth()) return;
  yun_pct_heat = 0;       EEPROM.write(0, 0);
  cnt_style = 1;          EEPROM.write(1, 1);
  night_mode = false;     EEPROM.write(2, 0);
  schedule_hour = -1;     EEPROM.write(3, 255);
  schedule_min = 0;       EEPROM.write(4, 0);
  down = 115;             EEPROM.write(5, 115);
  down_max = 160;         EEPROM.write(6, 160);
  drop1 = down_max - 3;
  drop2 = down_max + 3;
  uvww_didh = 4;          EEPROM.write(7, 4);
  uvww_gcdh = 8;          EEPROM.write(8, 8);
  schedule_once = false;  EEPROM.write(9, 0);
  uvww_max = 36;          EEPROM.write(10, 36);
  EEPROM.commit();
  log_event("恢复出厂设置");
  web_server.send(200, "text/plain", "已恢复出厂设置");
}

void handleCfg()  // /cfg?token=：返回当前生效参数（前端填充按钮/输入框）
{
  if (!web_auth()) return;
  String s = "{\"up\":" + String(up) +
             ",\"down\":" + String(down) +
             ",\"downmax\":" + String(down_max) +
             ",\"maxwater\":" + String(uvww_max) +
             ",\"low\":" + String(uvww_didh) +
             ",\"high\":" + String(uvww_gcdh) +
             ",\"style\":" + String(cnt_style) +
             ",\"pmode\":" + String(yun_pct_heat) + "}";
  web_server.send(200, "application/json", s);
}

void web_setup()  // 启动网页服务（在 setup() 末尾调用；按原设计开机不显示 IP）
{
  if (WiFi.status() != WL_CONNECTED) {  // 家里 WiFi 连不上时才开热点兜底（此时屏幕提示一次）
    WiFi.mode(WIFI_AP);
    WiFi.softAP("WaterAdd", "wateradd");
    web_oled_ip("AP: WaterAdd", "192.168.4.1");
  }
  web_server.on("/", handleRoot);
  web_server.on("/set", handleSet);
  web_server.on("/cmd", handleCmd);
  web_server.on("/stop", handleStop);
  web_server.on("/state", handleState);
  web_server.on("/setmode", handleSetmode);
  web_server.on("/setcnt", handleSetcnt);
  web_server.on("/log", handleLog);
  web_server.on("/boil", handleBoil);
  web_server.on("/night", handleNight);
  web_server.on("/schedule", handleSchedule);
  web_server.on("/setservo", handleSetServo);
  web_server.on("/setlevel", handleSetLevel);
  web_server.on("/setmaxwater", handleSetMaxWater);
  web_server.on("/clearlog", handleClearLog);
  web_server.on("/mute", handleMute);
  web_server.on("/screen", handleScreen);
  web_server.on("/cfg", handleCfg);
  web_server.on("/key", handleKey);
  web_server.on("/radar", handleRadar);
  web_server.on("/resetdefault", handleResetDefault);
  web_server.begin();
}

void web_loop()  // 处理网页请求（在 loop() 中调用）
{
  web_server.handleClient();
}
