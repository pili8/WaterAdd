// =====================================================================
//  网页控制（v4.3.0 起为固件常驻功能，全部代码在本文件内）
//
//  页面功能（UI 参照 lan_ctrl 设计体系：深色卡片 + 瓦片 + 应用内解锁）：
//    ① 设备状态：加热灯（KEY22）/ 水壶在位 / 壶中存水，每 500ms 刷新
//    ② 舵机标定：滑块 / 微调 / 数值输入 / 预设快捷键（复位·放水·到底，值从固件注入）
//    ③ 设备控制：放水（不加热）/ 放水+加热（档位1~10，显示折算秒数）/ 停止
//
//  访问方式：设备上电连家里 WiFi，OLED 显示本机 IP，手机同一局域网
//  浏览器打开该 IP；WiFi 连不上时自动开热点 WaterAdd（密码 wateradd）。
//
//  登录验证（token 方式）：控制接口 /set /cmd /stop /state 必须携带
//  token 参数（= config.h 的 OTA_PASSWORD）。页面本身是公开外壳，
//  首次打开弹出应用内样式化解锁卡；验证通过后 token 存 localStorage，
//  一次解锁长期有效；也支持 URL 带 ?token= 直达（自动存入并从地址栏抹掉）。
// =====================================================================

// 网页模板（存于 Flash；@UP@/@DOWN@/@DOWNMAX@/@UWWWMAX@ 在请求时替换为当前标定值）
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
.st{background:var(--card);border:1px solid var(--bd);border-radius:10px;padding:12px 6px 8px;text-align:center;box-shadow:var(--sh);transition:all .3s}
.st svg{width:26px;height:26px;margin-bottom:4px}
.st svg path{fill:none;stroke:var(--txt3);stroke-width:1.8;stroke-linecap:round;stroke-linejoin:round;transition:all .3s}
.st .v{font-size:.74em;font-weight:600;color:var(--txt3)}
.st .l{font-size:.6em;color:var(--txt3);margin-top:1px}
.st.on{border-color:var(--ac)}
.st.on svg path{fill:var(--ac);stroke:var(--ac)}
.st.on .v{color:var(--ac)}
.card{background:var(--card);border:1px solid var(--bd);border-radius:12px;padding:16px;margin-bottom:12px;box-shadow:var(--sh)}
.ch{display:flex;justify-content:space-between;margin-bottom:12px;padding-bottom:10px;border-bottom:1px solid var(--bd)}
.ch .t{font-size:.88em;font-weight:700}
.ch .s{font-size:.7em;color:var(--txt3)}
.lvl{text-align:center;padding:6px 0 12px}
.lvl .n{font-size:2.8em;font-weight:800;letter-spacing:-.03em;line-height:1.1}
.lvl .n em{font-style:normal;font-size:.38em;color:var(--txt2);font-weight:600}
.lvl .i{font-size:.72em;color:var(--txt2)}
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
.sg{flex:1;padding:7px 10px;border-radius:5px;border:none;background:transparent;color:var(--txt2);font-family:inherit;font-size:.78em;font-weight:600;text-align:center;cursor:pointer;transition:all .2s}
.sg.act{background:var(--card);color:var(--txt);box-shadow:0 1px 3px rgba(0,0,0,.1)}
.ig{display:flex;gap:8px;align-items:flex-end}
.if2{flex:1;text-align:center}
.if2 .fl{font-size:.64em;color:var(--txt3);margin-bottom:4px;font-weight:500}
input[type=number]{background:var(--card);color:var(--txt);border:1px solid var(--bd2);border-radius:6px;padding:8px 6px;text-align:center;font-family:inherit;font-size:1.05em;font-weight:600;width:100%;outline:none;transition:border-color .2s;-moz-appearance:textfield}
input[type=number]::-webkit-inner-spin-button{-webkit-appearance:none}
input[type=number]:focus{border-color:var(--blue)}
.logs{font-family:Menlo,Consolas,monospace;font-size:.64em;color:var(--txt2);line-height:2;background:var(--bg);border-radius:6px;padding:10px 12px;max-height:160px;overflow-y:auto;border:1px solid var(--bd);white-space:pre-wrap}
.sv{font-size:2.4em;font-weight:800;text-align:center;letter-spacing:-.03em;padding:2px 0 8px}
.adj{display:grid;grid-template-columns:repeat(6,1fr);gap:4px}
.adj .btn{min-height:34px;padding:2px;font-size:.74em;border-radius:6px}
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
<div class="stats">
<div class="st" id="g_heat" style="--ac:var(--red)"><svg viewBox="0 0 24 24"><path d="M8.5 14.5A2.5 2.5 0 0 0 11 12c0-1.38-.5-2-1-3-1.072-2.143-.224-4.054 2-6 .5 2.5 2 4.9 4 6.5 2 1.6 3 3.5 3 5.5a7 7 0 1 1-14 0c0-1.153.433-2.294 1-3a2.5 2.5 0 0 0 2.5 2.5z"/></svg><div class="v" id="v_heat">--</div><div class="l">加热灯</div></div>
<div class="st" id="g_kettle" style="--ac:var(--grn)"><svg viewBox="0 0 24 24"><path d="M17 8h1a4 4 0 1 1 0 8h-1"/><path d="M3 8h14v9a4 4 0 0 1-4 4H7a4 4 0 0 1-4-4z"/><line x1="6.5" y1="2" x2="6.5" y2="4"/><line x1="10.5" y1="2" x2="10.5" y2="4"/><line x1="14.5" y1="2" x2="14.5" y2="4"/></svg><div class="v" id="v_kettle">--</div><div class="l">水壶</div></div>
<div class="st" id="g_yzuv" style="--ac:var(--blue)"><svg viewBox="0 0 24 24"><path d="M12 22a7 7 0 0 0 7-7c0-2-1-3.9-3-5.5s-3.5-4-4-6.5c-.5 2.5-2 4.9-4 6.5C6 11.1 5 13 5 15a7 7 0 0 0 7 7z"/></svg><div class="v" id="v_yzuv">--</div><div class="l">存水</div></div>
</div>
<div class="card">
<div class="ch"><span class="t">&#128167; 放水 / 烧水</span><span class="s">选择档位后执行</span></div>
<div class="lvl"><div class="n"><span id="lvv">4</span><em> 档</em></div><div class="i" id="lvi">40% &#8776; 14.4 秒</div></div>
<input type="range" id="lv" min="1" max="10" step="1" value="4" oninput="lvd(this.value)">
<div class="acts">
<button class="btn bsb" onclick="cmd(0)">放水<span class="bs">压完自动停</span></button>
<button class="btn" onclick="cmd(2)">只加热<span class="bs">灯亮即抬</span></button>
<button class="btn bw" onclick="cmd(1)">烧水<span class="bs">放水+加热</span></button>
</div>
<button class="btn bd2 bl" style="margin-top:10px;flex-direction:row" onclick="stp()">&#9209; 停止</button>
<div class="row" style="padding:12px 0 0;border:none">
<div class="lb">语音静音<small>关闭语音模块播报 &#183; 重启后自动恢复</small></div>
<div class="sw" id="mu_sw" onclick="this.classList.toggle('on');setMute(this.classList.contains('on')?1:0)"></div>
</div>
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
<div style="display:flex;justify-content:space-between;align-items:center;margin-bottom:8px">
<span style="font-size:.6em;color:var(--txt3)">烧水比 = 烧水时间 &#247; 放水时间 &#183; 越用越准</span>
<a href="javascript:void(0)" style="font-size:.6em;color:var(--red);text-decoration:underline;flex-shrink:0;margin-left:8px" onclick="clearLog()">清除记录</a>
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
<div class="if2"><div class="fl">KEY1 低档（默认4）</div><input type="number" id="lvl_low" min="1" max="10" value="@LVLLOW@"></div>
<div class="if2"><div class="fl">KEY2 高档（默认8）</div><input type="number" id="lvl_high" min="1" max="10" value="@LVLHIGH@"></div>
<button class="btn bsb bs2" style="flex:0 0 60px" onclick="saveLevels()">保存</button>
</div>
</div>
<div class="row" style="flex-direction:column;align-items:stretch;gap:8px">
<div style="display:flex;justify-content:space-between;align-items:center">
<div class="lb">定时烧水<small>到时间自动执行</small></div>
<div class="sw" id="sch_sw" onclick="this.classList.toggle('on')"></div>
</div>
<div class="ig">
<div class="if2" style="flex:0 0 70px"><div class="fl">时</div><input type="number" id="sch_h" min="0" max="23" value="7"></div>
<div class="if2" style="flex:0 0 70px"><div class="fl">分</div><input type="number" id="sch_m" min="0" max="59" value="0"></div>
</div>
<div class="seg">
<button class="sg act" id="sch_daily" onclick="schMode(0)">每天重复</button>
<button class="sg" id="sch_once" onclick="schMode(1)">仅一次</button>
</div>
<button class="btn bsb bs2" style="align-self:center;padding:6px 24px;margin-top:4px" onclick="schOn()">开启定时</button>
</div>
<div class="row">
<div class="lb">夜间静音<small>23:00~07:00 语音不播报</small></div>
<div class="sw" id="nm_sw" onclick="this.classList.toggle('on');setNight(this.classList.contains('on')?1:0)"></div>
</div>
<div class="row" style="border-bottom:none">
<div class="lb" style="flex:1">屏幕倒计时</div>
<div class="seg" style="width:170px">
<button class="sg" id="cs0" onclick="setcnt(0)">同屏</button>
<button class="sg act" id="cs1" onclick="setcnt(1)">分开</button>
</div>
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
<div class="sv" id="deg">@DOWN@&deg;</div>
<input type="range" id="ang" min="-180" max="180" step="1" value="@DOWN@" oninput="go(this.value)">
<div class="adj" style="margin-top:8px">
<button class="btn bs2" onclick="go(@DOWN@-30)">-30</button>
<button class="btn bs2" onclick="rel(-10)">&#8722;10</button>
<button class="btn bs2" onclick="rel(-5)">&#8722;5</button>
<button class="btn bs2" onclick="rel(-1)">&#8722;1</button>
<button class="btn bs2" onclick="rel(1)">+1</button>
<button class="btn bs2" onclick="rel(5)">+5</button>
</div>
<div class="adj" style="margin-top:4px">
<button class="btn bs2" onclick="rel(10)">+10</button>
<button class="btn bs2" onclick="rel(30)">+30</button>
<button class="btn bs2" onclick="go(@UP@)">复位 @UP@&deg;</button>
<button class="btn bs2" onclick="go(@DOWN@)">放水 @DOWN@&deg;</button>
<button class="btn bs2" onclick="go(@DOWNMAX@)">到底 @DOWNMAX@&deg;</button>
</div>
<div style="border-top:1px solid var(--bd);margin-top:12px;padding-top:12px">
<div class="lb" style="font-size:.84em;font-weight:600;margin-bottom:8px">保存标定值</div>
<div class="ig">
<div class="if2"><div class="fl">放水角度（默认115）</div><input type="number" id="sv_down" min="-180" max="180" value="@DOWN@"></div>
<div class="if2"><div class="fl">到底角度（默认160）</div><input type="number" id="sv_max" min="-180" max="180" value="@DOWNMAX@"></div>
<button class="btn bsb bs2" style="flex:0 0 60px" onclick="saveServo()">保存</button>
</div>
<div class="ig" style="margin-top:8px">
<div class="if2"><div class="fl">总放水秒数（默认36）</div><input type="number" id="sv_maxwater" min="10" max="120" value="@UWWWMAX@"></div>
<button class="btn bsb bs2" style="flex:0 0 60px" onclick="saveMaxWater()">保存</button>
</div>
<div style="text-align:center;color:var(--txt3);font-size:.62em;margin-top:8px">甩角度自动推导：到底&#8722;3&#176; / 到底+3&#176; &#183; 10档=100%=总秒数</div>
</div>
</div>
</div>
</div>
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
var T=localStorage.wa_t||'',cur=0,UW=@UWWWMAX@,PM=@PMODE@,CS=@CNTSTYLE@;
var q=new URLSearchParams(location.search);
if(q.get('token')){T=q.get('token');localStorage.wa_t=T;history.replaceState(null,'','/');}
function api(p){return fetch(p+(p.indexOf('?')<0?'?':'&')+'token='+encodeURIComponent(T));}
function toast(m,ok){var t=document.createElement('div');t.className='toast '+(ok?'tok':'ter');t.textContent=m;document.body.appendChild(t);setTimeout(function(){t.remove()},2200);}
function go(a){a=Math.min(180,Math.max(-180,Math.round(+a||0)));cur=a;deg.textContent=a+'\u00B0';ang.value=a;api('/set?a='+a).catch(function(){});}
function rel(d){go(cur+d);}
function lvd(v){lvv.textContent=v;lvi.textContent=v+'0% \u2248 '+(v*UW/10).toFixed(1)+' 秒';}
function cmd(h){api('/cmd?level='+lv.value+'&heat='+h).then(function(r){return r.text()}).then(function(s){toast(s,true)}).catch(function(){toast('网络错误',false)});}
function stp(){api('/stop').then(function(r){return r.text()}).then(function(s){toast(s,true)}).catch(function(){toast('网络错误',false)});}
function setcnt(v){api('/setcnt?m='+v).then(function(r){return r.text()}).then(function(s){toast(s,true);cntUI(v)}).catch(function(){toast('网络错误',false)});}
function cntUI(v){CS=v;cs0.className='sg'+(v==0?' act':'');cs1.className='sg'+(v==1?' act':'');}
function setNight(v){api('/night?on='+v).then(function(r){return r.text()}).then(function(s){toast(s,true)}).catch(function(){toast('网络错误',false)});}
function setMute(v){api('/mute?on='+v).then(function(r){return r.text()}).then(function(s){toast(s,true)}).catch(function(){toast('网络错误',false)});}
function nmUI(v){nm_sw.className='sw'+(v?' on':'');}
function saveServo(){api('/setservo?down='+sv_down.value+'&max='+sv_max.value).then(function(r){return r.text()}).then(function(s){toast(s,true)}).catch(function(){toast('网络错误',false)});}
function saveMaxWater(){api('/setmaxwater?s='+sv_maxwater.value).then(function(r){return r.text()}).then(function(s){toast(s,true);UW=+sv_maxwater.value}).catch(function(){toast('网络错误',false)});}
function saveLevels(){api('/setlevel?low='+lvl_low.value+'&high='+lvl_high.value).then(function(r){return r.text()}).then(function(s){toast(s,true)}).catch(function(){toast('网络错误',false)});}
function clearLog(){cfClear.style.display='flex';}
function doClear(){api('/clearlog').then(function(r){return r.text()}).then(function(s){toast(s,true);loadBoil();loadLog()}).catch(function(){toast('网络错误',false)});}
function schMode(m){sch_daily.className='sg'+(m==0?' act':'');sch_once.className='sg'+(m==1?' act':'');}
function schOn(){var once=sch_once.classList.contains('act')?1:0;api('/schedule?h='+sch_h.value+'&m='+sch_m.value+'&once='+once).then(function(r){return r.text()}).then(function(s){toast(s,true);loadSch()}).catch(function(){toast('网络错误',false)});}
function loadSch(){api('/schedule').then(function(r){return r.json()}).then(function(j){if(j.h>=0){sch_h.value=j.h;sch_m.value=j.m;sch_sw.classList.add('on');if(j.once)schMode(1);else schMode(0)}else{sch_sw.classList.remove('on')}}).catch(function(){});}
function loadBoil(){api('/boil').then(function(r){return r.json()}).then(function(j){var ratio=(j.avg/10).toFixed(1);b_avg.textContent=ratio>0?(ratio*3.6).toFixed(1)+'分':'--';b_cnt.textContent=j.count;b_ratio.textContent=j.avg>0?ratio:'--';}).catch(function(){});}
function loadLog(){api('/log').then(function(r){return r.text()}).then(function(s){logbox.textContent=s||'暂无记录'}).catch(function(){logbox.textContent='加载失败'});}
function toggleTheme(){document.body.classList.toggle('dark');tBtn.textContent=document.body.classList.contains('dark')?'\ud83c\udf19':'\u2600\ufe0f';try{localStorage.setItem('wa_th',document.body.classList.contains('dark')?'d':'l')}catch(e){}}
function login(){T=pw.value;api('/state').then(function(r){if(r.ok){localStorage.wa_t=T;gate.style.display='none';app.style.display='';tick();setInterval(tick,2000);loadSch();loadBoil();loadLog();}else{pw.classList.add('error');setTimeout(function(){pw.classList.remove('error')},400);pw.value='';}}).catch(function(){toast('网络错误',false)});}
function tick(){api('/state').then(function(r){return r.json()}).then(function(j){
g_heat.classList.toggle('on',!!j.heat);v_heat.textContent=j.heat?'加热中':'待机';
g_kettle.classList.toggle('on',!!j.kettle);v_kettle.textContent=j.kettle?'在位':'不在';
g_yzuv.classList.toggle('on',!!j.yzuv);v_yzuv.textContent=j.yzuv?'有水':'无水';
}).catch(function(){});}
if(T){api('/state').then(function(r){if(r.ok){gate.style.display='none';app.style.display='';tick();setInterval(tick,2000);loadSch();loadBoil();loadLog();}});}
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

