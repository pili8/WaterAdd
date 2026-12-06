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
:root{--bg:#0f1419;--card:#1a1f2e;--input:#0f1419;--border:#2d3748;--text:#e2e8f0;--text2:#94a3b8;--blue:#3b82f6;--red:#ef4444;--orange:#f97316;--green:#22c55e}
*{margin:0;padding:0;box-sizing:border-box}
body{background:var(--bg);color:var(--text);font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',system-ui,sans-serif;min-height:100vh;padding:16px}
.container{width:100%;max-width:400px;margin:0 auto}
.header{padding:8px 0 16px}
.header h1{font-size:1.4em;font-weight:600;color:var(--blue)}
.header .sub{font-size:.76em;color:var(--text2);letter-spacing:3px;margin-top:2px}
.card{background:var(--card);border-radius:12px;padding:16px;margin-bottom:12px;border:1px solid var(--border)}
.card-title{font-size:.78em;font-weight:500;color:var(--blue);text-transform:uppercase;letter-spacing:.5px;margin-bottom:14px;display:flex;align-items:center;gap:6px}
.grid-2{display:grid;grid-template-columns:1fr 1fr;gap:10px}
.grid-3{display:grid;grid-template-columns:1fr 1fr 1fr;gap:8px}
.grid-6{display:grid;grid-template-columns:repeat(6,1fr);gap:6px}
.grid-item{background:rgba(59,130,246,0.06);border-radius:8px;padding:10px;text-align:center}
.grid-item .ico{font-size:1.2em}
.grid-item .val{font-size:1.05em;font-weight:600;margin:3px 0}
.grid-item .lbl{font-size:.72em;color:var(--text2)}
.grid-item.on-red{background:rgba(239,68,68,0.15)}
.grid-item.on-red .val{color:var(--red)}
.grid-item.on-green{background:rgba(34,197,94,0.12)}
.grid-item.on-green .val{color:var(--green)}
#deg{font-size:3em;font-weight:700;text-align:center;margin:6px 0 10px}
.btn{padding:10px 16px;border-radius:8px;border:none;cursor:pointer;font-size:.88em;font-weight:500;transition:all .2s}
.btn-block{display:block;width:100%;text-align:center}
.btn-sm{padding:7px 4px;font-size:.85em}
.btn-blue{background:var(--blue);color:#fff}
.btn-orange{background:var(--orange);color:#fff}
.btn-red{background:var(--red);color:#fff}
.btn-ghost{background:transparent;border:1px solid var(--border);color:var(--text2)}
input[type=range]{width:100%;accent-color:var(--blue)}
.num-input{background:var(--input);color:var(--text);border:1px solid var(--border);border-radius:8px;padding:10px 12px;font-size:.88em;width:100%;text-align:center}
.num-input:focus{outline:none;border-color:var(--blue)}
.hint{font-size:.74em;color:var(--text2);text-align:center;margin-top:10px;line-height:1.7}
.lvl{font-size:1.3em;font-weight:600;text-align:center;margin:6px 0 10px}
.lvl small{color:var(--text2);font-weight:400}
.ctl-btn{display:flex;flex-direction:column;align-items:center;gap:2px;padding:12px 8px}
.ctl-btn small{font-size:.68em;font-weight:400;opacity:.85}
.collapse-panel{margin-bottom:12px}
.collapse-header{display:flex;align-items:center;justify-content:space-between;padding:12px 16px;background:var(--card);border:1px solid var(--border);border-radius:12px;cursor:pointer;transition:all .2s}
.collapse-header .title{font-size:.84em;font-weight:500;color:var(--text);display:flex;align-items:center;gap:8px}
.collapse-header .arrow{font-size:.7em;color:var(--text2);transition:transform .2s}
.collapse-panel.open .collapse-header{border-radius:12px 12px 0 0;border-bottom-color:transparent}
.collapse-panel.open .collapse-header .arrow{transform:rotate(180deg)}
.collapse-body{display:none;padding:16px;background:var(--card);border:1px solid var(--border);border-top:none;border-radius:0 0 12px 12px}
.collapse-panel.open .collapse-body{display:block}
.pin-overlay{position:fixed;inset:0;background:rgba(0,0,0,0.6);z-index:100;display:flex;align-items:center;justify-content:center}
.pin-modal{background:var(--card);border:1px solid var(--border);border-radius:14px;padding:24px;width:300px;text-align:center}
.pin-modal h3{font-size:1em;color:var(--text);margin-bottom:16px;font-weight:500}
.pin-input{background:var(--input);color:var(--text);border:1px solid var(--border);border-radius:8px;padding:10px;font-size:1.1em;width:100%;text-align:center;letter-spacing:4px}
.pin-input:focus{outline:none;border-color:var(--blue)}
.pin-input.error{border-color:var(--red);animation:shake .3s}
@keyframes shake{0%,100%{transform:translateX(0)}25%{transform:translateX(-4px)}75%{transform:translateX(4px)}}
.pin-btns{display:flex;gap:10px;margin-top:14px}
.pin-btns .btn{flex:1}
.toast{position:fixed;top:20px;left:50%;transform:translateX(-50%);background:var(--card);border:1px solid var(--border);border-radius:10px;padding:10px 20px;font-size:.86em;z-index:200;animation:fadeIn .3s ease;max-width:90vw}
.toast-ok{border-color:var(--green);color:var(--green)}
.toast-err{border-color:var(--red);color:var(--red)}
@keyframes fadeIn{from{opacity:0;transform:translate(-50%,-8px)}to{opacity:1;transform:translate(-50%,0)}}
</style></head><body>

<div class="pin-overlay" id="gate">
<div class="pin-modal">
<h3>&#128274; Water Add 访问密码</h3>
<input type="password" class="pin-input" id="pw" placeholder="访问密码" autofocus>
<div class="pin-btns">
<button class="btn btn-ghost" onclick="pw.value=''">清除</button>
<button class="btn btn-blue" onclick="login()">解锁</button>
</div>
</div></div>

<div class="container" id="app" style="display:none">
<div class="header">
<h1>Water Add</h1>
<div class="sub">饮 水 机 外 挂</div>
</div>

<div class="card">
<div class="card-title">&#128225; 设备状态</div>
<div class="grid-3">
<div class="grid-item" id="g_heat"><div class="ico">&#9903;</div><div class="val">--</div><div class="lbl">加热灯</div></div>
<div class="grid-item" id="g_kettle"><div class="ico">&#129710;</div><div class="val">--</div><div class="lbl">水壶</div></div>
<div class="grid-item" id="g_yzuv"><div class="ico">&#128167;</div><div class="val">--</div><div class="lbl">壶中存水</div></div>
</div></div>

<div class="card">
<div class="card-title">&#128167; 放水 / 烧水</div>
<div class="lvl" id="lvv">4 档 <small>（40% &#8776; 14.4 秒）</small></div>
<input type="range" id="lv" min="1" max="10" step="1" value="4" oninput="lvd(this.value)">
<div class="grid-3" style="margin-top:12px">
<button class="btn btn-blue ctl-btn" onclick="cmd(0)">放水<small>按档位时长压完自动停</small></button>
<button class="btn btn-ghost ctl-btn" onclick="cmd(2)">只加热<small>压到加热灯亮即抬·完成提醒</small></button>
<button class="btn btn-orange ctl-btn" onclick="cmd(1)">放水+加热<small>压到加热灯亮起后计时</small></button>
</div>
<div style="display:flex;gap:8px;margin-top:12px;align-items:center">
<span style="font-size:.72em;color:var(--text2);flex-shrink:0">云端百分比</span>
<button class="btn btn-sm" id="pm0" style="flex:1" onclick="setpm(0)">只放水</button>
<button class="btn btn-sm" id="pm1" style="flex:1" onclick="setpm(1)">放水+加热</button>
</div>
<div style="display:flex;gap:8px;margin-top:8px;align-items:center">
<span style="font-size:.72em;color:var(--text2);flex-shrink:0">屏幕倒计时</span>
<button class="btn btn-sm" id="cs0" style="flex:1" onclick="setcnt(0)">同屏</button>
<button class="btn btn-sm" id="cs1" style="flex:1" onclick="setcnt(1)">分开</button>
</div>
<button class="btn btn-red btn-block" style="margin-top:12px;padding:15px 16px;font-size:.95em" onclick="stp()">&#9209; 停止（立即抬起）</button>
</div>

<div class="collapse-panel">
<div class="collapse-header" onclick="this.parentElement.classList.toggle('open')">
<div class="title">&#127925; 舵机标定 · 调试</div><div class="arrow">&#9660;</div>
</div>
<div class="collapse-body">
<div id="deg">0&deg;</div>
<input type="range" id="ang" min="0" max="180" step="1" value="0" oninput="go(this.value)">
<div class="grid-3" style="margin-top:10px">
<button class="btn btn-ghost btn-sm" onclick="go(@UP@)">复位 @UP@&deg;</button>
<button class="btn btn-ghost btn-sm" onclick="go(@DOWN@)">放水 @DOWN@&deg;</button>
<button class="btn btn-ghost btn-sm" onclick="go(@DOWNMAX@)">到底 @DOWNMAX@&deg;</button>
</div>
<div class="grid-6" style="margin-top:8px">
<button class="btn btn-ghost btn-sm" onclick="rel(-10)">-10</button>
<button class="btn btn-ghost btn-sm" onclick="rel(-5)">-5</button>
<button class="btn btn-ghost btn-sm" onclick="rel(-1)">-1</button>
<button class="btn btn-ghost btn-sm" onclick="rel(1)">+1</button>
<button class="btn btn-ghost btn-sm" onclick="rel(5)">+5</button>
<button class="btn btn-ghost btn-sm" onclick="rel(10)">+10</button>
</div>
<div style="display:flex;gap:8px;margin-top:8px">
<input type="number" class="num-input" id="num" min="0" max="180" value="0" style="flex:1;min-width:0">
<button class="btn btn-blue" style="flex:0 0 108px" onclick="go(num.value)">设定</button>
</div>
</div></div>

<div class="collapse-panel">
<div class="collapse-header" onclick="this.parentElement.classList.toggle('open')">
<div class="title">&#9200; 定时烧水</div><div class="arrow">&#9660;</div>
</div>
<div class="collapse-body">
<div style="display:flex;align-items:center;gap:10px;margin-bottom:10px">
<label style="color:var(--text2);font-size:.8em;white-space:nowrap">每天</label>
<input type="number" id="sch_h" min="0" max="23" value="7" style="width:60px;background:var(--input);color:var(--text);border:1px solid var(--border);border-radius:8px;padding:8px;text-align:center;font-size:1em">
<span style="color:var(--text2)">:</span>
<input type="number" id="sch_m" min="0" max="59" value="0" style="width:60px;background:var(--input);color:var(--text);border:1px solid var(--border);border-radius:8px;padding:8px;text-align:center;font-size:1em">
<span style="color:var(--text2);font-size:.78em">自动放水+加热</span>
</div>
<div style="display:flex;gap:8px">
<button class="btn btn-blue" style="flex:1" onclick="schOn()">开启定时</button>
<button class="btn btn-ghost" style="flex:1" onclick="schOff()">关闭</button>
</div>
<div id="sch_st" style="text-align:center;color:var(--text2);font-size:.76em;margin-top:8px">--</div>
</div></div>

<div class="collapse-panel">
<div class="collapse-header" onclick="this.parentElement.classList.toggle('open')">
<div class="title">&#127769; 夜间静音</div><div class="arrow">&#9660;</div>
</div>
<div class="collapse-body">
<div style="display:flex;gap:8px">
<button class="btn btn-blue" id="nm_on" style="flex:1" onclick="setNight(1)">开启</button>
<button class="btn btn-ghost" id="nm_off" style="flex:1" onclick="setNight(0)">关闭</button>
</div>
<div id="nm_st" style="text-align:center;color:var(--text2);font-size:.76em;margin-top:8px">23:00~07:00 蜂鸣器自动静音</div>
</div></div>

<div class="collapse-panel">
<div class="collapse-header" onclick="this.parentElement.classList.toggle('open')">
<div class="title">&#128293; 烧水统计</div><div class="arrow">&#9660;</div>
</div>
<div class="collapse-body">
<div class="grid-2">
<div class="grid-item"><div class="val" id="b_avg">--</div><div class="lbl">平均耗时</div></div>
<div class="grid-item"><div class="val" id="b_cnt">--</div><div class="lbl">历史次数</div></div>
</div>
<div style="text-align:center;color:var(--text2);font-size:.72em;margin-top:8px">基于最近 100 次烧水记录，用于预估剩余时间</div>
</div></div>

<div class="collapse-panel">
<div class="collapse-header" onclick="this.parentElement.classList.toggle('open')">
<div class="title">&#128220; 使用记录</div><div class="arrow">&#9660;</div>
</div>
<div class="collapse-body">
<div id="logbox" style="font-size:.72em;color:var(--text2);max-height:220px;overflow-y:auto;line-height:1.8;white-space:pre-wrap;font-family:monospace">--</div>
<button class="btn btn-ghost btn-sm" style="margin-top:8px;width:100%" onclick="loadLog()">&#128260; 刷新</button>
</div></div>

</div>

<script>
var T=localStorage.wa_t||'',cur=0,UW=@UWWWMAX@,PM=@PMODE@,CS=@CNTSTYLE@;
var q=new URLSearchParams(location.search);
if(q.get('token')){T=q.get('token');localStorage.wa_t=T;history.replaceState(null,'','/');}
function api(p){return fetch(p+(p.indexOf('?')<0?'?':'&')+'token='+encodeURIComponent(T));}
function toast(m,ok){var t=document.createElement('div');t.className='toast '+(ok?'toast-ok':'toast-err');t.textContent=m;document.body.appendChild(t);setTimeout(function(){t.remove()},2200);}
function go(a){a=Math.min(180,Math.max(0,Math.round(+a||0)));cur=a;deg.textContent=a+'\u00B0';ang.value=a;num.value=a;api('/set?a='+a).catch(function(){});}
function rel(d){go(cur+d);}
function lvd(v){lvv.innerHTML=v+' 档 <small>（'+v+'0% \u2248 '+(v*UW/10).toFixed(1)+' 秒）</small>';}
function cmd(h){api('/cmd?level='+lv.value+'&heat='+h).then(function(r){return r.text()}).then(function(s){toast(s,true)}).catch(function(){toast('网络错误',false)});}
function stp(){api('/stop').then(function(r){return r.text()}).then(function(s){toast(s,true)}).catch(function(){toast('网络错误',false)});}
function setpm(v){api('/setmode?m='+v).then(function(r){return r.text()}).then(function(s){toast(s,true);pmUI(v)}).catch(function(){toast('网络错误',false)});}
function pmUI(v){PM=v;pm0.className='btn btn-sm '+(v==0?'btn-blue':'btn-ghost');pm1.className='btn btn-sm '+(v==1?'btn-blue':'btn-ghost');}
function setcnt(v){api('/setcnt?m='+v).then(function(r){return r.text()}).then(function(s){toast(s,true);cntUI(v)}).catch(function(){toast('网络错误',false)});}
function cntUI(v){CS=v;cs0.className='btn btn-sm '+(v==0?'btn-blue':'btn-ghost');cs1.className='btn btn-sm '+(v==1?'btn-blue':'btn-ghost');}
function login(){
 T=pw.value;api('/state').then(function(r){
  if(r.ok){localStorage.wa_t=T;gate.style.display='none';app.style.display='';tick();setInterval(tick,500);}
  else{pw.classList.add('error');setTimeout(function(){pw.classList.remove('error')},400);pw.value='';}
 }).catch(function(){toast('网络错误',false)});
}
function tick(){api('/state').then(function(r){return r.json()}).then(function(j){
 g_heat.className='grid-item '+(j.heat?'on-red':'');g_heat.querySelector('.val').textContent=j.heat?'亮':'灭';
 g_kettle.className='grid-item '+(j.kettle?'on-green':'');g_kettle.querySelector('.val').textContent=j.kettle?'在位':'不在';
 g_yzuv.className='grid-item '+(j.yzuv?'on-green':'');g_yzuv.querySelector('.val').textContent=j.yzuv?'有':'无';
}).catch(function(){});}
if(T){api('/state').then(function(r){if(r.ok){gate.style.display='none';app.style.display='';tick();setInterval(tick,500);loadSch();loadBoil();loadLog();}});}
pmUI(PM);
cntUI(CS);
function schOn(){api('/schedule?h='+sch_h.value+'&m='+sch_m.value).then(function(r){return r.text()}).then(function(s){toast(s,true);loadSch()}).catch(function(){toast('网络错误',false)});}
function schOff(){api('/schedule?h=-1&m=0').then(function(r){return r.text()}).then(function(s){toast(s,true);loadSch()}).catch(function(){toast('网络错误',false)});}
function loadSch(){api('/schedule').then(function(r){return r.json()}).then(function(j){if(j.h>=0){sch_h.value=j.h;sch_m.value=j.m;sch_st.textContent='已开启：每天 '+j.h+':'+(j.m<10?'0':'')+j.m+' 自动烧水'}else{sch_st.textContent='未开启定时'}}).catch(function(){sch_st.textContent='获取失败'});}
function setNight(v){api('/night?on='+v).then(function(r){return r.text()}).then(function(s){toast(s,true);nmUI(v)}).catch(function(){toast('网络错误',false)});}
function nmUI(v){nm_on.className='btn '+(v?'btn-blue':'btn-ghost');nm_off.className='btn '+(v?'btn-ghost':'btn-blue');nm_st.textContent=v?'已开启：23:00~07:00 静音':'已关闭'}
function loadBoil(){api('/boil').then(function(r){return r.json()}).then(function(j){b_avg.textContent=j.avg>0?(j.avg/60).toFixed(1)+' 分钟':'--';b_cnt.textContent=j.count;}).catch(function(){});}
function loadLog(){api('/log').then(function(r){return r.text()}).then(function(s){logbox.textContent=s||'暂无记录'}).catch(function(){logbox.textContent='加载失败'});}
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

void handleRoot()  // 首页：公开外壳（UI 无秘钥），把当前标定值注入预设按钮
{
  String page = String(DEBUG_PAGE);  // ESP8266 可直接读 Flash，构建后临时占 RAM
  page.replace("@UP@", String(up));
  page.replace("@DOWN@", String(down));
  page.replace("@DOWNMAX@", String(down_max));
  page.replace("@UWWWMAX@", String(uvww_max));
  page.replace("@PMODE@", String(yun_pct_heat));
  page.replace("@CNTSTYLE@", String(cnt_style));
  web_server.send(200, "text/html", page);
}

void handleSet()  // /set?a=角度&token=：舵机转到 0~180（库层同样钳制 0~180）
{
  if (!web_auth()) return;
  int a = constrain(web_server.arg("a").toInt(), 0, 180);
  myservo1.write(a);
  safety_ticker.once_scheduled(60, safety_up);  // 60 秒无操作自动抬起（与业务共用兜底机制）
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

void handleSetcnt()  // /setcnt?m=0|1&token=：放水倒计时样式（EEPROM 持久化，重启不丢）
{
  if (!web_auth()) return;
  int m = (web_server.arg("m") == "1") ? 1 : 0;
  cnt_style = m;
  EEPROM.write(1, m);
  EEPROM.commit();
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

void handleSchedule()  // /schedule?h=7&m=0&token=：定时烧水（h=-1 关闭）
{
  if (!web_server.hasArg("h")) {
    // GET：返回当前定时
    if (!web_auth()) return;
    String s = "{\"h\":" + String(schedule_hour) + ",\"m\":" + String(schedule_min) + "}";
    web_server.send(200, "application/json", s);
    return;
  }
  if (!web_auth()) return;
  schedule_hour = web_server.arg("h").toInt();
  schedule_min = web_server.arg("m").toInt();
  if (schedule_hour < 0 || schedule_hour > 23) schedule_hour = -1;
  if (schedule_min < 0 || schedule_min > 59) schedule_min = 0;
  EEPROM.write(3, (uint8_t)schedule_hour);
  EEPROM.write(4, (uint8_t)schedule_min);
  EEPROM.commit();
  if (schedule_hour >= 0) {
    log_event("定时烧水已设置 " + String(schedule_hour) + ":" + String(schedule_min < 10 ? "0" : "") + String(schedule_min));
    web_server.send(200, "text/plain", "定时已设置");
  } else {
    web_server.send(200, "text/plain", "定时已关闭");
  }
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
  web_server.begin();
}

void web_loop()  // 处理网页请求（在 loop() 中调用）
{
  web_server.handleClient();
}
