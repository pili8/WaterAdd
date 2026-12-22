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
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>Water Add</title><style>
:root{--act:#15803D;--boil:#1E88E5;--bg:#FBFAF7;--card:#FFF;--cm:#F0EDE6;--txt:#1F1B17;--txt2:#4A4440;--txt3:#6F6960;--bd:#E5E0D8;--bd2:#D0CABC;--blue:#0061A4;--bs:#E0EDF7;--red:#C2410C;--rs:#FDEBE5;--warn:#B45309;--ws:#FEF3C7;--grn:#15803D;--gs:#E5F8EC;--sw:#C4BEB4;--sh:0 1px 2px rgba(31,27,23,.05)}
body.dark{--bg:#15130F;--card:#1E1B16;--cm:#282420;--txt:#EDEAE4;--txt2:#B5AFA5;--txt3:#8C867C;--bd:#333028;--bd2:#454136;--blue:#6AB4E8;--bs:rgba(106,180,232,.14);--red:#FF8A7A;--rs:rgba(255,138,122,.14);--warn:#F5A623;--ws:rgba(245,166,35,.14);--grn:#5BC98A;--gs:rgba(91,201,138,.14);--sw:#454136;--sh:0 1px 2px rgba(0,0,0,.3)}
*{margin:0;padding:0;box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{overflow-x:hidden;max-width:100%}
body{background:var(--bg);color:var(--txt);font-family:-apple-system,'PingFang SC','Segoe UI',sans-serif;font-size:14px;line-height:1.55;padding:0 16px 60px;max-width:440px;margin:0 auto;transition:background .25s,color .25s,padding-bottom .3s;width:100%}
body.bar .hd{visibility:hidden}  /* 操作条覆盖在标题行的位置：页面不推移、不遮挡其他内容 */
/* —— 吸顶状态条（预览新增：需固件 /state 增加 op / remain 字段）—— */
.topbar{position:fixed;top:0;left:0;right:0;z-index:90;display:flex;justify-content:center;transform:translateY(-110%);transition:transform .3s;pointer-events:none}
.topbar.show{transform:none;pointer-events:auto}
.tb-in{display:flex;align-items:center;gap:10px;margin:8px auto 0;width:calc(100% - 32px);max-width:408px;background:var(--card);color:var(--txt);border:1px solid var(--bd);border-radius:12px;padding:8px 8px 8px 14px;box-shadow:0 4px 16px rgba(0,0,0,.14)}
.tb-in .dot{width:8px;height:8px;border-radius:50%;flex:0 0 8px;background:var(--blue)}
.tb-in .lb{font-size:.93em;font-weight:700;flex:1;min-width:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.tb-in .cd{font-variant-numeric:tabular-nums;font-weight:800;font-size:1.05em;letter-spacing:.01em;white-space:nowrap}
.tb-in .sp{background:var(--red);color:#fff;border:none;border-radius:8px;min-height:34px;padding:0 14px;font-family:inherit;font-weight:700;font-size:.86em;cursor:pointer}
/* —— 头部 —— */
.hd{padding:18px 4px 12px;display:flex;align-items:center;justify-content:space-between}
.hd .t{font-size:1.2em;font-weight:700}
.hd .t{display:flex;align-items:center}
.ver{font-size:.6em;font-weight:600;color:var(--txt3);background:var(--cm);border-radius:6px;padding:2px 7px;margin-left:8px;letter-spacing:.02em;line-height:1.4}
.hd-r{display:flex;align-items:center;gap:12px}
.hd .live{display:flex;align-items:center;gap:5px;font-size:.8em;color:var(--txt2)}
.dot{width:7px;height:7px;border-radius:50%;background:var(--grn)}
.tb{width:36px;height:36px;border-radius:10px;border:1px solid var(--bd);background:var(--card);cursor:pointer;display:flex;align-items:center;justify-content:center;color:var(--txt2);transition:transform .15s,background .15s,color .15s}
.tb svg{width:18px;height:18px;fill:none;stroke:currentColor;stroke-width:2;stroke-linecap:round;stroke-linejoin:round}
.tb:active{transform:scale(.92);background:var(--cm);color:var(--txt)}
#icoMoon{display:none}
body.dark #icoSun{display:none}
body.dark #icoMoon{display:block}
/* —— 卡片 —— */
.card{background:var(--card);border:1px solid var(--bd);border-radius:12px;padding:16px;margin-bottom:12px;box-shadow:var(--sh)}
.ch{display:flex;align-items:center;justify-content:space-between;gap:10px;min-height:36px;padding:0 0 10px;margin-bottom:12px;border-bottom:1px solid var(--bd)}
.ch .t{font-size:1em;font-weight:700;display:flex;align-items:center;gap:6px}
.snds{display:flex;align-items:center;gap:6px;flex:0 0 auto}
.sbtn{display:flex;align-items:center;justify-content:center;width:32px;height:28px;padding:0;border-radius:9px;border:1px solid transparent;background:var(--bs);cursor:pointer;font-family:inherit;color:var(--blue);transition:all .16s}
.sbtn svg{width:15px;height:15px;flex:0 0 15px;fill:currentColor;stroke:currentColor}
.sbtn svg .slash{display:none;fill:none;stroke:currentColor;stroke-width:2.2;stroke-linecap:round}
.sbtn:active{transform:scale(.92)}
.sbtn:not(.on){background:var(--cm);border-color:var(--bd);color:var(--txt3)}
.sbtn:not(.on) svg .slash{display:block}
/* —— 实时状态 —— */
.live-grid{display:grid;grid-template-columns:1fr 1fr 1fr;gap:8px}
.live-left{grid-column:span 2;display:flex;flex-direction:column;align-items:center;justify-content:center;background:var(--card);border:1px solid var(--bd);border-radius:8px;padding:5px;min-height:0}
#oled{width:100%;max-width:238px;display:block;margin:0 auto;border-radius:4px;background:#000;border:none;image-rendering:pixelated}
.st{background:var(--card);border:1px solid var(--bd);border-radius:8px;padding:7px 5px 6px;text-align:center;transition:color .3s,border-color .3s}
.sv-mini{display:flex;flex-direction:column;align-items:center;justify-content:center;padding:6px 2px;gap:2px}
.sv-mini .sv-svg{width:72px;height:72px;margin-bottom:2px}
.sv-mini .v{font-size:.93em;font-weight:700;color:var(--blue);font-variant-numeric:tabular-nums}
.svtag{font-size:.72em;color:var(--txt3);font-weight:400;margin-left:3px;vertical-align:middle}
.lg3{display:grid;grid-template-columns:1fr 1fr 1fr;gap:7px;margin-top:9px}
.mst{display:flex;align-items:center;justify-content:center;gap:6px;padding:9px 4px}
.mst svg{width:22px;height:22px;flex:0 0 22px}
.mst svg path{fill:none;stroke:var(--txt3);stroke-width:1.8;stroke-linecap:round;stroke-linejoin:round;transition:all .3s}
.mw{display:flex;flex-direction:column;justify-content:center;line-height:1.25;min-width:0}
.mst .v{font-size:.82em;font-weight:700;color:var(--txt3);white-space:nowrap;transition:color .3s}
.mst .l{font-size:.75em;color:var(--txt3);white-space:nowrap;margin-top:1px}
.mst.on svg path{fill:var(--ac);stroke:var(--ac)}
.mst svg .k-hd,.mst svg .k-lid{fill:none;stroke-width:2.2;stroke-linecap:round}  /* 水壶把手/壶盖是开放路径：点亮时只描边，不填充成一坨 */
.mst.on .v{color:var(--ac)}
/* 状态提示行：同一时刻只显示一条（含义 + 下一步），没有要说的就整行隐藏；操作中/故障不在这里（走顶部条） */
.note{display:none;align-items:center;gap:8px;width:100%;margin:9px 0 0;padding:9px 12px;border-radius:8px;font-size:.8em;font-weight:600;line-height:1.4;white-space:nowrap}
.note.show{display:flex}
.note.ok{background:var(--gs);color:var(--grn)}
.note.info{background:var(--ws);color:var(--warn)}
.note.warn{background:var(--rs);color:var(--red)}
.note .nic{flex:0 0 auto}
#cPot{cursor:pointer}
/* —— 取水烧水 —— */
.subttl{display:flex;justify-content:space-between;align-items:baseline;gap:10px;font-size:.8em;color:var(--txt2);margin-bottom:8px;font-weight:600}
.subttl span{color:var(--txt3);font-weight:400;text-align:right}
.keyrow{display:flex;gap:12px;justify-content:center;align-items:center}
.keybtn{flex:1;max-width:140px;height:62px;border-radius:14px;border:2px solid var(--bd2);background:linear-gradient(145deg,var(--card) 0%,var(--cm) 100%);color:var(--txt);display:flex;flex-direction:column;align-items:center;justify-content:center;cursor:pointer;user-select:none;-webkit-user-select:none;-webkit-touch-callout:none;touch-action:pan-y;transition:all .12s;font-family:inherit;box-shadow:0 3px 6px rgba(31,27,23,.12),inset 0 1px 0 rgba(255,255,255,.3)}
.keybtn .kn{font-size:.93em;font-weight:800;line-height:1.25}
.keybtn .kd{font-size:.79em;color:var(--txt2);line-height:1.25}
.keybtn .kl{font-size:.75em;color:var(--txt3);line-height:1.25}
.keybtn.down{background:var(--bs);border-color:var(--blue);transform:translateY(2px);box-shadow:0 1px 3px rgba(31,27,23,.08),inset 0 1px 2px rgba(0,0,0,.1)}
.sep{border-top:1px solid var(--bd);margin:14px 0;padding-top:12px}
.lvl{display:flex;align-items:baseline;justify-content:center;gap:5px;padding:2px 0 6px}
.lvl .n{font-size:2.15em;font-weight:800;letter-spacing:-.03em;line-height:1;font-variant-numeric:tabular-nums}
.lvl em{font-style:normal;font-size:.82em;color:var(--txt2);font-weight:600}
.lvl .i{font-size:.79em;color:var(--txt2)}
input[type=range]{width:100%;height:32px;-webkit-appearance:none;appearance:none;background:transparent;--p:0%}
input[type=range]::-webkit-slider-runnable-track{height:4px;border-radius:2px;background:linear-gradient(to right,var(--blue) var(--p),var(--bd2) var(--p))}
input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:22px;height:22px;border-radius:50%;background:var(--card);border:2px solid var(--blue);box-shadow:0 1px 4px rgba(0,0,0,.2);margin-top:-9px}
input[type=range]::-moz-range-track{height:4px;border-radius:2px;background:var(--bd2)}
input[type=range]::-moz-range-progress{height:4px;border-radius:2px;background:var(--blue)}
input[type=range]::-moz-range-thumb{width:22px;height:22px;border-radius:50%;background:var(--card);border:2px solid var(--blue)}
.btn{border:1px solid var(--bd);cursor:pointer;border-radius:8px;font-family:inherit;font-weight:600;font-size:.9em;min-height:46px;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:1px;transition:all .15s;background:var(--card);color:var(--txt)}
.btn:active{transform:scale(.97);filter:brightness(.9)}
.btn.run{box-shadow:0 0 0 3px rgba(0,97,164,.28)}
.bs{font-weight:400;font-size:.75em;color:var(--txt2);line-height:1.3}
.bw{background:var(--blue);border-color:var(--blue);color:#fff;box-shadow:0 2px 6px rgba(0,97,164,.18)}
.bd2{background:var(--red);border-color:var(--red);color:#fff}
.bw .bs,.bd2 .bs{color:rgba(255,255,255,.75)}
.bsb{background:var(--bs);border-color:var(--bs);color:var(--blue)}
.bsw{background:var(--ws);border-color:var(--ws);color:var(--warn)}
.bs2{min-height:38px;padding:6px 14px;border-radius:6px;font-size:.86em;flex-direction:row;gap:6px}
.acts{display:grid;grid-template-columns:1fr 1fr 1fr;gap:8px;margin-top:10px}
.stopbtn{width:100%;margin-top:10px;min-height:42px;border-radius:9px;border:1px solid rgba(194,65,12,.3);background:var(--rs);color:var(--red);font-family:inherit;font-size:.9em;font-weight:600;cursor:pointer;transition:all .12s}
.stopbtn:active{filter:brightness(.92);transform:translateY(1px)}
/* —— 折叠区 —— */
.sect{background:var(--card);border:1px solid var(--bd);border-radius:12px;margin-bottom:12px;box-shadow:var(--sh);overflow:hidden}
.sh2{display:flex;align-items:center;padding:14px 16px;cursor:pointer;gap:12px;min-height:64px}
.sh2:active{background:var(--cm)}
.sh2 .ic{width:36px;height:36px;border-radius:9px;display:flex;align-items:center;justify-content:center;flex-shrink:0}
.sh2 .ic svg{width:20px;height:20px;fill:none;stroke:currentColor;stroke-width:2;stroke-linecap:round;stroke-linejoin:round}
.sh2 .if{flex:1;min-width:0}
.sh2 .nm{font-size:.96em;font-weight:700}
.sh2 .ds{font-size:.79em;color:var(--txt3);margin-top:1px}
.sh2 .cv{color:var(--txt3);font-size:14px;transition:transform .2s}
.sect.open .sh2 .cv{transform:rotate(180deg)}
.sb{display:none;border-top:1px solid var(--bd);padding:12px 16px 16px}
.sect.static .sh2{cursor:default}
.sect.static .sb{display:block!important}
.sect.open .sb{display:block}
.stats{display:grid;grid-template-columns:1fr 1fr 1fr;gap:8px;margin-bottom:10px}
.stats .st .v{font-size:.95em;font-weight:700;color:var(--txt)}
.stats .st .l{font-size:.75em;color:var(--txt3);margin-top:1px}
.hint{font-size:.75em;color:var(--txt3)}
.lnk{background:none;border:none;font-family:inherit;font-size:.86em;font-weight:600;color:var(--red);text-decoration:underline;text-underline-offset:3px;cursor:pointer;min-height:36px;padding:0 6px;white-space:nowrap}
.logs{font-family:Menlo,Consolas,monospace;font-size:.8em;color:var(--txt2);line-height:1.9;background:var(--bg);border-radius:6px;padding:10px 12px;height:140px;overflow-y:auto;border:1px solid var(--bd);white-space:pre-wrap}
.row{display:flex;align-items:center;justify-content:space-between;gap:10px;padding:12px 0}
.row+.row{border-top:1px solid var(--bd)}
.row.col{flex-direction:column;align-items:stretch}
.row .lb{font-size:.93em;font-weight:500}
.row .lb small{display:block;font-size:.79em;color:var(--txt2);font-weight:400;margin-top:2px}
.sw{width:46px;height:28px;border-radius:14px;background:var(--sw);cursor:pointer;position:relative;transition:background .2s;flex-shrink:0}
.sw::after{content:'';position:absolute;top:2px;left:2px;width:24px;height:24px;border-radius:50%;background:#fff;box-shadow:0 1px 3px rgba(0,0,0,.25);transition:left .2s}
.sw.on{background:var(--grn)}
.sw.on::after{left:20px}
.seg{display:flex;background:var(--cm);border-radius:7px;padding:2px;gap:2px}
.sg{flex:1;padding:8px 6px;border-radius:5px;border:none;background:transparent;color:var(--txt2);font-family:inherit;font-size:.86em;font-weight:600;text-align:center;cursor:pointer;transition:all .2s;white-space:nowrap}
.sg.act{background:var(--card);color:var(--txt);box-shadow:0 1px 3px rgba(0,0,0,.1)}
.ig{display:flex;gap:8px;align-items:flex-end}
.if2{flex:1;text-align:center}
.if2 .fl{font-size:.79em;color:var(--txt3);margin-bottom:4px;font-weight:500}
input[type=number]{background:var(--card);color:var(--txt);border:1px solid var(--bd2);border-radius:6px;padding:9px 6px;text-align:center;font-family:inherit;font-size:1.1em;font-weight:600;width:100%;outline:none;-moz-appearance:textfield;appearance:textfield}
input[type=number]::-webkit-inner-spin-button,input[type=number]::-webkit-outer-spin-button{-webkit-appearance:none;margin:0}
input[type=number]:focus{border-color:var(--blue)}
.tmrow{display:flex;align-items:center;justify-content:flex-end;margin:4px 0 2px}
.tmrow input[type=time]{background:var(--card);color:var(--txt);border:1.5px solid var(--bd2);border-radius:9px;padding:8px 10px;font-family:inherit;font-size:1.15em;font-weight:700;text-align:center;outline:none;letter-spacing:.03em;font-variant-numeric:tabular-nums;width:204px}
.tmrow input[type=time]:focus{border-color:var(--blue)}
.ft{border-top:1px solid var(--bd);padding-top:6px;text-align:right}
.sv{font-size:2.4em;font-weight:800;text-align:center;letter-spacing:-.03em;padding:2px 0 6px;font-variant-numeric:tabular-nums}
.adj{display:grid;grid-template-columns:repeat(6,1fr);gap:6px;margin-top:8px}
.adj3{display:grid;grid-template-columns:repeat(3,1fr);gap:6px;margin-top:6px}
.adj .btn,.adj3 .btn{min-height:38px;padding:2px 4px;font-size:.86em;border-radius:6px;white-space:nowrap}
.fold{border-top:1px solid var(--bd);margin-top:12px;padding-top:8px}
.fold-hd{display:flex;align-items:center;justify-content:space-between;cursor:pointer;padding:6px 0;min-height:40px}
.fold-t{font-size:.9em;font-weight:600;color:var(--txt2);display:flex;flex-direction:column;gap:1px}
.fold-t small{font-size:.79em;color:var(--txt3);font-weight:400}
.fold-cv{font-size:.8em;color:var(--txt3);transition:transform .2s}
.fold.open .fold-cv{transform:rotate(180deg)}
.fold-bd{display:none;padding-top:8px}
.fold.open .fold-bd{display:block}
.fold-tip{text-align:center;color:var(--txt3);font-size:.79em;margin-top:10px}
/* 内存行：已用 / 剩余 + 百分比条（80 KB 总量；>70% 琥珀，>85% 红） */
.stats3{display:grid;grid-template-columns:repeat(3,1fr);gap:8px}
.st3{border:1px solid var(--bd);border-radius:10px;padding:10px 8px 9px;display:flex;flex-direction:column;align-items:center;text-align:center;min-width:0}
.st3 .v{height:1.6em;font-size:1.08em;font-weight:800;color:var(--txt);display:flex;align-items:center;justify-content:center;gap:6px;line-height:1.3;white-space:nowrap}
.st3 .l{height:1.4em;font-size:.72em;color:var(--txt3);line-height:1.4;display:flex;align-items:center;justify-content:center;white-space:nowrap}
.st3 .f{height:18px;margin-top:auto;display:flex;align-items:center;justify-content:center;width:100%;font-size:.72em;color:var(--txt3)}
.st3 .mem-b{width:100%;margin:0}
.rddot{display:inline-block;width:8px;height:8px;border-radius:50%;background:var(--txt3);vertical-align:middle;transition:background .2s;flex:0 0 8px}
.rddot.on{background:var(--grn);box-shadow:0 0 0 3px var(--gs)}
.st3 .lnk{font-size:1em;font-weight:600;padding:0;line-height:1.4;white-space:nowrap;color:var(--red);text-decoration:underline;text-underline-offset:2px}
.blk-t{font-size:.76em;font-weight:700;color:var(--txt3);letter-spacing:.08em;margin:0 0 10px}
.fold-sub{font-size:.76em;font-weight:700;color:var(--txt3);letter-spacing:.08em;margin:8px 0 4px}
.sub-sep{border-top:1px dashed var(--bd);margin:14px 0 4px}
.fold-bd .sv{font-size:2em;padding:0 0 2px}
.mem-b{height:6px;border-radius:3px;background:var(--bd);margin-top:5px;overflow:hidden}
.mem-b i{display:block;height:100%;width:0;background:var(--grn);border-radius:3px;transition:width .4s}
/* 手动控制锁：默认锁定，解锁 60 秒无操作自动回锁；滑块竖划滚屏、横划调值、松手才执行 */
input[type=range]{touch-action:pan-y}
/* 调试预设按钮：按风险等级着色（复位=安全/绿，放水=常规/蓝，深压=用力/琥珀），微调按钮保持素色 */
.pre-safe{background:var(--gs);color:var(--grn);border-color:transparent}
.pre-water{background:var(--bs);color:var(--blue);border-color:transparent}
.pre-deep{background:var(--ws);color:var(--warn);border-color:transparent}
/* —— 雷达记录 —— */
.hm{display:grid;grid-template-columns:1.7em repeat(24,1fr);gap:2px;margin:4px 0 2px}
.hm i{display:block;height:15px;border-radius:2px;background:var(--cm)}
.hm .dl{font-size:.62em;color:var(--txt3);line-height:15px;text-align:right;padding-right:2px;cursor:pointer}
.hm i{cursor:pointer}
.hm i.sel{box-shadow:inset 0 -2px 0 var(--blue)}  /* 选中行：一条虚线下划线，不逐格描框 */
.hm .dl.sel{color:var(--blue);font-weight:700}
.blk-t .hint{font-weight:400;letter-spacing:0}
.fold-sub{display:flex;align-items:baseline;gap:8px}
.fold-sub small{font-size:.9em;font-weight:400;color:var(--txt3);letter-spacing:0}
.ig3{display:grid;grid-template-columns:repeat(3,1fr);gap:8px;margin-top:8px}
.bmp{width:100%;margin-top:10px;background:var(--blue);border-color:var(--blue);color:#fff;font-weight:700}
.bmp:active{opacity:.85}
/* ---- 活动与烧水（图表卡）---- */
.sect.static .sb{padding:12px 12px 16px}
.cv-card{padding:14px 10px 16px}
.cv-body{margin:0}
.cv-hl{display:flex;gap:12px;align-items:center;user-select:none;-webkit-tap-highlight-color:transparent;font-size:.68em;color:var(--txt3);font-weight:400}
.cv-hl .li{display:inline-flex;align-items:center;cursor:pointer;border-radius:6px;padding:1px 2px}
.cv-hl .li:active{background:var(--cm)}
.cv-hl i.g{display:inline-block;width:11px;height:11px;border-radius:3px;background:var(--act);vertical-align:-1px;margin-right:5px}
.cv-hl em{display:inline-block;width:10px;height:14px;vertical-align:-2px;margin-right:5px}
.cv-hl em svg{display:block;width:10px;height:14px}
.cv-hl em path{fill:var(--boil)}
.sect.static .sb{padding:12px 12px 16px}
.cv-h{display:flex;justify-content:space-between;align-items:center;margin:0 0 10px}
.cv-h .t{font-size:.86em;font-weight:700;color:var(--txt);letter-spacing:.02em}
.cv-h .lg{display:flex;gap:14px;align-items:center;font-size:.68em;color:var(--txt3);margin:0}
.cv-h .lg i.g{display:inline-block;width:10px;height:10px;border-radius:2px;background:var(--grn);vertical-align:-1px;margin-right:5px}
.cv-h .lg em{display:inline-block;width:7px;height:10px;vertical-align:-1px;margin-right:5px}
.cv-h .lg em svg{display:block;width:7px;height:10px}
.cv-h .lg em path{fill:#1E88E5}
.hm2{display:flex;flex-direction:column;gap:3px;margin:0}
.hrow{display:grid;grid-template-columns:1.1em repeat(24,1fr);gap:2px;align-items:center;border-radius:7px;padding:2px 2px 2px 0;cursor:pointer;transition:background .15s}
.hrow.sel{background:rgba(0,122,255,.10);box-shadow:inset 3px 0 0 var(--blue)}
.hrow:active{background:rgba(0,122,255,.06)}
.hrow i{position:relative;display:block;height:20px;border-radius:3px;background:var(--cm)}
.hrow i:active{opacity:.75}
.hrow i em{position:absolute;bottom:1px;left:calc(50% - 3px);width:6px;height:9px}
.hrow i em svg{display:block;width:6px;height:9px}
.hrow i em path{fill:var(--boil)}
.hrow i em:first-child+em{left:auto;right:1px}
.hrow .dl{font-size:.58em;color:var(--txt3);line-height:20px;text-align:right;padding-right:1px;transition:color .15s}
.hrow.sel .dl{color:var(--blue);font-weight:700}
.hm-x{display:grid;grid-template-columns:1.1em repeat(24,1fr);gap:2px;font-size:.56em;color:var(--txt3);margin:3px 0 0}
.cv-div{height:1px;background:var(--bd);margin:18px 0 14px}
.cv-srow{display:flex;justify-content:space-between;align-items:baseline;gap:10px;margin:0 0 9px}
.hm-tip{font-size:.62em;color:var(--txt3);text-align:right;margin:4px 0 0}
.cv-sum{font-size:.8em;color:var(--txt2);line-height:1.6;margin:0}
.cv-sum b{color:var(--boil);font-weight:600}
.tl{position:relative;height:24px;border-radius:5px;background:var(--cm);margin:0}
.tl b{top:6px;height:12px}
.tl u{top:5px;height:14px}
.tl s{top:3px;height:18px}
.cv-lg2{display:flex;gap:14px;align-items:center;font-size:.66em;color:var(--txt3);margin:7px 0 0}
.cv-lg2 i{display:inline-block;width:12px;height:7px;border-radius:2px;background:var(--grn);vertical-align:middle;margin-right:4px}
.cv-lg2 .p i{width:2px;height:10px;background:var(--txt3)}
.cv-lg2 .b i{width:2px;height:10px;background:var(--boil)}
.lg em{display:inline-block;width:8px;height:11px;vertical-align:middle;margin-right:5px}.lg em svg{display:block;width:8px;height:11px}.lg em path{fill:#5AB2FF}
.tl7 .dl{font-size:.66em;color:var(--txt3);text-align:right;cursor:pointer;line-height:22px}
.tl7 .tl{height:22px;cursor:pointer}
.tl7 .tl b{top:5px;height:12px;min-width:2px}
.tl7 .tl u{top:4px;height:14px}
.tl7 .tl s{top:2px;height:18px}
.tl7.sel .dl{color:var(--blue);font-weight:700}
.tl7.sel .tl{box-shadow:0 0 0 1.5px var(--blue)}
.tl7-x{display:grid;grid-template-columns:2.2em 1fr;gap:6px;font-size:.6em;color:var(--txt3);margin:0 0 8px}
.tl7-x div{display:flex;justify-content:space-between}
.xsum{font-size:.8em;color:var(--txt2);margin:0 0 10px;line-height:1.6}
.hm-x{display:grid;grid-template-columns:1.7em repeat(24,1fr);gap:2px;font-size:.58em;color:var(--txt3);margin:1px 0 10px}
.tl{position:relative;height:28px;border-radius:6px;background:var(--cm);margin:4px 6px 2px}
.tl b{position:absolute;top:7px;height:14px;border-radius:2px;background:var(--grn);min-width:2px}
.tl u{position:absolute;top:5px;width:2px;height:18px;background:var(--txt3);opacity:.55}
.tl s{position:absolute;top:4px;width:2px;height:20px;background:var(--boil);border-radius:1px;box-shadow:0 0 0 0.9px #fff}
.tl-x{display:flex;justify-content:space-between;font-size:.6em;color:var(--txt3);margin:0 0 6px}
.lg{display:flex;gap:12px;flex-wrap:wrap;align-items:center;font-size:.68em;color:var(--txt3);margin:4px 0 10px}
.lg i{display:inline-block;width:14px;height:8px;border-radius:2px;background:var(--grn);vertical-align:middle;margin-right:4px}
.lg .p i{width:2px;height:11px;background:var(--txt3)}.lg .b i{width:3px;height:11px;background:var(--red)}
.rlogs .p{color:var(--txt3)}
.lnks{display:flex;gap:10px;align-items:center;white-space:nowrap}
.rlogs{font-family:Menlo,Consolas,monospace;font-size:.78em;color:var(--txt2);line-height:1.9;background:var(--bg);border-radius:6px;padding:10px 12px;max-height:220px;overflow-y:auto;border:1px solid var(--bd)}
.tools{display:flex;justify-content:space-between;align-items:center;gap:10px;margin:0 0 10px}
.tools .hint{flex:1;min-width:0}
.tools .lnk{font-size:.8em;white-space:nowrap}
.tools .lnk+.lnk{margin-left:14px}
.rlogs .day{display:block;margin-top:8px}
.rlogs .day:first-child{margin-top:0}
.rlogs .tm{display:block;color:var(--txt3);font-size:.95em}
.rlogs .tm b{color:var(--txt2);font-weight:600}
.blk-t.wrap{flex-wrap:wrap;gap:4px 10px}
.stats .st{padding:10px 6px}
.rlogs b{color:var(--txt)}
#oled{cursor:pointer}
/* —— 弹窗 / 提示 —— */
.cf-o{position:fixed;inset:0;background:rgba(0,0,0,.5);z-index:100;display:none;align-items:center;justify-content:center;padding:20px}
.cf-m{background:var(--card);border:1px solid var(--bd);border-radius:14px;padding:24px;width:100%;max-width:320px;text-align:center}
.cf-m h3{font-size:1.05em;margin-bottom:10px;font-weight:600}
.cf-m p{font-size:.9em;color:var(--txt2);margin-bottom:18px;line-height:1.6}
.cf-b{display:flex;gap:10px}
.cf-b .btn{flex:1;min-height:44px}
.toast{position:fixed;bottom:calc(80px + env(safe-area-inset-bottom));left:50%;opacity:0;transform:translateX(-50%) translateY(50px);background:var(--card);color:var(--txt);border:1px solid var(--bd);box-shadow:0 4px 16px rgba(0,0,0,.16);border-radius:10px;padding:10px 18px;font-size:.9em;font-weight:600;z-index:999;transition:transform .25s,opacity .25s;pointer-events:none;max-width:calc(100% - 40px);white-space:normal;text-align:center;line-height:1.4}
.toast.show{opacity:1;transform:translateX(-50%) translateY(0)}

/* —— 卡片底部折叠（烧水记录 / 雷达记录）—— */
.cv-card .fold{margin-top:16px;padding-top:0;border-top:1px solid var(--bd)}
.cv-card .fold-hd{display:flex;align-items:center;justify-content:space-between;gap:10px;min-height:52px;padding:6px 0;cursor:pointer}
.cv-card .fold-t{display:flex;flex-direction:row;align-items:center;gap:9px;font-size:.94em;font-weight:700;color:var(--txt);flex:1;min-width:0;white-space:nowrap}
.cv-card .fold-t .ic{width:28px;height:28px;min-width:28px;border-radius:8px;display:flex;align-items:center;justify-content:center;flex:0 0 28px;margin:0}
.cv-card .fold-t .ic svg{width:15px;height:15px;fill:none;stroke:currentColor;stroke-width:2;stroke-linecap:round;stroke-linejoin:round}
.cv-card .fold-t small{font-size:.86em;font-weight:400;color:var(--txt3);white-space:nowrap;overflow:hidden;text-overflow:ellipsis;min-width:0}
.cv-card .fold-bd{padding-top:6px}
.cv-card .fold-bd .sb{display:block!important;border-top:none;padding:0}

/* —— 统一折叠语言：二级条目 = 无底色线性图标 + 单行标题 + 更矮 —— */
.fold-hd{display:flex;align-items:center;justify-content:space-between;gap:10px;min-height:46px;padding:2px 0;cursor:pointer}
.fold-t{display:flex;flex-direction:row;align-items:center;gap:9px;font-size:.9em;font-weight:700;color:var(--txt);flex:1;min-width:0;white-space:nowrap}
.fold-t .ic{width:auto;height:auto;min-width:0;background:none!important;border-radius:0;flex:0 0 auto;color:var(--txt3);display:flex;align-items:center}
.fold-t .ic svg{width:17px;height:17px;fill:none;stroke:currentColor;stroke-width:1.9;stroke-linecap:round;stroke-linejoin:round}
.fold-t small{font-size:.9em;font-weight:400;color:var(--txt3);white-space:nowrap;overflow:hidden;text-overflow:ellipsis;min-width:0}
.fold-cv{font-size:.78em;color:var(--txt3)}
.fold-bd{padding-top:8px}
.cv-card .fold{margin-top:14px}
.cv-card .fold-t{font-size:.9em}

/* —— 折叠标题再压矮 + 严格垂直居中 —— */
.fold-hd{min-height:38px;padding:0;align-items:center;display:flex}
.fold-t{line-height:1.2;align-items:center;display:flex;gap:8px}
.fold-t small{line-height:1.2;position:relative;top:0}
.fold-cv{line-height:1;display:flex;align-items:center}
.cv-card .fold{margin-top:11px}
.cv-card .fold-hd{min-height:38px;padding:0}
.cv-card .fold-t{gap:8px}

.tools.foot{margin:14px 0 0;padding-top:12px;border-top:1px solid var(--bd)}


/* —— ⋯ 菜单：三处统一 —— */
.menu-wrap{position:relative;display:flex;align-items:center;flex:0 0 auto}
.more{border:none;background:none;font-size:1.15rem;color:var(--txt3);padding:2px 7px;line-height:1;letter-spacing:2px;border-radius:7px;cursor:pointer}
.more:active{background:var(--cm)}
.menu{display:none;position:absolute;right:0;top:calc(100% + 6px);background:var(--card);border:1px solid var(--bd);border-radius:11px;box-shadow:0 6px 20px rgba(31,27,23,.12);padding:5px;min-width:150px;z-index:40}
.menu-wrap.open .menu{display:block}
.menu button{display:block;width:100%;text-align:left;border:none;background:none;padding:10px 12px;font-family:inherit;font-size:.86rem;font-weight:500;color:var(--txt);border-radius:8px;cursor:pointer}
.menu button:active{background:var(--cm)}
.menu button.danger{color:var(--red)}

/* —— 标定值：输入框与保存按钮收小 —— */
.ig3 .if2 .fl{font-size:.74em;margin-bottom:3px}
.ig3 input[type=number]{padding:6px 4px;font-size:.98em;border-radius:7px}
.bmp{min-height:38px;font-size:.86em;margin-top:9px;border-radius:9px}

/* —— 标定值：一行（三个输入 + 保存）—— */
.ig4{display:grid;grid-template-columns:1.15fr 1.15fr 1.3fr auto;gap:8px;align-items:end;margin-top:8px}
.ig4 .if2 .fl{font-size:.72em;margin-bottom:3px;white-space:nowrap}
.ig4 input[type=number]{padding:7px 4px;font-size:.96em;border-radius:7px}
.ig4 .bmp{width:auto;margin:0;min-height:36px;padding:0 14px;font-size:.82em;border-radius:8px;white-space:nowrap}

/* —— 标定区说明：一组要点，统一字号与对齐 —— */
.notes{margin-top:14px;padding-top:11px;border-top:1px dashed var(--bd);display:flex;flex-direction:column;gap:6px}
.notes .ni{font-size:.74em;color:var(--txt3);line-height:1.5;position:relative;padding-left:12px}
.notes .ni::before{content:'';position:absolute;left:2px;top:.55em;width:4px;height:4px;border-radius:50%;background:var(--bd2)}
.notes .ni b{color:var(--txt2);font-weight:700}

/* 精确控制折叠：不占位时也能一眼看到当前档位 */
.ctrlfold .subttl{display:none}

/* —— 层级：折叠标题 > 分组标签 —— */
.fold-bd .lb{font-size:.78em;font-weight:600;color:var(--txt3);letter-spacing:.02em}
.fold-bd .lb small{font-size:.95em;font-weight:400;color:var(--txt3);margin-top:3px;line-height:1.5}
.fold-bd>.row:first-child{padding-top:4px}

/* —— 分组标签统一（卡片内的一级小标题）—— */
.blk-t,.fold-sub,.subttl{font-size:.78em;font-weight:600;color:var(--txt3);letter-spacing:.02em}
.blk-t{margin:0 0 10px}
.fold-sub{margin:10px 0 4px}
.subttl span,.blk-t .hint{font-weight:400;color:var(--txt3)}
.live.off{opacity:.45}
.pin-o{position:fixed;inset:0;background:rgba(0,0,0,.5);z-index:100;display:flex;align-items:center;justify-content:center;padding:20px}
.pin-m{background:var(--card);border:1px solid var(--bd);border-radius:14px;padding:24px;width:100%;max-width:320px;text-align:center}
.pin-m h3{font-size:1.05em;margin-bottom:16px;font-weight:600}
.pin-i{background:var(--cm);color:var(--txt);border:1px solid var(--bd);border-radius:8px;padding:10px;font-family:inherit;font-size:1.1em;width:100%;text-align:center;letter-spacing:4px;outline:none}
.pin-i:focus{border-color:var(--blue)}
.pin-i.error{border-color:var(--red);animation:shk .3s}
.pin-e{font-size:.8em;color:var(--red);min-height:1.4em;margin:4px 0 2px;text-align:center}
.pin-b{display:flex;gap:10px;margin-top:14px}
.pin-b .btn{flex:1;min-height:44px}
</style>
</head>
<body>
<div class="pin-o" id="gate">
<div class="pin-m">
<h3>🔒 Water Add</h3>
<input type="password" class="pin-i" id="pw" placeholder="密码" autocomplete="off" autocapitalize="off" autocorrect="off" spellcheck="false" onkeydown="if(event.key==='Enter')login()">
<div class="pin-e" id="pinMsg"></div>
<div class="pin-b"><button class="btn" onclick="pw.value=''">清除</button><button class="btn bw" id="btnLogin" onclick="login()">解锁</button></div>
</div></div>


<!-- 吸顶状态条：预览新增元素，内容来自设备当前操作（接水 / 接水+加热 / 只加热）与 OLED 上正在显示的秒数 -->
<div class="topbar" id="topbar"><div class="tb-in"><div class="dot" id="tbDot"></div><div class="lb" id="tbLb"></div><div class="cd" id="tbCd"></div><button class="sp" id="tbBtn" onclick="spClick()">停止</button></div></div>

<div class="hd">
<div class="t">Water Add<small class="ver" id="verTxt"></small></div>
<div class="hd-r"><div class="live" id="live"><div class="dot"></div><span id="liveTxt">在线</span></div><button class="tb" onclick="toggleTheme()" id="tBtn" aria-label="切换日间/夜间"><svg id="icoSun" viewBox="0 0 24 24"><circle cx="12" cy="12" r="4"/><path d="M12 2v2.5M12 19.5V22M2 12h2.5M19.5 12H22M4.9 4.9l1.8 1.8M17.3 17.3l1.8 1.8M4.9 19.1l1.8-1.8M17.3 6.7l1.8-1.8"/></svg><svg id="icoMoon" viewBox="0 0 24 24"><path d="M20 14.5A8 8 0 0 1 9.5 4a8 8 0 1 0 10.5 10.5z"/></svg></button></div>
</div>

<!-- 实时状态：OLED 为真机显存镜像（128×64 → 2 倍像素放大），待机时真机灭屏，这里同样是黑的 -->
<div class="card">
<div class="ch"><span class="t">📺 实时状态</span></div>
<div class="live-grid">
<div class="live-left"><canvas id="oled" width="256" height="128"></canvas></div>
<div class="st sv-mini"><svg class="sv-svg" viewBox="0 0 56 56"><path d="M 10 28 A 18 18 0 0 1 46 28" fill="none" stroke="var(--txt3)" stroke-width="1.5" stroke-dasharray="2,3"/><rect x="16" y="36" width="24" height="14" rx="2.5" fill="var(--cm)" stroke="var(--txt3)" stroke-width="1"/><rect x="10" y="39" width="5" height="5" rx="1" fill="var(--cm)" stroke="var(--txt3)" stroke-width=".5"/><rect x="41" y="39" width="5" height="5" rx="1" fill="var(--cm)" stroke="var(--txt3)" stroke-width=".5"/><rect x="23" y="28" width="10" height="10" fill="var(--cm)" stroke="var(--txt3)" stroke-width=".5"/><circle cx="28" cy="28" r="4" fill="#fff" stroke="var(--txt2)" stroke-width="1.5"/><line id="svArm" x1="28" y1="28" x2="28" y2="9" stroke="var(--blue)" stroke-width="3" stroke-linecap="round"/><circle cx="28" cy="28" r="2" fill="var(--blue)"/></svg><div class="v"><span id="svDeg">0</span>°<span class="svtag">舵机</span></div></div>
</div>
<div class="lg3">
<div class="st mst" id="cHeat" style="--ac:var(--red)"><svg viewBox="0 0 24 24"><path d="M8.5 14.5A2.5 2.5 0 0 0 11 12c0-1.38-.5-2-1-3-1.072-2.143-.224-4.054 2-6 .5 2.5 2 4.9 4 6.5 2 1.6 3 3.5 3 5.5a7 7 0 1 1-14 0c0-1.153.433-2.294 1-3a2.5 2.5 0 0 0 2.5 2.5z"/></svg><div class="mw"><div class="v">待机</div><div class="l">加热灯</div></div></div>
<div class="st mst on" id="cPot" style="--ac:var(--grn)"><svg viewBox="0 0 24 24"><g transform="translate(-1.1 -1.0) scale(1.09)"><path class="k-body" d="M4 7.4c0-.9.7-1.6 1.6-1.6h9.8c.9 0 1.6.7 1.6 1.6v7c0 3.1-2.5 5.6-5.6 5.6h-1.8C6.5 20 4 17.5 4 14.4z"/><path class="k-hd" d="M17.4 10.2h1.2c1.6 0 2.8 1.2 2.8 2.8s-1.2 2.8-2.8 2.8h-1.2"/><path class="k-lid" d="M9 4.4h4"/></g></svg><div class="mw"><div class="v">在位</div><div class="l">水壶</div></div></div>
<div class="st mst" id="cWater" style="--ac:var(--blue)"><svg viewBox="0 0 24 24"><path d="M12 22a7 7 0 0 0 7-7c0-2-1-3.9-3-5.5s-3.5-4-4-6.5c-.5 2.5-2 4.9-4 6.5C6 11.1 5 13 5 15a7 7 0 0 0 7 7z"/></svg><div class="mw"><div class="v">无水</div><div class="l">壶中水</div></div></div>
</div>
<div class="note" id="note"><span class="nic" id="noteIco">✓</span><span id="noteTxt"></span></div>
</div>

<!-- 取水烧水：三按钮 = /cmd?heat=0|1|2；停止 = /stop；KEY = /key -->
<div class="card">
<div class="ch"><span class="t">💧 取水烧水</span><span class="snds">
<button class="sbtn on" title="语音播报：点按切换静音" onclick="doMute(this,'语音')"><svg viewBox="0 0 24 24"><path d="M11 5.5 6.5 9H3v6h3.5L11 18.5z"/><path d="M15 9.5a3.5 3.5 0 0 1 0 5" fill="none" stroke="currentColor" stroke-width="2.1" stroke-linecap="round"/><path d="M17.8 6.8a7.5 7.5 0 0 1 0 10.4" fill="none" stroke="currentColor" stroke-width="2.1" stroke-linecap="round"/><line class="slash" x1="4" y1="4" x2="20" y2="20"/></svg></button>
<button class="sbtn on" title="蜂鸣提示：点按切换静音" onclick="doMute(this,'蜂鸣')"><svg viewBox="0 0 24 24"><path d="M18 8.5a6 6 0 1 0-12 0c0 6.5-2.5 8.5-2.5 8.5h17S18 15 18 8.5z"/><path d="M13.7 20.5a2 2 0 0 1-3.4 0" fill="none" stroke="currentColor" stroke-width="2.1" stroke-linecap="round"/><line class="slash" x1="4" y1="4" x2="20" y2="20"/></svg></button>
</span></div>
<div class="subttl">快捷操作<span>短按 停止或亮屏 · 双击 接水 · 长按 烧水</span></div>
<div class="keyrow">
<button class="keybtn" id="wk1"><span class="kn">KEY1</span><span class="kd">低档</span><span class="kl" id="kl1">4档</span></button>
<button class="keybtn" id="wk2"><span class="kn">KEY2</span><span class="kd">高档</span><span class="kl" id="kl2">8档</span></button>
</div>

<div class="fold ctrlfold"><div class="fold-hd" onclick="this.parentElement.classList.toggle('open')"><span class="fold-t"><div class="ic"><svg viewBox="0 0 24 24"><path d="M4 8h10M18 8h2M4 16h4M12 16h8"/><circle cx="16" cy="8" r="2"/><circle cx="10" cy="16" r="2"/></svg></div>精确控制<small id="lvlSum">4 档 · ≈ 14 秒</small></span><span class="fold-cv">▾</span></div><div class="fold-bd"><div class="subttl">精确控制<span>拖动选档位</span></div>
<div class="lvl"><span class="n" id="lvlN">4</span><em>档</em><span class="i" id="lvlS">≈ 14 秒</span></div>
<input type="range" id="lvl" min="1" max="10" value="4">

<div class="acts">
<button class="btn bsb" id="bWater" onclick="cmd(0)">接水<span class="bs">压完自动停</span></button>
<button class="btn bsw" id="bHeat" onclick="cmd(2)">只加热<span class="bs">灯亮即抬</span></button>
<button class="btn bw" id="bBoil" onclick="cmd(1)">烧水<span class="bs">接水+加热</span></button>
</div>
<button class="stopbtn" onclick="doStop()">⏹ 停止（立即抬起）</button>
</div></div>



</div>

<!-- 活动足迹（图表卡）+ 底部两个折叠：烧水记录 / 雷达记录 -->
<div class="card cv-card">
<div class="ch"><span class="t">👣 活动足迹</span><span class="cv-hl"><span class="li" onclick="cycleAct(event)"><i class="g"></i>活动</span><span class="li" onclick="cycleBoil(event)"><em><svg viewBox="0 0 10 14"><path d="M5 .6C5 .6 1.2 6.2 1.2 9.2a3.8 3.8 0 0 0 7.6 0C8.8 6.2 5 .6 5 .6z" stroke="#fff" stroke-width="1.3" stroke-linejoin="round"/></svg></em>烧水</span></span></div>
<div class="cv-body">
<div class="hm2" id="xm"></div>
<div class="hm-x" id="xmX"><span></span></div>
<div class="hm-tip">0:00–24:00，点格子切换日期</div>
<div class="cv-div"></div>
<div class="cv-srow"><div class="cv-sum" id="xtT">今天 · —</div></div>
<div class="tl" id="xt"></div>
<div class="tl-x"><span>0</span><span>3</span><span>6</span><span>9</span><span>12</span><span>15</span><span>18</span><span>21</span><span>24</span></div>
<div class="cv-lg2"><span><i></i>停留</span><span class="p"><i></i>路过</span><span class="b"><i></i>烧水</span></div>
</div>
<div class="fold"><div class="fold-hd" onclick="this.parentElement.classList.toggle('open')"><span class="fold-t"><div class="ic" style="background:var(--gs);color:var(--grn)"><svg viewBox="0 0 24 24"><path d="M5 20v-7M12 20V5M19 20v-5"/></svg></div><span class="ft-n">烧水记录</span><small id="bSum">今日 --</small></span><span class="fold-cv">▾</span></div><div class="fold-bd">
<div class="sb">

<div class="stats"><div class="st"><div class="v" id="bWeek">--</div><div class="l">近 7 天</div></div><div class="st"><div class="v" id="bToday" style="color:#1E88E5">--</div><div class="l">日均</div></div><div class="st"><div class="v" id="bLast" style="font-size:1em">--</div><div class="l">上次</div></div></div>
<div class="tools"><span class="hint">每次烧水一行，失败与中止也记录</span><div class="menu-wrap"><button class="more" onclick="toggleMenu(event)">⋯</button><div class="menu"><button onclick="closeMenu();exportBoil()">导出 CSV</button><button class="danger" onclick="closeMenu();cfClear.style.display='flex'">清除记录</button></div></div></div>
<div class="logs" id="logs">[12-06 日 20:38] 接水+加热 4档 → 烧水完成，烧水279秒（系数20.0），共297秒
[12-06 日 20:31] 只加热 → 烧水完成，烧水285秒（系数20.0），共287秒
[12-06 日 19:58] 接水 4档 → 用户停止，共3秒
[12-06 日 19:57] 接水+加热 4档 → 加热失败，共8秒
[12-06 日 19:05] 接水 2档 → 完成，共10秒
[12-06 日 07:30] 定时烧水已设置 7:00（每天）</div></div>
</div></div>
<div class="fold"><div class="fold-hd" onclick="this.parentElement.classList.toggle('open')"><span class="fold-t"><div class="ic" style="background:var(--cm);color:var(--txt2)"><svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="1.6"/><path d="M8.2 8.2a5.4 5.4 0 0 0 0 7.6M15.8 8.2a5.4 5.4 0 0 1 0 7.6M5.5 5.5a9.2 9.2 0 0 0 0 13M18.5 5.5a9.2 9.2 0 0 1 0 13"/></svg></div><span class="ft-n">雷达记录</span><small id="rSum">今日 --</small></span><span class="fold-cv">▾</span></div><div class="fold-bd">
<div class="sb">

<div class="stats"><div class="st"><div class="v" id="rToday" style="font-size:1em">--</div><div class="l" id="rTodayL">近 7 天日均</div></div><div class="st"><div class="v" id="rPass">--</div><div class="l">今日路过</div></div><div class="st"><div class="v" id="rBest" style="font-size:1em">--</div><div class="l">最活跃时段</div></div></div>
<div class="tools"><span class="hint">90 秒无动静算一段结束，≤10 秒算路过</span><div class="menu-wrap"><button class="more" onclick="toggleMenu(event)">⋯</button><div class="menu"><button onclick="closeMenu();exportRadar()">导出 CSV</button><button class="danger" onclick="closeMenu();cfRadar.style.display='flex'">清除记录</button></div></div></div>
<div class="rlogs" id="rlogs"></div></div>
</div>
</div></div>
</div>

<!-- 设备设定：/setlevel /night /setcnt /schedule /resetdefault -->
<div class="sect">
<div class="sh2" onclick="togSect(this)"><div class="ic" style="background:var(--bs);color:var(--blue)"><svg viewBox="0 0 24 24"><path d="M4 7h8M16 7h4M4 12h2M10 12h10M4 17h11M19 17h1"/><circle cx="14" cy="7" r="2"/><circle cx="8" cy="12" r="2"/><circle cx="17" cy="17" r="2"/></svg></div><div class="if"><div class="nm">设备设定</div><div class="ds">保存在设备 · 重启不丢失</div></div><span class="cv">▾</span></div>
<div class="sb">
<div class="row"><div class="lb">夜间静音<small>23:00–07:00 自动关闭语音与蜂鸣，故障报警除外</small></div><div class="sw" onclick="this.classList.toggle('on');setNight(this.classList.contains('on'))"></div></div>
<div class="row col" style="gap:8px"><div class="row" style="padding:0"><div class="lb" style="flex:0 0 auto;white-space:nowrap">定时烧水</div><div class="seg" style="flex:0 0 220px"><button class="sg" onclick="seg(this);schMode(0)">关闭</button><button class="sg act" onclick="seg(this);schMode(1)">每天</button><button class="sg" onclick="seg(this);schMode(2)">仅一次</button></div></div><div class="tmrow" id="schTime"><input type="time" value="07:00"></div></div>
<div class="fold"><div class="fold-hd" onclick="this.parentElement.classList.toggle('open')"><span class="fold-t"><div class="ic"><svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="3"/><path d="M12 3v2.5M12 18.5V21M3 12h2.5M18.5 12H21M5.6 5.6l1.8 1.8M16.6 16.6l1.8 1.8M5.6 18.4l1.8-1.8M16.6 7.4l1.8-1.8"/></svg></div>档位与显示<small id="setSum">档位 4 / 8 / 8</small></span><span class="fold-cv">▾</span></div><div class="fold-bd">
<div class="row col" style="gap:10px"><div class="lb">按键默认档位<small>双击按键用 KEY1 / KEY2 的档；「默认」给语音和云端「打开」用</small></div><div class="ig4"><div class="if2"><div class="fl">KEY1 低档</div><input type="number" id="k1" value="4" min="1" max="10"></div><div class="if2"><div class="fl">KEY2 高档</div><input type="number" id="k2" value="8" min="1" max="10"></div><div class="if2"><div class="fl">默认档位</div><input type="number" id="k3" value="8" min="1" max="10"></div><button class="btn bmp" onclick="saveLevels()">保存</button></div></div>
<div class="row col" style="gap:8px"><div class="lb">云端命令模式<small>米家 / 巴法云发来「打开」或百分比时，按这里执行</small></div><div class="seg" style="width:220px;align-self:flex-end"><button class="sg" onclick="seg(this);setPmode(0)">只放水</button><button class="sg act" onclick="seg(this);setPmode(1)">接水+加热</button></div></div>
<div class="row col" style="gap:8px;border-bottom:none"><div class="lb">屏幕倒计时<small>同屏 = 百分比 + 秒数；分开 = 只显示大号秒数</small></div><div class="seg" style="width:220px;align-self:flex-end"><button class="sg" onclick="seg(this);setCnt(0)">同屏</button><button class="sg act" onclick="seg(this);setCnt(1)">分开</button></div></div>
</div></div>
</div>
</div>

<!-- 调试 · 标定：/set /setservo /setmaxwater -->
<div class="sect">
<div class="sh2" onclick="togSect(this)"><div class="ic" style="background:var(--ws);color:var(--warn)"><svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="8.5"/><path d="M12 12l3.5-4.5"/><circle cx="12" cy="12" r="1.3" fill="currentColor"/></svg></div><div class="if"><div class="nm">调试 · 标定</div><div class="ds">运行状态 · 舵机标定</div></div><span class="cv">▾</span></div>
<div class="sb">
<div class="blk-t" style="display:flex;align-items:center;justify-content:space-between;gap:10px">运行状态<div class="menu-wrap"><button class="more" onclick="toggleMenu(event)">⋯</button><div class="menu"><button onclick="closeMenu();cfYz.style.display='flex'">清除壶中水状态</button><button class="danger" onclick="closeMenu();cfReset.style.display='flex'">恢复出厂设置</button></div></div></div>
<div class="stats3"><div class="st3"><div class="v" id="memPct" style="color:var(--txt)">55%</div><div class="l" id="memTxt">内存 · 36 KB</div><div class="f"><div class="mem-b"><i id="memBar" style="width:55%"></i></div></div></div><div class="st3"><div class="v"><i class="rddot" id="rdDot"></i><span id="rdShort">无人</span></div><div class="l">雷达</div><div class="f" id="rdTxt">开机触发 0 次</div></div><div class="st3"><div class="v" id="upTxt">--</div><div class="l">开机时长</div><div class="f" id="upSub">本次通电</div></div></div>
<div class="fold">
<div class="fold-hd" onclick="this.parentElement.classList.toggle('open')"><span class="fold-t"><span class="ic"><svg viewBox="0 0 24 24"><path d="M4 8h7M15 8h5M4 16h3M11 16h9"/><circle cx="13" cy="8" r="2"/><circle cx="9" cy="16" r="2"/></svg></span>舵机标定<small id="calSum">接水 --° · 深压 --° · 烧水比 --</small></span><span class="fold-cv">▾</span></div>
<div class="fold-bd">
<div class="fold-sub">手动控制</div>
<div class="sv" id="dbgDeg">0°</div>
<input type="range" id="dbg" min="0" max="180" value="0">
<div class="adj">
<button class="btn bs2" onclick="webSet(+dbg.value-10)">−10</button><button class="btn bs2" onclick="webSet(+dbg.value-5)">−5</button><button class="btn bs2" onclick="webSet(+dbg.value-1)">−1</button><button class="btn bs2" onclick="webSet(+dbg.value+1)">+1</button><button class="btn bs2" onclick="webSet(+dbg.value+5)">+5</button><button class="btn bs2" onclick="webSet(+dbg.value+10)">+10</button>
</div>
<div class="adj3">
<button class="btn bs2 pre-safe" onclick="webSet(0)">复位 0°</button><button class="btn bs2 pre-water" id="psA" onclick="webSet(+calA.value)">放水 115°</button><button class="btn bs2 pre-deep" id="psB" onclick="webSet(+calB.value)">深压 160°</button>
</div>

<div class="sub-sep"></div>
<div class="fold-sub">标定值</div>
<div class="ig4">
<div class="if2"><div class="fl">接水角度</div><input type="number" id="calA" value="115" min="30" max="180"></div>
<div class="if2"><div class="fl">深压角度</div><input type="number" id="calB" value="160" min="50" max="180"></div>
<div class="if2"><div class="fl">总接水秒数</div><input type="number" id="calT" value="36" min="10" max="120"></div>
<button class="btn bmp" onclick="saveServo();saveMaxWater()">保存</button>
</div>
<div class="notes">
<div class="ni">手动按压超过 <b id="capS">46</b> 秒自动抬起 = 总接水秒数 + 10</div>
<div class="ni">烧水比 <b id="ratioTxt">--</b>（<span id="ratioSrc">学习中</span>）= 烧水时间 ÷ 放水时间</div>
<div class="ni" id="boilLast">最近一次：--</div>
</div>


</div>

</div>
</div>
</div><div class="cf-o" id="cfReset" onclick="if(event.target===this)this.style.display='none'"><div class="cf-m"><h3>⚠️ 恢复出厂设置</h3><p>舵机角度、按键档位、定时烧水、<br>夜间静音、屏幕样式全部恢复默认<br><br>使用日志和烧水统计不受影响</p><div class="cf-b"><button class="btn" onclick="cfReset.style.display='none'">取消</button><button class="btn bd2" onclick="cfReset.style.display='none';resetAll()">确认恢复</button></div></div></div>
<div class="cf-o" id="cfClear" onclick="if(event.target===this)this.style.display='none'"><div class="cf-m"><h3>⚠️ 清除所有记录</h3><p>烧水样本和使用日志将被清空<br>烧水预估重新学习（先显示 --）</p><div class="cf-b"><button class="btn" onclick="cfClear.style.display='none'">取消</button><button class="btn bd2" onclick="cfClear.style.display='none';doClear()">确认清除</button></div></div></div>
<div class="cf-o" id="cfYz" onclick="if(event.target===this)this.style.display='none'"><div class="cf-m"><h3>🫖 清除壶中水状态</h3><p>仅在水壶传感器失效、且你确认水已倒掉或拿出时使用<br>这会绕过"壶中有水"的防溢出拦截</p><div class="cf-b"><button class="btn" onclick="cfYz.style.display='none'">取消</button><button class="btn bd2" onclick="cfYz.style.display='none';clearYz()">确认清除</button></div></div></div>
<div class="cf-o" id="cfRadar" onclick="if(event.target===this)this.style.display='none'"><div class="cf-m"><h3>📡 清除雷达记录</h3><p>所有经过时间将被清空<br>不影响使用日志和烧水统计</p><div class="cf-b"><button class="btn" onclick="cfRadar.style.display='none'">取消</button><button class="btn bd2" onclick="cfRadar.style.display='none';doClearRadar()">确认清除</button></div></div></div>
<div class="cf-o" id="cfWater" onclick="if(event.target===this)this.style.display='none'"><div class="cf-m"><h3>💧 壶中可能有水</h3><p>上次放水中途停止，水壶里可能已经有水<br>继续放水可能溢出</p><div class="cf-b"><button class="btn" onclick="cfWater.style.display='none'">取消</button><button class="btn bd2" onclick="cfWater.style.display='none';cmdConfirm()">继续</button></div></div></div>


<script>
var $=function(id){return document.getElementById(id)};
var T='',D={max:36},SESS=[],BOILS=[],SELX='',lastFseq=-1,faultAck=false,boilBusy=false;
var ACT_SET=[{c:[21,128,61],h:'#15803D'},{c:[124,58,237],h:'#7C3AED'},{c:[180,83,9],h:'#B45309'}],actIdx=0;
var BOIL_SET=['#1E88E5','#15803D','#EA580C'],boilIdx=0,ACT_RGB=ACT_SET[0].c;
var DROP='<em><svg viewBox="0 0 10 14"><path d="M5 .6C5 .6 1.2 6.2 1.2 9.2a3.8 3.8 0 0 0 7.6 0C8.8 6.2 5 .6 5 .6z" stroke="#fff" stroke-width="1.3" stroke-linejoin="round"/></svg></em>';
var toastEl=null,toastT=0;
function toast(m){if(!toastEl){toastEl=document.createElement('div');toastEl.className='toast';document.body.appendChild(toastEl)}toastEl.textContent=m;toastEl.classList.add('show');clearTimeout(toastT);toastT=setTimeout(function(){toastEl.classList.remove('show')},2200)}
function seg(el){el.parentElement.querySelectorAll('.sg').forEach(function(x){x.classList.remove('act')});el.classList.add('act')}
function togSect(h){h.parentElement.classList.toggle('open')}
function toggleTheme(){document.body.classList.toggle('dark');try{localStorage.setItem('wa_th',document.body.classList.contains('dark')?'d':'l')}catch(e){}}
try{if(localStorage.wa_th==='d'){document.body.classList.add('dark')}}catch(e){}
function paint(r){var p=(r.value-r.min)/(r.max-r.min)*100;r.style.setProperty('--p',p+'%')}
function p2(n){return(n<10?'0':'')+n}
try{actIdx=parseInt(localStorage.wa_ai||'0',10)||0;ACT_RGB=ACT_SET[actIdx%3].c;document.documentElement.style.setProperty('--act',ACT_SET[actIdx%3].h);
boilIdx=parseInt(localStorage.wa_bi||'0',10)||0;document.documentElement.style.setProperty('--boil',BOIL_SET[boilIdx%3])}catch(e){}

/* ---------- 网络 ---------- */
function api(p){return fetch(p+(p.indexOf('?')<0?'?':'&')+'token='+encodeURIComponent(T))}
function needAuth(){var g=$('gate');if(g)g.style.display='flex'}
function login(){
  T=($('pw').value||'').trim();
  if(!T){$('pinMsg').textContent='请输入密码';return}
  $('btnLogin').textContent='验证中…';$('btnLogin').disabled=true;
  api('/cfg').then(function(r){if(!r.ok)throw 0;return r.json()}).then(function(j){
    try{localStorage.wa_t=T}catch(e){}
    $('gate').style.display='none';$('btnLogin').textContent='解锁';$('btnLogin').disabled=false;
    fillCfg(j);startApp();
  }).catch(function(){
    $('pinMsg').textContent='密码不对，再试一次';$('btnLogin').textContent='解锁';$('btnLogin').disabled=false;
  })
}
(function(){var q=new URLSearchParams(location.search);
 if(q.get('token')){T=q.get('token');try{localStorage.wa_t=T}catch(e){}history.replaceState(null,'','/')}
 else{try{T=localStorage.wa_t||''}catch(e){}}})();

/* ---------- 状态渲染 ---------- */
function renderState(){
  var j=D;
  if(j.heap!==undefined){var used=Math.max(0,81920-j.heap),mp=Math.round(used/81920*100);
    $('memPct').textContent=(100-mp)+'%';$('memPct').style.color=(100-mp)<15?'var(--red)':(mp>70?'var(--warn)':'var(--txt)');
    $('memTxt').textContent='内存 · '+Math.round(j.heap/1024)+' KB';$('memBar').style.width=mp+'%'}
  $('rdShort').textContent=j.rd?'有人':'无人';$('rdDot').className='rddot'+(j.rd?' on':'');$('rdTxt').textContent='开机触发 '+(j.re||0)+' 次';
  if(j.up!==undefined){$('upTxt').textContent=fmtUp(j.up)}
  var c=$('cHeat');c.classList.toggle('on',!!j.heat);c.querySelector('.v').textContent=j.heat?'加热中':'待机';
  c=$('cPot');c.classList.toggle('on',!!j.kettle);c.querySelector('.v').textContent=j.kettle?'在位':'不在';
  c=$('cWater');c.classList.toggle('on',j.yzuv>0);c.style.setProperty('--ac',j.yzuv==2?'var(--blue)':'var(--warn)');
  c.querySelector('.v').textContent=j.yzuv==2?(j.boiled?'已烧开':'有水'):(j.yzuv==1?'可能有水':'无水');
  if(j.servo!==undefined){$('svDeg').textContent=j.servo;$('svArm').setAttribute('transform','rotate('+j.servo+' 28 28)');$('dbgDeg').textContent=j.servo+'°';
    if(document.activeElement!==$('dbg'))$('dbg').value=j.servo}
  var lvNow=(j.phase&&j.lv)?j.lv:+$('lvl').value;$('lvlN').textContent=lvNow;$('lvlS').textContent='≈ '+Math.round(lvNow*(D.max||36)/10)+' 秒';
  $('lvlSum').textContent=lvNow+' 档 · ≈ '+Math.round(lvNow*(D.max||36)/10)+' 秒';
  $('capS').textContent=(D.max||36)+10;
  renderNote();renderTopbar();renderBoil();
}
function boilSrcName(s){return s===3?'同水量实测':(s===2?'拟合':'平均')}
function renderBoil(){
  var n=+D.bn||0;
  if($('ratioTxt'))$('ratioTxt').textContent=(+D.bavg>0?(D.bavg/10).toFixed(1):'--');
  if($('ratioSrc'))$('ratioSrc').textContent=n?(boilSrcName(+D.bsrc)+' · 共 '+n+' 条'):'学习中';
  if($('calSum'))$('calSum').textContent='接水 '+$('calA').value+'° · 深压 '+$('calB').value+'° · 烧水比 '+($('ratioTxt')?$('ratioTxt').textContent:'--');
}
function loadBoil(){api('/boil').then(function(r){return r.json()}).then(function(j){
  var l=j.last||{},mn=['渐进','甩1','甩2'];
  if(l.w>0)$('boilLast').textContent='最近一次：'+l.lv+'档 · 放水'+l.w+'秒 · 烧水'+l.t+'秒 · '+(mn[l.m]||'渐进');
  else $('boilLast').textContent='最近一次：--';
}).catch(function(){})}
function fmtUp(s){var h=Math.floor(s/3600),m=Math.floor(s%3600/60);return h>0?h+' 时 '+m+' 分':(m>0?m+' 分':s+' 秒')}
function renderNote(){
  var n=$('note'),ico=$('noteIco'),txt=$('noteTxt'),t='',c='';
  if(D.yzuv==2&&D.boiled){t='水已烧开，待转移';c='ok'}
  else if(D.yzuv==1){t='壶中可能有水，放水会先提醒';c='info'}
  else if(D.kettle==0){t='水壶不在位';c='warn'}
  n.className='note'+(t?' show '+c:'');ico.textContent=c==='warn'?'!':'✓';txt.textContent=t;
}
function renderTopbar(){
  var j=D,on=false,lb='',cd='';
  if(j.fault){lb='持续加热超时';if(j.fseq!==lastFseq){lastFseq=j.fseq;faultAck=false}on=!faultAck;$('tbBtn').textContent='知道了'}
  else{if(lastFseq>=0){lastFseq=-1;faultAck=false}
    if(j.phase){var m={press:'按压中',water:'接水中',boil:'烧水中',heat:'加热中'};lb=m[j.phase]||'操作中';on=true}
    $('tbBtn').textContent='停止'}
  if(on&&j.remain>0)cd=j.remain+'s';
  $('topbar').classList.toggle('show',on);
  if(on){$('tbLb').textContent=lb+(j.lv?' · '+j.lv+' 档':'');$('tbCd').textContent=cd}
  document.body.classList.toggle('bar',on);
}
function spClick(){if(D.fault){faultAck=true;renderTopbar();return}doStop()}
function drawOLED(u8){
  var cv=$('oled'),g=cv.getContext('2d');g.fillStyle='#000';g.fillRect(0,0,cv.width,cv.height);g.fillStyle='#fff';
  for(var pg=0;pg<8;pg++)for(var x=0;x<128;x++){var b=u8[pg*128+x];if(!b)continue;
    for(var bit=0;bit<8;bit++)if(b>>bit&1)g.fillRect(x*2,pg*16+bit*2,2,2)}
}

/* ---------- 控制 ---------- */
var pendHeat=1;
function cmd(heat){pendHeat=heat;api('/cmd?heat='+heat+'&level='+$('lvl').value+'&confirm=0').then(function(r){return r.text()}).then(function(t){
  if(/可能有水/.test(t)){$('cfWater').style.display='flex'}else toast(t);tick()})}
function cmdConfirm(){api('/cmd?heat='+pendHeat+'&level='+$('lvl').value+'&confirm=1').then(function(r){return r.text()}).then(function(t){toast(t);tick()})}
function doStop(){api('/stop').then(function(r){return r.text()}).then(function(t){toast(t||'已停止');tick()})}
function doMute(btn,name){var muted=btn.classList.contains('on');var q=(name==='语音')?'voice':'beep';
  api('/mute?dev='+q+'&muted='+(muted?0:1)).then(function(){btn.classList.toggle('on');toast(name+(muted?'已开启':'已静音'))})}
function setNight(on){api('/night?on='+(on?1:0)).then(function(){toast('夜间静音已'+(on?'开启':'关闭'))})}
function setCnt(m){api('/setcnt?m='+m).then(function(){toast('屏幕倒计时：'+(m?'分开显示':'同屏显示'))})}
function schMode(m){if(m===0){api('/schedule?h=-1&m=0&once=0').then(function(){toast('定时烧水已关闭');loadCfg()});return}
  var t=$('schTime').querySelector('input');if(!t.value){toast('请先选时间');return}
  var v=t.value.split(':');api('/schedule?h='+(+v[0])+'&m='+(+v[1])+'&once='+(m===2?1:0)).then(function(){toast('定时烧水：'+(m===2?'仅一次 ':'每天 ')+t.value);loadCfg()})}
function webSet(a){a=Math.max(0,Math.min(180,+a||0));$('dbg').value=a;$('dbgDeg').textContent=a+'°';
  api('/set?a='+a).then(function(){syncKeyLbl();tick()})}
function syncKeyLbl(){paint($('dbg'))}
function saveLevels(){if(+$('k2').value<=+$('k1').value){toast('高档必须大于低档');return}api('/setlevel?low='+$('k1').value+'&high='+$('k2').value+'&default='+$('k3').value).then(function(r){return r.text()}).then(function(t){toast(/参数无效/.test(t)?t:('已保存：KEY1 '+$('k1').value+' / KEY2 '+$('k2').value+' / 默认 '+$('k3').value+' 档'))});updSetSum()}
function saveServo(){api('/setservo?down='+$('calA').value+'&max='+$('calB').value).then(function(){toast('接水角 '+$('calA').value+'° / 深压角 '+$('calB').value+'° 已保存');loadCfg()})}
function saveMaxWater(){api('/setmaxwater?s='+$('calT').value).then(function(){toast('总接水秒数 '+$('calT').value+' 秒已保存');loadCfg()})}
function clearYz(){api('/clearyzuv').then(function(r){return r.text()}).then(function(t){toast(t);tick()}).catch(function(){toast('清除失败')})}
function resetAll(){api('/resetdefault').then(function(r){return r.text()}).then(function(t){toast(t||'已恢复出厂设置');loadCfg();tick()}).catch(function(){toast('恢复失败')})}
function setPmode(m){api('/setmode?m='+m).then(function(r){return r.text()}).then(function(t){toast(t);loadCfg()}).catch(function(){toast('保存失败');loadCfg()})}
function doClear(){api('/clearlog').then(function(r){return r.text()}).then(function(t){toast(t||'记录已清除');loadLogs();loadCfg();loadBoil()})}
function doClearRadar(){api('/clearradar').then(function(){toast('雷达记录已清除');loadLogs()})}
function cycleAct(e){if(e)e.stopPropagation();actIdx=(actIdx+1)%ACT_SET.length;ACT_RGB=ACT_SET[actIdx].c;
  document.documentElement.style.setProperty('--act',ACT_SET[actIdx].h);try{localStorage.wa_ai=actIdx}catch(x){};activityRender()}
function cycleBoil(e){if(e)e.stopPropagation();boilIdx=(boilIdx+1)%BOIL_SET.length;
  document.documentElement.style.setProperty('--boil',BOIL_SET[boilIdx]);try{localStorage.wa_bi=boilIdx}catch(x){};activityRender()}
function toggleMenu(e){e.stopPropagation();var w=e.currentTarget.parentElement,was=w.classList.contains('open');closeMenu();if(!was)w.classList.add('open')}
function closeMenu(){document.querySelectorAll('.menu-wrap.open').forEach(function(w){w.classList.remove('open')})}
document.addEventListener('click',closeMenu);

/* ---------- 记录 ---------- */
var WD=['日','一','二','三','四','五','六'];
function lastDays(k){var out=[];for(var i=k-1;i>=0;i--){var d=new Date();d.setDate(d.getDate()-i);out.push(p2(d.getMonth()+1)+'-'+p2(d.getDate())+' '+WD[d.getDay()])}return out}
function curDayKey(){var d=new Date();return p2(d.getMonth()+1)+'-'+p2(d.getDate())+' '+WD[d.getDay()]}
function dkeyFrom(md){var d=new Date(),m=d.getMonth()+1,day=d.getDate();return p2(m)+'-'+p2(day)}
function mins(hm){return (+hm.slice(0,2))*60+ +hm.slice(3)}
function hhmm(m){var h=Math.floor(m/60),mm=m%60;return p2(h)+':'+p2(mm)}
function fmtMin(mt){return mt>=60?(Math.floor(mt/60)+' 时 '+(mt%60)+' 分'):(mt+' 分')}
function parseRadar(txt){
  var days={},order=[];
  txt.split('\n').forEach(function(ln){
    var m=ln.match(/^\[(\d\d-\d\d) (.)\] (\d\d):(\d\d)/);if(!m)return;
    var d=m[1]+' '+m[2],t=(+m[3])*60+ +m[4];
    if(!days[d]){days[d]=[];order.push(d)}days[d].push(t)});
  var out=[];
  order.forEach(function(d){
    var arr=days[d].sort(function(a,b){return a-b}),start=arr[0],prev=arr[0],cnt=1;
    for(var i=1;i<=arr.length;i++){
      var cur=arr[i];
      if(i===arr.length||cur-prev>5){
        if(start===prev)out.push({d:d,s:start,e:start+1,k:'P'});
        else out.push({d:d,s:start,e:prev+1,k:'S'});
        if(i<arr.length){start=cur}prev=cur;
      }else prev=cur;
    }
  });
  return out;
}
function parseBoils(txt){
  var out=[];
  txt.split('\n').forEach(function(ln){
    var m=ln.match(/^\[(\d\d-\d\d) (.) (\d\d):(\d\d)\]\s*(.*)$/);if(!m)return;
    if(m[5].indexOf('烧水完成')<0)return;   // 只有真正烧完的才算一次，定时/静音等记录不计入
    out.push({d:m[1]+' '+m[2],m:(+m[3])*60+ +m[4],txt:m[5]});
  });
  return out;
}
function hourStat(d,h){var m=0,c=0,hs=h*60,he=hs+60;
  SESS.forEach(function(x){if(x.d!==d)return;if(x.k==='S')m+=Math.max(0,Math.min(x.e,he)-Math.max(x.s,hs));else if(x.s>=hs&&x.s<he)m+=1});
  BOILS.forEach(function(b){if(b.d===d&&b.m>=hs&&b.m<he)c++});
  return {m:m,c:c}}
function trackHTML(d){var tl='';
  SESS.forEach(function(x){if(x.d!==d)return;var L=(x.s/1440*100).toFixed(2)+'%',W=(x.k==='S'?Math.max(0.25,(x.e-x.s)/1440*100):0.12).toFixed(2)+'%';
    tl+=(x.k==='S'?'<b style="left:'+L+';width:'+W+'"></b>':'<u style="left:'+L+'"></u>')});
  BOILS.forEach(function(b){if(b.d===d)tl+='<s style="left:'+(b.m/1440*100).toFixed(2)+'%"></s>'});
  return tl}
function activityRender(){
  var days=[];SESS.forEach(function(x){if(days.indexOf(x.d)<0)days.push(x.d)});
  var today=curDayKey(),sel=(SELX&&lastDays(7).indexOf(SELX)>=0)?SELX:today;
  var g='',hx='<span></span>';for(var h=0;h<24;h++)hx+='<span>'+(h%6===0?h:'')+'</span>';
  lastDays(7).forEach(function(d){
    g+='<div class="hrow'+(d===sel?' sel':'')+'" data-d="'+d+'"><span class="dl">'+d.slice(-1)+'</span>';
    for(var h=0;h<24;h++){var t=hourStat(d,h),ga=Math.min(1,t.m/45);
      g+='<i data-d="'+d+'" style="'+(ga?'background:rgba('+ACT_RGB.join(',')+','+(0.15+ga*0.85).toFixed(2)+')':'')+'" title="'+d+' '+h+':00 · 活动 '+t.m+' 分钟 · 烧水 '+t.c+' 次">'+(t.c?DROP:'')+(t.c>1?DROP:'')+'</i>'}
    g+='</div>'});
  $('xm').innerHTML=g;$('xmX').innerHTML=hx;
  var td=SESS.filter(function(x){return x.d===sel}),st=td.filter(function(x){return x.k==='S'}),ps=td.filter(function(x){return x.k==='P'}),
      bo=BOILS.filter(function(b){return b.d===sel}),mt=st.reduce(function(a,x){return a+x.e-x.s},0);
  $('xtT').innerHTML=(sel===today?'今天':sel)+' · 活动 '+fmtMin(mt)+' · 停留 '+st.length+' 段 · 路过 '+ps.length+' 次 · <b>烧水 '+bo.length+' 次</b>';
  $('xt').innerHTML=trackHTML(sel);
  var bt=BOILS.filter(function(b){return b.d===today}).length;
  $('bSum').textContent='今日 '+bt+' 次';
  var k7=lastDays(7),b7=BOILS.filter(function(b){return k7.indexOf(b.d)>=0});
  $('bWeek').textContent=b7.length+' 次';
  $('bToday').textContent=(b7.length/7).toFixed(1)+' 次';
  $('bLast').textContent=BOILS.length?hhmm(BOILS[BOILS.length-1].m):'--';
  var tst=SESS.filter(function(x){return x.d===today&&x.k==='S'}),tps=SESS.filter(function(x){return x.d===today&&x.k==='P'}),tmt=tst.reduce(function(a,x){return a+x.e-x.s},0);
  $('rSum').textContent='今日 '+fmtMin(tmt)+' · 路过 '+tps.length+' 次';
  var allMin=0,allDays={};
  days.slice(-7).forEach(function(d){SESS.forEach(function(x){if(x.d!==d||x.k!=='S')return;allMin+=x.e-x.s;allDays[d]=1})});
  $('rToday').textContent=fmtMin(Math.round(allMin/Math.max(1,Object.keys(allDays).length)));
  $('rPass').textContent=tps.length+' 次';
  var bk=[],bs=[];for(var k=0;k<24;k++){var sm=0;days.slice(-7).forEach(function(d){sm+=hourStat(d,k).m});bs.push(sm)}
  var bi=bs.indexOf(Math.max.apply(null,bs));$('rBest').textContent=Math.max.apply(null,bs)>0?bi+'–'+(bi+1)+' 点':'--';
  var rows=[];days.slice().reverse().forEach(function(d){
    var xs=SESS.filter(function(x){return x.d===d}),ss=xs.filter(function(x){return x.k==='S'}),pp=xs.filter(function(x){return x.k==='P'}),mm=ss.reduce(function(a,x){return a+x.e-x.s},0);
    rows.push('<span class="day"><b>['+d+']</b> '+ss.length+' 段停留 · '+fmtMin(mm)+' · 路过 '+pp.length+' 次<span class="tm">'+xs.map(function(x){return x.k==='S'?'<b>'+hhmm(x.s)+'–'+hhmm(x.e)+'</b>':hhmm(x.s)}).join(' &nbsp;')+'</span></span>')});
  $('rlogs').innerHTML=rows.join('<br>')||'暂无记录';
  var bl=BOILS.filter(function(b){return b.d===sel});
  $('logs').textContent=logText?logText.split('\n').filter(function(x){return x.trim()}).reverse().join('\n'):'暂无记录';
}
var logText='';
function dl(name,text){var b=new Blob(['\ufeff'+text],{type:'text/csv;charset=utf-8'}),a=document.createElement('a');
  a.href=URL.createObjectURL(b);a.download=name;document.body.appendChild(a);a.click();setTimeout(function(){URL.revokeObjectURL(a.href);a.remove()},500)}
function exportRadar(){var rows=['日期,开始,结束,分钟,类型'];
  SESS.slice().reverse().forEach(function(x){rows.push(x.d+','+hhmm(x.s)+','+hhmm(x.e)+','+(x.k==='S'?x.e-x.s:0)+','+(x.k==='S'?'停留':'路过'))});
  dl('radar_'+dkeyFrom()+'.csv',rows.join('\n'));toast('已导出 '+(rows.length-1)+' 条雷达记录')}
function exportBoil(){var ls=(logText||'').split('\n').filter(function(x){return x.trim()});
  dl('boil_'+dkeyFrom()+'.csv','时间,内容\n'+ls.map(function(l){var m=l.match(/^\[([^\]]+)\]\s*(.*)$/);return m?'"'+m[1]+'","'+m[2].replace(/"/g,'""')+'"':''}).filter(Boolean).join('\n'));
  toast('已导出 '+ls.length+' 条烧水记录')}
function loadLogs(){
  api('/radar').then(function(r){return r.text()}).then(function(t){SESS=parseRadar(t)}).catch(function(){}).then(function(){
    return api('/log').then(function(r){return r.text()}).then(function(t){logText=t;BOILS=parseBoils(t)}).catch(function(){})
  }).then(function(){activityRender()})
}

/* ---------- 配置 ---------- */
function fillCfg(j){
  D.max=j.maxwater;D.down=j.down;D.downmax=j.downmax;
  $('calA').value=j.down;$('calB').value=j.downmax;$('calT').value=j.maxwater;
  $('k1').value=j.low;$('k2').value=j.high;$('k3').value=j.default;
  $('psA').textContent='放水 '+j.down+'°';$('psB').textContent='深压 '+j.downmax+'°';
  $('calSum').textContent='接水 '+j.down+'° · 深压 '+j.downmax+'° · 烧水比 '+($('ratioTxt')?$('ratioTxt').textContent:'--');
  updSetSum();
  document.querySelectorAll('.seg .sg').forEach(function(b){b.classList.remove('act')});
  var segs=document.querySelectorAll('.seg');
  segs.forEach(function(sg){
    var bs=sg.querySelectorAll('.sg');
    if(sg.textContent.indexOf('只放水')>=0){bs[j.pmode?1:0].classList.add('act')}
    else if(sg.textContent.indexOf('同屏')>=0){bs[j.style?1:0].classList.add('act')}
    else if(sg.textContent.indexOf('关闭')>=0){bs[j.sched<0?0:(j.once?2:1)].classList.add('act')}
  });
  if(j.sched>=0){var h=Math.floor(j.sched/60),m=j.sched%60;$('schTime').querySelector('input').value=p2(h)+':'+p2(m)}
  if(j.night!==undefined){var sw=document.querySelectorAll('.row .sw')[0];if(sw)sw.classList.toggle('on',!!j.night)}
}
function updSetSum(){$('setSum').textContent='档位 '+$('k1').value+' / '+$('k2').value+' / '+$('k3').value}
function loadCfg(){api('/cfg').then(function(r){return r.json()}).then(function(j){fillCfg(j)}).catch(function(){})}

/* ---------- 轮询 ---------- */
function tick(){
  api('/state').then(function(r){if(r.status===401||r.status===403){needAuth();throw 0}if(!r.ok)throw 0;return r.json()}).then(function(j){
    failCnt=0;liveUp(true);for(var k in j)D[k]=j[k];if(j.ver){$('verTxt').textContent='v'+j.ver}renderState();
  }).catch(function(){if(++failCnt>=3)liveUp(false)});
  api('/screen').then(function(r){return r.arrayBuffer()}).then(function(ab){drawOLED(new Uint8Array(ab))}).catch(function(){});
}

function bindKey(id,btn){
  var el=$(id),t0=0,timer=0,lastTap=0;
  el.addEventListener('pointerdown',function(){t0=Date.now();el.classList.add('down');clearTimeout(timer);
    timer=setTimeout(function(){el.classList.remove('down');t0=0;keyAct(btn,'long')},800)});
  el.addEventListener('pointerup',function(){el.classList.remove('down');clearTimeout(timer);
    if(!t0)return;var dt=Date.now()-t0;t0=0;if(dt>=800)return;
    var now=Date.now();
    if(now-lastTap<400){lastTap=0;keyAct(btn,'double')}
    else{lastTap=now;setTimeout(function(){if(lastTap===now){lastTap=0;keyAct(btn,'short')}},400)}});
  el.addEventListener('pointercancel',function(){el.classList.remove('down');clearTimeout(timer);t0=0});
}
function keyAct(btn,act){api('/key?btn='+btn+'&act='+act).then(function(r){return r.text()}).then(function(t){toast(t);tick()})}

var logTick=0,failCnt=0;
function liveUp(on){var l=$('live');if(!l)return;l.classList.toggle('off',!on);$('liveTxt').textContent=on?'在线':'离线'}
function startApp(){
  bindKey('wk1',1);bindKey('wk2',2);
  $('dbg').addEventListener('change',function(){webSet(+this.value)});
  $('lvl').addEventListener('input',function(){paint(this);$('lvlN').textContent=this.value;$('lvlS').textContent='≈ '+Math.round(this.value*(D.max||36)/10)+' 秒';$('lvlSum').textContent=this.value+' 档 · ≈ '+Math.round(this.value*(D.max||36)/10)+' 秒'});
  tick();loadCfg();loadLogs();loadBoil();
  setInterval(function(){tick();if(++logTick%40===0&&!D.phase){loadLogs();loadBoil()}},500);
}
$('xm').addEventListener('click',function(e){var el=e.target;while(el&&el!==this&&!(el.getAttribute&&el.getAttribute('data-d')))el=el.parentElement;
  var d=el&&el.getAttribute&&el.getAttribute('data-d');if(d){SELX=d;activityRender()}});
document.addEventListener('input',function(e){if(e.target&&e.target.id==='lvl'){paint(e.target)}});
document.addEventListener('input',function(e){if(e.target&&/^k[123]$/.test(e.target.id))updSetSum()});
(function(){
  if(!T){needAuth();return}
  api('/cfg').then(function(r){if(!r.ok)throw 0;return r.json()}).then(function(j){$('gate').style.display='none';fillCfg(j);startApp()}).catch(needAuth);
})();
</script>
</body></html>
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
  web_last_hit = millis();  // 任何能到达这里的请求都说明局域网是通的
  if (web_server.arg("token") == OTA_PASSWORD) return true;
  web_server.send(401, "text/plain", "no token");
  return false;
}

void handleRoot()  // 首页：直接从 Flash 发送，不复制到 RAM（模板 31KB > 可用堆）
{
  web_last_hit = millis();
  web_server.send_P(200, "text/html", DEBUG_PAGE);
}

void handleSet()  // /set?a=角度&token=：舵机转到 -180~180（部分舵机支持负角度）
{
  if (!web_auth()) return;
  web_last_hit = millis();  // 局域网有客户端能访问 = 网络是通的（供 MQTT 僵尸检测参考）
  if (op_busy()) {  // 操作进行中才拒绝（完成提醒响铃中允许手动舵机）
    web_server.send(409, "text/plain", "操作进行中，请先停止");
    return;
  }
  int a = constrain(web_server.arg("a").toInt(), 0, 180);
  servo_write(a);  // 统一入口，同步更新 servo_now 供网页显示
  safety_ticker.once_scheduled(servo_cap_s(), safety_up);  // 绝对上限：总接水秒数+10 秒无操作自动抬起（与其他操作一致）
  web_server.send(200, "text/plain", String(a));
}

void handleCmd()  // /cmd?level=1~10&heat=0/1/2&confirm=0|1&token=：放水、接水+加热、只加热（统一走 request_op）
{
  if (!web_auth()) return;
  int level = constrain(web_server.arg("level").toInt(), 1, 10);
  int heat = constrain(web_server.arg("heat").toInt(), 0, 2);  // 0=放水，1=接水+加热，2=只加热
  bool confirmed = (web_server.arg("confirm") == "1");         // 网页弹窗点"继续" = 用户确认壶中可能有水仍要执行
  String r;
  int res = request_op(level, heat, confirmed);
  if (res == 2) r = "壶中可能有水";  // 网页据此弹出确认框
  else if (res == 1) r = (yzuv == 2) ? "水壶里还有水，请取出水壶" : "没检测到水壶，请放好";
  else r = String("已执行：") + level + (heat == 2 ? "档只加热" : (heat ? "档接水+加热" : "档放水"));
  web_server.send(200, "text/plain", r);
}

void handleStop()  // /stop?token=：停止（同短按按键，含语音播报）
{
  if (!web_auth()) return;
  dzji_up(2);
  web_server.send(200, "text/plain", "已停止");
}

void handleState()  // /state?token=：状态回显，网页每 500ms 轮询（固定缓冲区拼 JSON，不用 String 反复分配堆）
{
  if (!web_auth()) return;
  int heat = (digitalRead(KEY22Pin) == LOW) ? 1 : 0;    // 加热红灯亮（低电平有效）
  int kettle = (digitalRead(KEY12Pin) == LOW) ? 1 : 0;  // 水壶在位（低电平有效）
  // 刷新"当前依据"（页面显示用）：空闲时也按默认档位算一次，说明下次会用哪一层
  log_boil_estimate((uint16_t)uvww_s, (uint8_t)dzji_retry);
  // 运行阶段（供网页吸顶条）：press=按压/甩，water=放水倒计时，boil=烧水监控（jiui2）；空闲为空串
  const char *phase = ""; int remain = -1, over = 0;
  if (jxre_ticker.active() || drop_ticker.active()) {
    phase = "press";
  } else if (jiui_ticker.active() && safety_ticker.active()) {
    phase = "water"; remain = jishi;
  } else if (jiui_ticker.active()) {
    phase = "boil";
    uint32_t el = (millis() - heat_start_ms) / 1000UL;
    uint16_t est = log_boil_estimate(est_water_sec(), (uint8_t)dzji_retry);
    if (est > 0 && el < est) remain = (int)(est - el); else { remain = (int)el; over = (est > 0); }
  }
  char buf[400];
  snprintf(buf, sizeof(buf),
           "{\"heat\":%d,\"kettle\":%d,\"yzuv\":%d,\"servo\":%d,\"voice_muted\":%d,\"beep_muted\":%d,"
           "\"phase\":\"%s\",\"op\":\"%s\",\"lv\":%d,\"remain\":%d,\"over\":%d,\"fault\":%d,\"fseq\":%d,\"heap\":%d,\"boiled\":%d,\"rd\":%d,\"re\":%d,"
           "\"bn\":%u,\"bavg\":%u,\"bsrc\":%u,\"up\":%lu,\"ver\":\"%s\"}",
           heat, kettle, yzuv, servo_now, voice_muted ? 1 : 0, beep_muted ? 1 : 0,
           phase, cur_op.c_str(), cur_op_level, remain, over, fault, fault_seq, (int)ESP.getFreeHeap(), boiled ? 1 : 0, radar_raw, radar_edges,
           (unsigned int)boil_count, (unsigned int)boil_avg_ratio, (unsigned int)boil_est_src_code, (unsigned long)(millis() / 1000UL), FW_VERSION);
  web_server.send(200, "application/json", buf);
}

void handleSetmode()  // /setmode?m=0|1&token=：云端命令模式（「打开」与百分比命令都按它；EEPROM 持久化，重启不丢）
{
  if (!web_auth()) return;
  int m = (web_server.arg("m") == "1") ? 1 : 0;
  yun_pct_heat = m;
  eep_save(0, m);
  web_server.send(200, "text/plain", m ? "云端命令模式：接水+加热（打开与百分比都加热）" : "云端命令模式：只放水（打开与百分比都只放水）");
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

// 分块流式发送文件：内存占用恒定（512B 缓冲），不受文件大小影响
void send_file_stream(const char *path, const char *mime, const char *empty_text)
{
  if (!fs_ready) { web_server.send(503, "text/plain; charset=utf-8", "文件系统未就绪"); return; }
  File f = LittleFS.open(path, "r");
  if (!f) { web_server.send(200, mime, empty_text); return; }
  size_t sz = f.size();
  web_server.setContentLength(sz);
  web_server.sendHeader("Cache-Control", "no-store");
  web_server.send(200, mime, "");
  WiFiClient c = web_server.client();
  uint8_t buf[512];
  while (f.available()) {
    size_t n = f.read(buf, sizeof(buf));
    if (n == 0) break;
    c.write(buf, n);
    yield();                       // 喂看门狗，大文件也不掉线
  }
  f.close();
  c.flush();
}

void handleLog()  // /log?token=：读取使用记录（分块流式，内存恒定）
{
  if (!web_auth()) return;
  send_file_stream("/log.txt", "text/plain; charset=utf-8", "暂无记录");
}

void handleRadar()  // /radar?token=：雷达记录原文（每行 "[MM-DD 周X] HH:MM"，页面按天聚合；分块流式）
{
  if (!web_auth()) return;
  send_file_stream("/radar.txt", "text/plain; charset=utf-8", "暂无记录");
}

void handleClearYz()  // /clearyzuv?token=：调试应急——水壶传感器失效时手动清除壶中水状态（走与真实拿出水壶完全相同的路径 dzji_up(4)）
{
  if (!web_auth()) return;
  if (op_busy()) { web_server.send(409, "text/plain", "操作进行中，请先停止"); return; }
  log_event("调试：手动清除壶中水状态");
  dzji_up(4);
  web_server.send(200, "text/plain", "壶中水状态已清除");
}

void handleClearRadar()  // /clearradar?token=：只清雷达记录，不动使用日志和烧水统计
{
  if (!web_auth()) return;
  radar_clear();
  web_server.send(200, "text/plain", "雷达记录已清除");
}

void handleBoil()  // /boil?token=：烧水学习统计（原始样本 + 最近一次 + 当前依据）
{
  if (!web_auth()) return;
  uint16_t est = 0;
  if (boil_last_w > 0) est = log_boil_estimate(boil_last_w, boil_last_m);
  String s = "{\"avg\":" + String(boil_avg_ratio) +
             ",\"count\":" + String(boil_count) +
             ",\"src\":" + String(boil_est_src_code) +
             ",\"last\":{\"lv\":" + String(boil_last_lv) +
             ",\"w\":" + String(boil_last_w) +
             ",\"t\":" + String(boil_last_t) +
             ",\"m\":" + String(boil_last_m) +
             ",\"est\":" + String(est) + "}}";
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

void handleSetLevel()  // /setlevel?low=4&high=8&default=8&token=：保存按键档位 + 「默认档位」（语音/云端打开）到 EEPROM（default 可省略，兼容旧名 cloud）
{
  if (!web_auth()) return;
  int l = web_server.arg("low").toInt();
  int h = web_server.arg("high").toInt();
  if (l < 1 || l > 10 || h < 1 || h > 10 || h <= l) {
    web_server.send(400, "text/plain", "参数无效（low:1-10, high:1-10, high>low）");
    return;
  }
  bool hasCloud = web_server.hasArg("default") || web_server.hasArg("cloud");
  int c = hasCloud ? web_server.arg(web_server.hasArg("default") ? "default" : "cloud").toInt() : default_level;
  if (c < 1 || c > 10) {
    web_server.send(400, "text/plain", "参数无效（cloud:1-10）");
    return;
  }
  uvww_didh = l;
  uvww_gcdh = h;
  default_level = c;
  if (EEPROM.read(7) != (uint8_t)l || EEPROM.read(8) != (uint8_t)h || EEPROM.read(11) != (uint8_t)c) {
    EEPROM.write(7, (uint8_t)l);
    EEPROM.write(8, (uint8_t)h);
    EEPROM.write(11, (uint8_t)c);
    EEPROM.commit();
  }
  web_server.send(200, "text/plain", "档位已保存: 低档=" + String(l) + ", 高档=" + String(h) + ", 默认=" + String(c));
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

void handleClearLog()  // /clearlog?token=：清除所有记录，烧水学习重新开始
{
  if (!web_auth()) return;
  if (fs_ready) LittleFS.remove("/log.txt");
  log_boil_clear();  // 删除 /boil2.dat 并清空内存样本
  web_server.send(200, "text/plain", "所有记录已清除，烧水预估重新学习");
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

  if (act == "short") {                 // 短按：操作中→停止；提醒响铃中→静音提醒；空闲→显示时钟（与物理按键同一逻辑）
    int sp = short_press();
    r = (sp == 1) ? "已停止" : (sp == 2 ? "提醒已静音" : "显示时钟");
    beep(100);
  } else if (act == "double" || act == "long") {  // 双击：放水；长按：接水+加热（与物理按键同一逻辑）
    int heat = (act == "long") ? 1 : 0;
    beep(heat ? 400 : 200);
    int res = request_op(level, heat, false);  // 壶中可能有水：第一次只提示（OLED 图标+三短声），10 秒内再按一次确认
    r = (res == 2) ? "壶中可能有水：10 秒内再按一次确认"
        : (res == 1 ? (yzuv == 2 ? "水壶里还有水" : "没检测到水壶") : String(level) + (heat ? "档烧水" : "档接水"));
  } else {
    r = "未知动作";
  }
  web_server.send(200, "text/plain", r);
}

void handleResetDefault()  // /resetdefault?token=：所有设定恢复出厂默认（不含日志）
{
  if (!web_auth()) return;
  yun_pct_heat = 0;       EEPROM.write(0, 0);
  cnt_style = 1;          EEPROM.write(1, 1);
  night_mode = false;     EEPROM.write(2, 0);
  // 夜间自动静音中恢复出厂：night_check 不再运行，必须在这里恢复语音/蜂鸣，否则会一直静音到重启
  if (voice_auto) { voice_muted = false; voice_auto = false; }
  if (beep_auto)  { beep_muted  = false; beep_auto  = false; }
  night_applied = false;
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
  default_level = 8;     EEPROM.write(11, 8);  // 「默认档位」
  EEPROM.commit();
  log_event("恢复出厂设置");
  web_server.send(200, "text/plain", "已恢复出厂设置");
}

void handleCfg()  // /cfg?token=：返回当前生效参数（前端填充按钮/输入框）
{
  if (!web_auth()) return;
  String s = "{\"down\":" + String(down) +
             ",\"downmax\":" + String(down_max) +
             ",\"maxwater\":" + String(uvww_max) +
             ",\"low\":" + String(uvww_didh) +
             ",\"high\":" + String(uvww_gcdh) +
             ",\"default\":" + String(default_level) +
             ",\"style\":" + String(cnt_style) +
             ",\"pmode\":" + String(yun_pct_heat) +
             ",\"sched\":" + String(schedule_hour < 0 ? -1 : (schedule_hour * 60 + schedule_min)) +
             ",\"once\":" + String(schedule_once ? 1 : 0) +
             ",\"night\":" + String(night_mode ? 1 : 0) +
             ",\"bn\":" + String(boil_count) +
             ",\"ratio\":" + String(boil_avg_ratio / 10.0, 1) + "}";
  web_server.send(200, "application/json", s);
}

bool ap_fallback = false;  // 是否在用热点兜底

void wifi_retry_tick()  // 热点兜底：每分钟重试连家里 WiFi，连上就关热点
{
  if (WiFi.status() == WL_CONNECTED) {
    if (ap_fallback) {
      ap_fallback = false;
      WiFi.softAPdisconnect(true);
      WiFi.mode(WIFI_STA);
      log_event("WiFi 已连上，自动关闭热点");
    }
    return;
  }
  if (!ap_fallback) return;
  static unsigned long last_try = 0;
  if (millis() - last_try < 60000UL) return;
  last_try = millis();
  WiFi.begin(ssid, password);   // AP_STA 模式下只影响 STA，热点不断
}

void web_setup()  // 启动网页服务（在 setup() 末尾调用；按原设计开机不显示 IP）
{
  if (WiFi.status() != WL_CONNECTED) {  // 家里 WiFi 连不上时才开热点兜底（此时屏幕提示一次）
    WiFi.mode(WIFI_AP_STA);             // 关键：AP+STA 并存，热点照开，同时还能继续连家里 WiFi
    WiFi.softAP("WaterAdd", "wateradd");
    ap_fallback = true;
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
  web_server.on("/radar", handleRadar);
  web_server.on("/clearradar", handleClearRadar);
  web_server.on("/radar2", handleRadar2);  // 雷达持续时长诊断（v4.9.18 临时，排查后删除）
  web_server.on("/rd", handleRd);           // 雷达原始波形采样（v4.9.20 临时，排查后删除）
  web_server.on("/clrrd", []() { if (!web_auth()) return; rd_clear(); web_server.send(200, "text/plain", "ok"); });
  web_server.on("/clearyzuv", handleClearYz);
  web_server.on("/mute", handleMute);
  web_server.on("/screen", handleScreen);
  web_server.on("/cfg", handleCfg);
  web_server.on("/key", handleKey);
  web_server.on("/resetdefault", handleResetDefault);
  web_server.begin();
}

void web_loop()  // 处理网页请求（在 loop() 中调用）
{
  web_server.handleClient();
}