bool web_auth()  // token 验证：请求需带 token 参数（= config.h 的 OTA 密码）
{
  if (web_server.arg("token") == OTA_PASSWORD) return true;
  web_server.send(401, "text/plain", "no token");
  return false;
}

void handleRoot()  // 首页：注入当前标定值和设定值
{
  String page = String(DEBUG_PAGE);
  page.replace("@UP@", String(up));
  page.replace("@DOWN@", String(down));
  page.replace("@DOWNMAX@", String(down_max));
  page.replace("@UWWWMAX@", String(uvww_max));
  page.replace("@PMODE@", String(yun_pct_heat));
  page.replace("@CNTSTYLE@", String(cnt_style));
  page.replace("@LVLLOW@", String(uvww_didh));
  page.replace("@LVLHIGH@", String(uvww_gcdh));
  web_server.send(200, "text/html", page);
}

void handleSet()  // /set?a=角度&token=：舵机转到 -180~180（部分舵机支持负角度）
{
  if (!web_auth()) return;
  int a = constrain(web_server.arg("a").toInt(), -180, 180);
  myservo1.write(a);
  safety_ticker.once_scheduled(60, safety_up);  // 60 秒无操作自动抬起
  web_server.send(200, "text/plain", String(a));
}

void handleCmd()  // /cmd?level=1~10&heat=0/1/2&token=：放水、放水+加热、只加热（完全走现有业务函数）
{
  if (!web_auth()) return;
  int level = constrain(web_server.arg("level").toInt(), 1, 10);
  int heat = constrain(web_server.arg("heat").toInt(), 0, 2);  // 0=放水，1=放水+加热，2=只加热
  String r;
  if (yzuv == 1 && heat != 2) {  // 与 dzji_down 内部判定一致（只加热不受存水限制）
    r = "水壶里还有水，先停止或更换";
  } else if (digitalRead(KEY12Pin) == HIGH) {
    r = "没检测到水壶，请放好";
  } else {
    dzji_down(level, heat);
    r = String("已执行：") + level + (heat == 2 ? "档只加热" : (heat ? "档放水+加热" : "档放水"));
  }
  web_server.send(200, "text/plain", r);
}

void handleStop()  // /stop?token=：停止（同短按按键，含语音播报）
{
  if (!web_auth()) return;
  dzji_up(2);
  web_server.send(200, "text/plain", "已停止");
}

void handleState()  // /state?token=：状态回显（加热灯 / 水壶 / 存水），网页每 500ms 轮询
{
  if (!web_auth()) return;
  int heat = (digitalRead(KEY22Pin) == LOW) ? 1 : 0;    // 加热红灯亮（低电平有效）
  int kettle = (digitalRead(KEY12Pin) == LOW) ? 1 : 0;  // 水壶在位（低电平有效）
  String s = String("{\"heat\":") + heat + ",\"kettle\":" + kettle + ",\"yzuv\":" + (yzuv ? 1 : 0) + "}";
  web_server.send(200, "application/json", s);
}

void handleSetmode()  // /setmode?m=0|1&token=：云端百分比命令模式（EEPROM 持久化，重启不丢）
{
  if (!web_auth()) return;
  int m = (web_server.arg("m") == "1") ? 1 : 0;
  yun_pct_heat = m;
  EEPROM.write(0, m);
  EEPROM.commit();
  web_server.send(200, "text/plain", m ? "云端百分比：放水+加热" : "云端百分比：只放水");
}

void handleSetcnt()  // /setcnt?m=0|1&token=：倒计时样式（EEPROM 持久化，重启不丢）
{
  if (!web_auth()) return;
  int m = (web_server.arg("m") == "1") ? 1 : 0;
  cnt_style = m;
  EEPROM.write(1, m);
  EEPROM.commit();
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
  EEPROM.write(2, night_mode ? 1 : 0);
  EEPROM.commit();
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
  EEPROM.write(3, (uint8_t)schedule_hour);
  EEPROM.write(4, (uint8_t)schedule_min);
  EEPROM.write(9, schedule_once ? 1 : 0);
  EEPROM.commit();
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
  EEPROM.write(5, (uint8_t)d);
  EEPROM.write(6, (uint8_t)m);
  EEPROM.commit();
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
  EEPROM.write(7, (uint8_t)l);
  EEPROM.write(8, (uint8_t)h);
  EEPROM.commit();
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
  EEPROM.write(10, (uint8_t)s);
  EEPROM.commit();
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

void handleMute()  // /mute?on=0|1&token=：手动总静音开关（运行时变量，重启复位，不存 EEPROM）
{
  if (!web_auth()) return;
  if (web_server.hasArg("on")) {
    mute_all = (web_server.arg("on") == "1");
  } else {
    mute_all = !mute_all;
  }
  web_server.send(200, "text/plain", mute_all ? "总静音：已开启（语音模块不播报）" : "总静音：已关闭");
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
  web_server.begin();
}

void web_loop()  // 处理网页请求（在 loop() 中调用）
{
  web_server.handleClient();
}
