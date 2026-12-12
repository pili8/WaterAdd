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
:root{--bg:#FBFAF7;--card:#FFF;--cm:#F0EDE6;--txt:#1F1B17;--txt2:#4A4440;--txt3:#6F6960;--bd:#E5E0D8;--bd2:#D0CABC;--blue:#0061A4;--bs:#E0EDF7;--red:#C2410C;--rs:#FDEBE5;--warn:#B45309;--ws:#FEF3C7;--grn:#15803D;--gs:#E5F8EC;--sw:#C4BEB4;--sh:0 1px 2px rgba(31,27,23,.05)}
body.dark{--bg:#15130F;--card:#1E1B16;--cm:#282420;--txt:#EDEAE4;--txt2:#B5AFA5;--txt3:#8C867C;--bd:#333028;--bd2:#454136;--blue:#6AB4E8;--bs:rgba(106,180,232,.14);--red:#FF8A7A;--rs:rgba(255,138,122,.14);--warn:#F5A623;--ws:rgba(245,166,35,.14);--grn:#5BC98A;--gs:rgba(91,201,138,.14);--sw:#454136;--sh:0 1px 2px rgba(0,0,0,.3)}
*{margin:0;padding:0;box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{overflow-x:hidden;max-width:100%}
body{background:var(--bg);color:var(--txt);font-family:-apple-system,'PingFang SC','Segoe UI',sans-serif;font-size:14px;line-height:1.55;padding:0 16px 60px;max-width:440px;margin:0 auto;transition:background .25s,color .25s,padding-bottom .3s;width:100%}
body.bar .hd{visibility:hidden}  /* 操作条覆盖在标题行的位置：页面不推移、不遮挡其他内容（标题行暂时让位，操作结束恢复） */
/* 顶部操作条：设备按压/放水/烧水期间出现，覆盖在标题行位置（不推移页面、不遮挡其他内容）；数据来自 /state 的 phase/op/remain */
.topbar{position:fixed;top:0;left:0;right:0;z-index:90;display:flex;justify-content:center;transform:translateY(-110%);transition:transform .3s;pointer-events:none}
.topbar.show{transform:none;pointer-events:auto}
.tb-in{display:flex;align-items:center;gap:10px;margin:8px auto 0;width:calc(100% - 32px);max-width:408px;background:var(--card);color:var(--txt);border:1px solid var(--bd);border-radius:12px;padding:8px 8px 8px 14px;box-shadow:0 4px 16px rgba(0,0,0,.14)}
.tb-in .dot{width:8px;height:8px;border-radius:50%;flex:0 0 8px;background:var(--blue)}
.tb-in .lb{font-size:.93em;font-weight:700;flex:1;min-width:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.tb-in .cd{font-variant-numeric:tabular-nums;font-weight:800;font-size:1.05em;white-space:nowrap}
.tb-in .sp{background:var(--red);color:#fff;border:none;border-radius:8px;min-height:34px;padding:0 14px;font-family:inherit;font-weight:700;font-size:.86em;cursor:pointer}
.hd{padding:18px 4px 12px;display:flex;align-items:center;justify-content:space-between}
.hd .t{font-size:1.2em;font-weight:700;display:flex;align-items:center}
.ver{font-size:.6em;font-weight:600;color:var(--txt3);background:var(--cm);border-radius:6px;padding:2px 7px;margin-left:8px;letter-spacing:.02em;line-height:1.4}  /* 版本角标：低调灰色 */
.hd-r{display:flex;align-items:center;gap:12px}
.hd .live{display:flex;align-items:center;gap:5px;font-size:.8em;color:var(--txt2)}
.dot{width:7px;height:7px;border-radius:50%;background:var(--grn)}
.hd .live.off{color:var(--txt3)}
.hd .live.off .dot{background:var(--txt3)}
.tb{width:36px;height:36px;border-radius:10px;border:1px solid var(--bd);background:var(--card);cursor:pointer;display:flex;align-items:center;justify-content:center;color:var(--txt2);transition:transform .15s,background .15s,color .15s}
.tb svg{width:18px;height:18px;fill:none;stroke:currentColor;stroke-width:2;stroke-linecap:round;stroke-linejoin:round}
.tb:active{transform:scale(.92);background:var(--cm);color:var(--txt)}
#icoMoon{display:none}
body.dark #icoSun{display:none}
body.dark #icoMoon{display:block}
.card{background:var(--card);border:1px solid var(--bd);border-radius:12px;padding:16px;margin-bottom:12px;box-shadow:var(--sh)}
.ch{display:flex;align-items:center;justify-content:space-between;gap:10px;min-height:36px;padding:0 0 10px;margin-bottom:12px;border-bottom:1px solid var(--bd)}
.ch .t{font-size:1em;font-weight:700;display:flex;align-items:center;gap:6px}
.snds{display:flex;align-items:center;gap:6px;flex:0 0 auto}
/* 语音/蜂鸣：纯图标小方键（无文字）。开 = 淡蓝底蓝图标；关（静音）= 灰底灰图标 + 斜杠 */
.sbtn{display:flex;align-items:center;justify-content:center;width:32px;height:28px;padding:0;border-radius:9px;border:1px solid transparent;background:var(--bs);cursor:pointer;font-family:inherit;color:var(--blue);transition:all .16s}
.sbtn svg{width:15px;height:15px;flex:0 0 15px;fill:currentColor;stroke:currentColor}
.sbtn svg .slash{display:none;fill:none;stroke:currentColor;stroke-width:2.2;stroke-linecap:round}
.sbtn:active{transform:scale(.92)}
.sbtn:not(.on){background:var(--cm);border-color:var(--bd);color:var(--txt3)}
.sbtn:not(.on) svg .slash{display:block}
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
/* 状态提示行：三个格子下方通栏，同一时刻只显示一条（含义 + 下一步）；没有要说的整行隐藏。操作中/故障走顶部条，不在这里 */
.note{display:none;align-items:center;gap:8px;width:100%;margin:9px 0 0;padding:9px 12px;border-radius:8px;font-size:.8em;font-weight:600;line-height:1.4;white-space:nowrap}
.note.show{display:flex}
.note.ok{background:var(--gs);color:var(--grn)}
.note.info{background:var(--ws);color:var(--warn)}
.note.warn{background:var(--rs);color:var(--red)}
.note .nic{flex:0 0 auto}
.subttl{display:flex;justify-content:space-between;align-items:baseline;gap:10px;font-size:.8em;color:var(--txt2);margin-bottom:8px;font-weight:600}
.subttl span{color:var(--txt3);font-weight:400;text-align:right}
.keyrow{display:flex;gap:12px;justify-content:center;align-items:center}
.keybtn{flex:1;max-width:140px;height:62px;border-radius:14px;border:2px solid var(--bd2);background:linear-gradient(145deg,var(--card) 0%,var(--cm) 100%);color:var(--txt);display:flex;flex-direction:column;align-items:center;justify-content:center;cursor:pointer;user-select:none;-webkit-user-select:none;-webkit-touch-callout:none;touch-action:pan-y;transition:all .12s;font-family:inherit;box-shadow:0 3px 6px rgba(31,27,23,.12),inset 0 1px 0 rgba(255,255,255,.3)}  /* pan-y：手指落在按键上纵向滑动仍滚屏，滑动一开始就取消按压，不会误触 */
.keybtn .kn{font-size:.93em;font-weight:800;line-height:1.25}
.keybtn .kd{font-size:.79em;color:var(--txt2);line-height:1.25}
.keybtn .kl{font-size:.75em;color:var(--txt3);line-height:1.25}
.keybtn.did{border-color:var(--blue);background:var(--bs)}  /* 已识别到操作的即时高亮 */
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
.mem-b{margin-top:6px}  /* 运行状态块：内存 / 雷达 / 壶中水 */
.fold-sub{font-size:.76em;font-weight:700;color:var(--txt3);letter-spacing:.08em;margin:8px 0 4px}
.sub-sep{border-top:1px dashed var(--bd);margin:14px 0 4px}
.fold-bd .sv{font-size:2em;padding:0 0 2px}  /* 与上方舵机控制区分隔 */
.mem-b{height:6px;border-radius:3px;background:var(--bd);margin-top:5px;overflow:hidden}
.mem-b i{display:block;height:100%;width:0;background:var(--grn);border-radius:3px;transition:width .4s}
/* 调试卡：手动控制锁 + 预设按钮按风险着色 + 状态行 */
input[type=range]{touch-action:pan-y}  /* 滑块：竖划滚屏，横划调值 */
.pre-safe{background:var(--gs);color:var(--grn);border-color:transparent}
.pre-water{background:var(--bs);color:var(--blue);border-color:transparent}
.pre-deep{background:var(--ws);color:var(--warn);border-color:transparent}
/* —— 雷达记录 —— */
.hrs{display:flex;align-items:flex-end;gap:2px;height:56px;margin:14px 2px 2px}
.hrs i{flex:1;background:var(--bd2);border-radius:2px 2px 0 0;min-height:2px}
.hrs i.hot{background:var(--blue)}
.hrs-x{display:flex;justify-content:space-between;font-size:.62em;color:var(--txt3);margin:0 2px 10px}
.rlogs{font-family:Menlo,Consolas,monospace;font-size:.78em;color:var(--txt2);line-height:1.9;background:var(--bg);border-radius:6px;padding:10px 12px;max-height:170px;overflow-y:auto;border:1px solid var(--bd)}
.rlogs b{color:var(--txt)}
.cf-o{position:fixed;inset:0;background:rgba(0,0,0,.5);z-index:100;display:none;align-items:center;justify-content:center;padding:20px}
.cf-m{background:var(--card);border:1px solid var(--bd);border-radius:14px;padding:24px;width:100%;max-width:320px;text-align:center}
.cf-m h3{font-size:1.05em;margin-bottom:10px;font-weight:600}
.cf-m p{font-size:.9em;color:var(--txt2);margin-bottom:18px;line-height:1.6}
.cf-b{display:flex;gap:10px}
.cf-b .btn{flex:1;min-height:44px}
.toast{position:fixed;bottom:calc(80px + env(safe-area-inset-bottom));left:50%;opacity:0;transform:translateX(-50%) translateY(50px);background:var(--card);color:var(--txt);border:1px solid var(--bd);box-shadow:0 4px 16px rgba(0,0,0,.16);border-radius:10px;padding:10px 18px;font-size:.9em;font-weight:600;z-index:999;transition:transform .25s,opacity .25s;pointer-events:none;max-width:calc(100% - 40px);white-space:normal;text-align:center;line-height:1.4}  /* 底部（用户要求），抬高到手机浏览器工具栏之上 */
.toast.show{opacity:1;transform:translateX(-50%) translateY(0)}
.toast.ter{background:var(--red);color:#fff;border-color:var(--red);box-shadow:0 4px 16px rgba(194,65,12,.3)}
.pin-o{position:fixed;inset:0;background:rgba(0,0,0,.5);z-index:100;display:flex;align-items:center;justify-content:center;padding:20px}
.pin-m{background:var(--card);border:1px solid var(--bd);border-radius:14px;padding:24px;width:100%;max-width:320px;text-align:center}
.pin-m h3{font-size:1.05em;margin-bottom:16px;font-weight:600}
.pin-i{background:var(--cm);color:var(--txt);border:1px solid var(--bd);border-radius:8px;padding:10px;font-family:inherit;font-size:1.1em;width:100%;text-align:center;letter-spacing:4px;outline:none}
.pin-i:focus{border-color:var(--blue)}
.pin-i.error{border-color:var(--red);animation:shk .3s}
.pin-e{font-size:.8em;color:var(--red);min-height:1.4em;margin:4px 0 2px;text-align:center}
@keyframes shk{0%,100%{transform:translateX(0)}25%{transform:translateX(-4px)}75%{transform:translateX(4px)}}
.pin-b{display:flex;gap:10px;margin-top:14px}
.pin-b .btn{flex:1;min-height:44px}
</style></head><body>

<div class="topbar" id="topbar"><div class="tb-in"><div class="dot" id="tbDot"></div><div class="lb" id="tbLb"></div><div class="cd" id="tbCd"></div><button class="sp" id="tbBtn" onclick="spClick()">停止</button></div></div>

<div class="pin-o" id="gate">
<div class="pin-m">
<h3>🔒 Water Add</h3>
<input type="password" class="pin-i" id="pw" placeholder="密码" autocomplete="off" autocapitalize="off" autocorrect="off" spellcheck="false" onkeydown="if(event.key==='Enter')login()">
<div class="pin-e" id="pinMsg"></div>
<div class="pin-b">
<button class="btn" onclick="pw.value=''">清除</button>
<button class="btn bw" id="btnLogin" onclick="login()">解锁</button>
</div>
</div></div>

<div id="app" style="display:none">
<div class="hd">
<div class="t">Water Add<small class="ver">v)=====" FW_VERSION R"=====(</small></div>
<div class="hd-r"><div class="live" id="live"><div class="dot"></div><span id="liveTxt">在线</span></div><button class="tb" onclick="toggleTheme()" id="tBtn" aria-label="切换日间/夜间"><svg id="icoSun" viewBox="0 0 24 24"><circle cx="12" cy="12" r="4"/><path d="M12 2v2.5M12 19.5V22M2 12h2.5M19.5 12H22M4.9 4.9l1.8 1.8M17.3 17.3l1.8 1.8M4.9 19.1l1.8-1.8M17.3 6.7l1.8-1.8"/></svg><svg id="icoMoon" viewBox="0 0 24 24"><path d="M20 14.5A8 8 0 0 1 9.5 4a8 8 0 1 0 10.5 10.5z"/></svg></button></div>
</div>

<!-- 实时状态：OLED 为设备显存镜像（/screen 每 500ms），待机时设备灭屏，这里同样是黑的 -->
<div class="card">
<div class="ch"><span class="t">📺 实时状态</span></div>
<div class="live-grid">
<div class="live-left"><canvas id="oled" width="256" height="128"></canvas></div>
<div class="st sv-mini">
<svg class="sv-svg" viewBox="0 0 56 56"><path d="M 10 28 A 18 18 0 0 1 46 28" fill="none" stroke="var(--txt3)" stroke-width="1.5" stroke-dasharray="2,3"/><rect x="16" y="36" width="24" height="14" rx="2.5" fill="var(--cm)" stroke="var(--txt3)" stroke-width="1"/><rect x="10" y="39" width="5" height="5" rx="1" fill="var(--cm)" stroke="var(--txt3)" stroke-width=".5"/><rect x="41" y="39" width="5" height="5" rx="1" fill="var(--cm)" stroke="var(--txt3)" stroke-width=".5"/><rect x="23" y="28" width="10" height="10" fill="var(--cm)" stroke="var(--txt3)" stroke-width=".5"/><circle cx="28" cy="28" r="4" fill="#fff" stroke="var(--txt2)" stroke-width="1.5"/><line id="svArm" x1="28" y1="28" x2="28" y2="9" stroke="var(--blue)" stroke-width="3" stroke-linecap="round"/><circle cx="28" cy="28" r="2" fill="var(--blue)"/></svg>
<div class="v"><span id="svDeg">--</span>°<span class="svtag">舵机</span></div>
</div>
</div>
<div class="lg3">
<div class="st mst" id="g_heat" style="--ac:var(--red)"><svg viewBox="0 0 24 24"><path d="M8.5 14.5A2.5 2.5 0 0 0 11 12c0-1.38-.5-2-1-3-1.072-2.143-.224-4.054 2-6 .5 2.5 2 4.9 4 6.5 2 1.6 3 3.5 3 5.5a7 7 0 1 1-14 0c0-1.153.433-2.294 1-3a2.5 2.5 0 0 0 2.5 2.5z"/></svg><div class="mw"><div class="v" id="v_heat">--</div><div class="l">加热灯</div></div></div>
<div class="st mst" id="g_kettle" style="--ac:var(--grn)"><svg viewBox="0 0 24 24"><g transform="translate(-1.1 -1.0) scale(1.09)"><path class="k-body" d="M4 7.4c0-.9.7-1.6 1.6-1.6h9.8c.9 0 1.6.7 1.6 1.6v7c0 3.1-2.5 5.6-5.6 5.6h-1.8C6.5 20 4 17.5 4 14.4z"/><path class="k-hd" d="M17.4 10.2h1.2c1.6 0 2.8 1.2 2.8 2.8s-1.2 2.8-2.8 2.8h-1.2"/><path class="k-lid" d="M9 4.4h4"/></g></svg><div class="mw"><div class="v" id="v_kettle">--</div><div class="l">水壶</div></div></div>
<div class="st mst" id="g_yzuv" style="--ac:var(--blue)"><svg viewBox="0 0 24 24"><path d="M12 22a7 7 0 0 0 7-7c0-2-1-3.9-3-5.5s-3.5-4-4-6.5c-.5 2.5-2 4.9-4 6.5C6 11.1 5 13 5 15a7 7 0 0 0 7 7z"/></svg><div class="mw"><div class="v" id="v_yzuv">--</div><div class="l">壶中水</div></div></div>
</div>
<div class="note" id="note"><span class="nic" id="noteIco">✓</span><span id="noteTxt"></span></div>
</div>

<!-- 取水烧水 -->
<div class="card">
<div class="ch"><span class="t">💧 取水烧水</span><span class="snds">
<button class="sbtn on" id="sw_voice" title="语音播报：点按切换静音" onclick="toggleMute('voice',this)"><svg viewBox="0 0 24 24"><path d="M11 5.5 6.5 9H3v6h3.5L11 18.5z"/><path d="M15 9.5a3.5 3.5 0 0 1 0 5" fill="none" stroke="currentColor" stroke-width="2.1" stroke-linecap="round"/><path d="M17.8 6.8a7.5 7.5 0 0 1 0 10.4" fill="none" stroke="currentColor" stroke-width="2.1" stroke-linecap="round"/><line class="slash" x1="4" y1="4" x2="20" y2="20"/></svg></button>
<button class="sbtn on" id="sw_beep" title="蜂鸣提示：点按切换静音" onclick="toggleMute('beep',this)"><svg viewBox="0 0 24 24"><path d="M18 8.5a6 6 0 1 0-12 0c0 6.5-2.5 8.5-2.5 8.5h17S18 15 18 8.5z"/><path d="M13.7 20.5a2 2 0 0 1-3.4 0" fill="none" stroke="currentColor" stroke-width="2.1" stroke-linecap="round"/><line class="slash" x1="4" y1="4" x2="20" y2="20"/></svg></button>
</span></div>
<div class="subttl">快捷操作<span>短按停止或亮屏 / 双击接水 / 长按烧水</span></div>
<div class="keyrow">
<button class="keybtn" id="wk1"><span class="kn">KEY1</span><span class="kd">低档</span><span class="kl" id="kl1">4档</span></button>
<button class="keybtn" id="wk2"><span class="kn">KEY2</span><span class="kd">高档</span><span class="kl" id="kl2">8档</span></button>
</div>
<div class="sep">
<div class="subttl">精确控制<span>自选档位</span></div>
<div class="lvl"><span class="n" id="lvv">4</span><em>档</em><span class="i" id="lvi">≈ 14 秒</span></div>
<input type="range" id="lv" min="1" max="10" step="1" value="4" oninput="lvd(this.value);paint(this)">
<div class="acts">
<button class="btn bsb" id="bWater" onclick="cmd(0)">接水<span class="bs">压完自动抬</span></button>
<button class="btn bsw" id="bHeat" onclick="cmd(2)">只加热<span class="bs">灯亮即抬</span></button>
<button class="btn bw" id="bBoil" onclick="cmd(1)">烧水<span class="bs">接水 + 加热</span></button>
</div>
<button class="stopbtn" onclick="stp()">⏹ 停止（立即抬起）</button>
</div>
</div>

<!-- 烧水记录：/boil + /log，格式与 log_complete() 一致 -->
<div class="sect">
<div class="sh2" onclick="this.parentElement.classList.toggle('open')"><div class="ic" style="background:var(--gs);color:var(--grn)"><svg viewBox="0 0 24 24"><path d="M5 20v-7M12 20V5M19 20v-5"/></svg></div><div class="if"><div class="nm">烧水记录</div><div class="ds">烧水统计 · 使用日志</div></div><span class="cv">▾</span></div>
<div class="sb">
<div style="display:flex;justify-content:space-between;align-items:center;gap:8px;margin-bottom:8px"><span class="hint">烧水比 = 烧水时间 ÷ 接水时间 · 越用越准</span><button class="lnk" onclick="clearLog()">清除记录</button></div>
<div class="stats">
<div class="st"><div class="v" id="b_avg">--</div><div class="l">平均耗时</div></div>
<div class="st"><div class="v" id="b_cnt">--</div><div class="l">烧水次数</div></div>
<div class="st"><div class="v" id="b_ratio" style="color:var(--grn)">--</div><div class="l">烧水比</div></div>
</div>
<div class="logs" id="logbox">加载中...</div>
</div>
</div>

<!-- 雷达记录：独立模块（/radar.txt），不受「清除记录」影响 -->
<div class="sect">
<div class="sh2" onclick="this.parentElement.classList.toggle('open')"><div class="ic" style="background:var(--cm);color:var(--txt2)"><svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="1.6"/><path d="M8.2 8.2a5.4 5.4 0 0 0 0 7.6M15.8 8.2a5.4 5.4 0 0 1 0 7.6M5.5 5.5a9.2 9.2 0 0 0 0 13M18.5 5.5a9.2 9.2 0 0 1 0 13"/></svg></div><div class="if"><div class="nm">雷达记录</div><div class="ds">有人经过的时间 · 独立保存</div></div><span class="cv">▾</span></div>
<div class="sb">
<div style="display:flex;justify-content:space-between;align-items:center;gap:8px;margin-bottom:8px"><span class="hint">60 秒内重复触发只记一次 · 近 7 天按时段分布</span><button class="lnk" onclick="cfRadar.style.display='flex'">清除雷达记录</button></div>
<div class="stats"><div class="st"><div class="v" id="rToday">--</div><div class="l">今日经过</div></div><div class="st"><div class="v" id="rWeek">--</div><div class="l">近 7 天</div></div><div class="st"><div class="v" id="rDays">--</div><div class="l">保留天数</div></div></div>
<div class="hrs" id="hrs"></div><div class="hrs-x"><span>0</span><span>6</span><span>12</span><span>18</span><span>23</span></div>
<div class="rlogs" id="rlogs">加载中...</div>
</div></div>

<!-- 设备设定 -->
<div class="sect">
<div class="sh2" onclick="this.parentElement.classList.toggle('open')"><div class="ic" style="background:var(--bs);color:var(--blue)"><svg viewBox="0 0 24 24"><path d="M4 7h8M16 7h4M4 12h2M10 12h10M4 17h11M19 17h1"/><circle cx="14" cy="7" r="2"/><circle cx="8" cy="12" r="2"/><circle cx="17" cy="17" r="2"/></svg></div><div class="if"><div class="nm">设备设定</div><div class="ds">保存在设备 · 重启不丢失</div></div><span class="cv">▾</span></div>
<div class="sb">
<div class="row col" style="gap:10px"><div class="lb">按键默认档位<small>「默认」= 语音"开始自动烧水 / 开始接水"和小爱"打开饮水机"用的档</small></div>
<div class="ig"><div class="if2"><div class="fl">KEY1 低档</div><input type="number" id="lvl_low" min="1" max="10" value="4"></div><div class="if2"><div class="fl">KEY2 高档</div><input type="number" id="lvl_high" min="1" max="10" value="8"></div><div class="if2"><div class="fl">默认</div><input type="number" id="lvl_default" min="1" max="10" value="8"></div><button class="btn bsb bs2" style="flex:0 0 52px;padding:6px 8px" onclick="saveLevels()">保存</button></div></div>
<div class="row"><div class="lb">夜间静音<small>23:00 ~ 07:00 自动关闭语音与蜂鸣（故障报警除外）</small></div><div class="sw" id="nm_sw" onclick="this.classList.toggle('on');setNight(this.classList.contains('on')?1:0)"></div></div>
<div class="row col" style="gap:8px"><div class="lb">云端命令模式<small>米家 / 巴法云的「打开」和百分比命令都按这个执行</small></div><div class="seg" style="width:220px;align-self:flex-end"><button class="sg" id="pm0" onclick="setPmode(0)">只放水</button><button class="sg" id="pm1" onclick="setPmode(1)">接水+加热</button></div></div>
<div class="row col" style="gap:8px"><div class="lb">屏幕倒计时<small>按「烧水 80%」+ 秒数同屏，或只显示大号秒数</small></div><div class="seg" style="width:220px;align-self:flex-end"><button class="sg" id="cs0" onclick="setcnt(0)">同屏</button><button class="sg act" id="cs1" onclick="setcnt(1)">分开</button></div></div>
<div class="row col" style="gap:8px;border-bottom:none">
<div class="row" style="padding:0"><div class="lb" style="flex:0 0 auto;white-space:nowrap">定时烧水</div><div class="seg" style="flex:0 0 220px"><button class="sg act" id="sch_daily" onclick="schMode(1)">每天</button><button class="sg" id="sch_once" onclick="schMode(2)">仅一次</button><button class="sg" id="sch_off" onclick="schMode(0)">关闭</button></div></div>
<div class="tmrow"><input type="time" id="sch_time" value="07:00" onchange="schApply()"></div>
</div>
<div class="ft"><button class="lnk" onclick="cfReset.style.display='flex'">恢复出厂设置</button></div>
</div>
</div>

<!-- 调试 · 标定 -->
<div class="sect">
<div class="sh2" onclick="this.parentElement.classList.toggle('open')"><div class="ic" style="background:var(--ws);color:var(--warn)"><svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="8.5"/><path d="M12 12l3.5-4.5"/><circle cx="12" cy="12" r="1.3" fill="currentColor"/></svg></div><div class="if"><div class="nm">调试 · 标定</div><div class="ds">内存与雷达状态 · 舵机控制与角度保存</div></div><span class="cv">▾</span></div>
<div class="sb">
<div class="blk-t">运行状态</div>
<div class="stats3"><div class="st3"><div class="v" id="memPct">--</div><div class="l" id="memTxt">内存</div><div class="f"><div class="mem-b"><i id="memBar"></i></div></div></div><div class="st3"><div class="v"><i class="rddot" id="rdDot"></i><span id="rdShort">--</span></div><div class="l">雷达</div><div class="f" id="rdTxt">开机触发 -- 次</div></div><div class="st3"><div class="v" id="yzTxt">--</div><div class="l">壶中水</div><div class="f"><button class="lnk" onclick="cfYz.style.display='flex'">清除状态</button></div></div></div>
<div class="fold">
<div class="fold-hd" onclick="this.parentElement.classList.toggle('open')"><span class="fold-t">舵机标定与手动控制<small>默认折叠防误触 · 滑块松手才执行 · 角度与水量写入设备</small></span><span class="fold-cv">▾</span></div>
<div class="fold-bd">
<div class="fold-sub">手动控制</div>
<div class="sv" id="deg">115°</div>
<input type="range" id="ang" min="0" max="180" step="1" value="115" oninput="deg.textContent=this.value+'°'" onchange="go(this.value)">
<div class="adj">
<button class="btn bs2" onclick="rel(-10)">−10</button><button class="btn bs2" onclick="rel(-5)">−5</button><button class="btn bs2" onclick="rel(-1)">−1</button><button class="btn bs2" onclick="rel(1)">+1</button><button class="btn bs2" onclick="rel(5)">+5</button><button class="btn bs2" onclick="rel(10)">+10</button>
</div>
<div class="adj3">
<button class="btn bs2 pre-safe" id="btnUp" onclick="go(CFG.up)">复位 0°</button><button class="btn bs2 pre-water" id="btnDown" onclick="go(CFG.down)">放水 115°</button><button class="btn bs2 pre-deep" id="btnMax" onclick="go(CFG.downmax)">深压 160°</button>
</div>
<div class="fold-tip">手动按压超过 总接水秒数 + 10 秒会自动抬起（当前 <span id="capS">46</span> 秒）</div>
<div class="sub-sep"></div>
<div class="fold-sub">保存标定值</div>
<div class="ig"><div class="if2"><div class="fl">接水角度</div><input type="number" id="sv_down" min="30" max="180" value="115"></div><div class="if2"><div class="fl">深压角度</div><input type="number" id="sv_max" min="50" max="180" value="160"></div><button class="btn bsb bs2" style="flex:0 0 64px" onclick="saveServo()">保存</button></div>
<div class="ig" style="margin-top:8px"><div class="if2"><div class="fl">总接水秒数</div><input type="number" id="sv_maxwater" min="10" max="120" value="36"></div><button class="btn bsb bs2" style="flex:0 0 64px" onclick="saveMaxWater()">保存</button></div>
<div class="fold-tip">甩角度 = 深压角 ±3° · 10 档 = 100% = 总秒数</div>
</div>
</div>
</div>
</div>

<div class="cf-o" id="cfReset" onclick="if(event.target===this)this.style.display='none'"><div class="cf-m"><h3>⚠️ 恢复出厂设置</h3><p>舵机角度、按键档位、定时烧水、<br>夜间静音、屏幕样式全部恢复默认<br><br>使用日志和烧水统计不受影响</p><div class="cf-b"><button class="btn" onclick="cfReset.style.display='none'">取消</button><button class="btn bd2" onclick="cfReset.style.display='none';doReset()">确认恢复</button></div></div></div>
<div class="cf-o" id="cfClear" onclick="if(event.target===this)this.style.display='none'"><div class="cf-m"><h3>⚠️ 清除所有记录</h3><p>烧水统计和使用日志将被清空<br>烧水预估将重置为默认值 5 分钟</p><div class="cf-b"><button class="btn" onclick="cfClear.style.display='none'">取消</button><button class="btn bd2" onclick="cfClear.style.display='none';doClear()">确认清除</button></div></div></div>
<div class="cf-o" id="cfYz" onclick="if(event.target===this)this.style.display='none'"><div class="cf-m"><h3>🫖 清除壶中水状态</h3><p>仅在水壶传感器失效、且你确认水已倒掉或拿出时使用<br>这会绕过"壶中有水"的防溢出拦截</p><div class="cf-b"><button class="btn" onclick="cfYz.style.display='none'">取消</button><button class="btn bd2" onclick="cfYz.style.display='none';doClearYz()">确认清除</button></div></div></div>
<div class="cf-o" id="cfRadar" onclick="if(event.target===this)this.style.display='none'"><div class="cf-m"><h3>📡 清除雷达记录</h3><p>所有经过时间将被清空<br>不影响使用日志和烧水统计</p><div class="cf-b"><button class="btn" onclick="cfRadar.style.display='none'">取消</button><button class="btn bd2" onclick="cfRadar.style.display='none';doClearRadar()">确认清除</button></div></div></div>
<div class="cf-o" id="cfWater" onclick="if(event.target===this)this.style.display='none'"><div class="cf-m"><h3>💧 壶中可能有水</h3><p>上次放水中途停止，水壶里可能已经有水<br>继续放水可能溢出</p><div class="cf-b"><button class="btn" onclick="cfWater.style.display='none'">取消</button><button class="btn bd2" onclick="cfWater.style.display='none';cmdConfirm()">继续</button></div></div></div>
</div>

<script>
var T=localStorage.wa_t||'',cur=0,UW=36,CS=1;
var CFG={up:0,down:115,downmax:160,maxwater:36,low:4,high:8,style:1};
var q=new URLSearchParams(location.search);
if(q.get('token')){T=q.get('token');localStorage.wa_t=T;history.replaceState(null,'','/');}
function api(p){return fetch(p+(p.indexOf('?')<0?'?':'&')+'token='+encodeURIComponent(T));}
/* ---------- 通用 ---------- */
var toastEl=null,toastT=0;
function toast(m,ok){if(!toastEl){toastEl=document.createElement('div');toastEl.className='toast';document.body.appendChild(toastEl)}toastEl.textContent=m;toastEl.classList.toggle('ter',ok===false);toastEl.classList.add('show');clearTimeout(toastT);toastT=setTimeout(function(){toastEl.classList.remove('show')},2200);}
function toggleTheme(){document.body.classList.toggle('dark');try{localStorage.setItem('wa_th',document.body.classList.contains('dark')?'d':'l')}catch(e){}}  /* 图标由 CSS 按 body.dark 切换太阳/月亮 */
function paint(r){var p=(r.value-r.min)/(r.max-r.min)*100;r.style.setProperty('--p',p+'%');}
/* ---------- 控制：/cmd /stop /set /key ---------- */
function lvd(v){lvv.textContent=v;lvi.textContent='≈ '+Math.round(v*UW/10)+' 秒';}
function cmd(h){api('/cmd?level='+lv.value+'&heat='+h).then(function(r){return r.text()}).then(function(s){if(s.indexOf('可能有水')>=0){pendH=h;cfWater.style.display='flex';return}toast(s)}).catch(function(){toast('网络错误',false)});}
var pendH=-1;
function cmdConfirm(){if(pendH<0)return;var h=pendH;pendH=-1;api('/cmd?level='+lv.value+'&heat='+h+'&confirm=1').then(function(r){return r.text()}).then(function(s){toast(s)}).catch(function(){toast('网络错误',false)});}
function stp(){api('/stop').then(function(r){return r.text()}).then(function(s){toast(s)}).catch(function(){toast('网络错误',false)});}
/* 手动舵机：拖动时节流（120ms 发一次）+ 串行（上一个请求未返回不发下一个，避免乱序乱跳）+ 松手立即发最终值 */
var setBusy=false,setPend=false,setT=0;
/* 手动舵机控制放在「舵机标定与手动控制」折叠页里，默认折叠即防误触；滑块松手才执行、竖划滚屏 */
function go(a){a=Math.min(180,Math.max(0,Math.round(+a||0)));cur=a;deg.textContent=a+'°';ang.value=a;paint(ang);clearTimeout(setT);setT=setTimeout(sendSet,120);}
function sendSet(){clearTimeout(setT);if(setBusy){setPend=true;return}setBusy=true;api('/set?a='+cur).then(function(r){if(r.status==409)return r.text().then(function(s){toast(s,false)})}).catch(function(){}).then(function(){setBusy=false;if(setPend){setPend=false;sendSet()}});}
function rel(d){go(cur+d);}
ang.addEventListener('change',sendSet);
function keyApi(btn,act){api('/key?btn='+btn+'&act='+act).then(function(r){return r.text()}).then(function(s){toast(s)}).catch(function(){toast('网络错误',false)});}
/* ---------- 设定：/setcnt /night /mute /schedule /setlevel /setservo /setmaxwater ---------- */
function setcnt(v){api('/setcnt?m='+v).then(function(r){return r.text()}).then(function(s){toast(s);cntUI(v)}).catch(function(){toast('网络错误',false)});}
function cntUI(v){CS=v;cs0.className='sg'+(v==0?' act':'');cs1.className='sg'+(v==1?' act':'');}
function setNight(v){api('/night?on='+v).then(function(r){return r.text()}).then(function(s){toast(s)}).catch(function(){toast('网络错误',false)});}
function pmodeUI(v){pm0.className='sg'+(v==0?' act':'');pm1.className='sg'+(v==1?' act':'');}
function setPmode(v){api('/setmode?m='+v).then(function(r){return r.text()}).then(function(s){toast(s);pmodeUI(v)}).catch(function(){toast('网络错误',false)});}
function toggleMute(dev,el){el.classList.toggle('on');var on=el.classList.contains('on')?1:0;api('/mute?dev='+dev+'&muted='+(on?0:1)).then(function(r){return r.text()}).then(function(s){toast(s)}).catch(function(){toast('网络错误',false)});}
function saveLevels(){api('/setlevel?low='+lvl_low.value+'&high='+lvl_high.value+'&default='+lvl_default.value).then(function(r){return r.text()}).then(function(s){toast(s);if(s.indexOf('已保存')>=0)syncKey()}).catch(function(){toast('网络错误',false)});}
function saveServo(){api('/setservo?down='+sv_down.value+'&max='+sv_max.value).then(function(r){return r.text()}).then(function(s){toast(s);if(s.indexOf('已保存')>=0){CFG.down=+sv_down.value;CFG.downmax=+sv_max.value;btnDown.textContent='放水 '+CFG.down+'°';btnMax.textContent='深压 '+CFG.downmax+'°';}}).catch(function(){toast('网络错误',false)});}
function saveMaxWater(){api('/setmaxwater?s='+sv_maxwater.value).then(function(r){return r.text()}).then(function(s){toast(s);UW=+sv_maxwater.value;lvd(lv.value);capS.textContent=UW+10}).catch(function(){toast('网络错误',false)});}
function syncKey(){kl1.textContent=(lvl_low.value||'—')+'档';kl2.textContent=(lvl_high.value||'—')+'档';}
var schModeVal=1;
function schApply(){var tv=(sch_time.value||'07:00').split(':'),h=parseInt(tv[0]||'7',10),m=parseInt(tv[1]||'0',10),once=(schModeVal==2)?1:0;if(schModeVal==0)h=-1;api('/schedule?h='+h+'&m='+m+'&once='+once).then(function(r){return r.text()}).then(function(s){if(schModeVal==0)toast('定时已关闭');else toast('定时已设 '+((h<10?'0':'')+h)+':'+((m<10?'0':'')+m)+(once?'（仅一次）':'（每天）'))}).catch(function(){toast('网络错误',false)});}
function schMode(m){schModeVal=m;sch_off.className='sg'+(m==0?' act':'');sch_daily.className='sg'+(m==1?' act':'');sch_once.className='sg'+(m==2?' act':'');schApply();}
function loadSch(){api('/schedule').then(function(r){return r.json()}).then(function(j){if(j.h>=0){sch_time.value=(j.h<10?'0':'')+j.h+':'+(j.m<10?'0':'')+j.m;schModeVal=j.once?2:1}else schModeVal=0;sch_off.className='sg'+(schModeVal==0?' act':'');sch_daily.className='sg'+(schModeVal==1?' act':'');sch_once.className='sg'+(schModeVal==2?' act':'')}).catch(function(){});}
/* ---------- 数据：/boil /log /clearlog /cfg ---------- */
function loadBoil(){api('/boil').then(function(r){return r.json()}).then(function(j){var rt=j.avg/10;b_avg.textContent=j.avg>0?(rt*UW/60).toFixed(1)+' 分':'--';b_cnt.textContent=j.count;b_ratio.textContent=j.avg>0?rt.toFixed(1):'--';}).catch(function(){});}
/* 使用日志：文件只读末尾 3KB，首行可能是半截残行 → 只保留以 [MM-DD 或 [-- 开头的完整记录行，倒序显示 */
function loadLog(){api('/log').then(function(r){return r.text()}).then(function(s){var _ls=(s||'').split('\n').filter(function(x){return /^(\[\d\d-\d\d |\[--)/.test(x)});_ls.reverse();logbox.textContent=_ls.length?_ls.join('\n'):'暂无记录'}).catch(function(){logbox.textContent='加载失败'});}
/* 雷达记录：设备每行 "[MM-DD 周X] HH:MM"（按时间顺序），这里按天聚合、倒序显示，并统计近 7 天 24 小时分布 */
function loadRadar(){api('/radar').then(function(r){return r.text()}).then(function(s){
  var days={},order=[],h=[],i;for(i=0;i<24;i++)h[i]=0;
  (s||'').split('\n').forEach(function(l){var m=l.match(/^\[(\d\d-\d\d .)\] ([01]\d|2[0-3]):([0-5]\d)$/);if(!m)return;if(!days[m[1]]){days[m[1]]=[];order.push(m[1])}days[m[1]].push(m[2]+':'+m[3]);h[+m[2]]++});
  order.reverse();
  var d=new Date(),p=function(n){return(n<10?'0':'')+n},today=p(d.getMonth()+1)+'-'+p(d.getDate())+' '+'日一二三四五六'[d.getDay()];
  var wk=0,html=[];order.forEach(function(k,idx){if(idx<7)wk+=days[k].length;html.push('<b>['+k+']</b> '+days[k].length+' 次&nbsp;&nbsp;'+days[k].join(' '))});
  rToday.textContent=(order.length&&order[0]===today)?days[today].length:0;rWeek.textContent=wk;rDays.textContent=order.length;
  var mx=Math.max.apply(null,h)||1,bar='';for(i=0;i<24;i++)bar+='<i class="'+(h[i]?'hot':'')+'" style="height:'+Math.round(h[i]/mx*100)+'%"></i>';hrs.innerHTML=bar;
  rlogs.innerHTML=html.length?html.join('<br>'):'暂无记录';
}).catch(function(){rlogs.textContent='加载失败'});}
function doClearYz(){api('/clearyzuv').then(function(r){return r.text()}).then(function(s){toast(s)}).catch(function(){toast('网络错误',false)});}
function doClearRadar(){api('/clearradar').then(function(r){return r.text()}).then(function(s){toast(s);loadRadar()}).catch(function(){toast('网络错误',false)});}
function clearLog(){cfClear.style.display='flex';}
function doClear(){api('/clearlog').then(function(r){return r.text()}).then(function(s){toast(s);loadBoil();loadLog()}).catch(function(){toast('网络错误',false)});}
function doReset(){api('/resetdefault').then(function(r){return r.text()}).then(function(s){toast(s);setTimeout(function(){location.reload()},900)}).catch(function(){toast('网络错误',false)});}
function loadCfg(){api('/cfg').then(function(r){return r.json()}).then(function(j){CFG=j;btnDown.textContent='放水 '+j.down+'°';btnMax.textContent='深压 '+j.downmax+'°';sv_down.value=j.down;sv_max.value=j.downmax;sv_maxwater.value=j.maxwater;lvl_low.value=j.low;lvl_high.value=j.high;lvl_default.value=(j.default!==undefined?j.default:j.cloud);UW=j.maxwater;capS.textContent=UW+10;cntUI(j.style);syncKey();pmodeUI(j.pmode);lvd(lv.value);cur=j.down;deg.textContent=j.down+'°';ang.value=j.down;paint(ang);loadBoil();}).catch(function(){});}
/* ---------- 状态轮询 /state：三格 + 静音胶囊 + 舵机 + 吸顶条 ---------- */
var lastFseq=-1,faultAck=false;  // 故障提醒序号：固件每 5 分钟重复提醒时 +1，页面重新弹出；点"知道了"只隐藏到下次提醒
function bar(j){
  var ph=j.phase||'',on=!!ph;
  if(j.fault){if(j.fseq!==lastFseq){lastFseq=j.fseq;faultAck=false}on=!faultAck;tbBtn.textContent='知道了'}
  else{if(lastFseq>=0){lastFseq=-1;faultAck=false}tbBtn.textContent='停止'}
  topbar.classList.toggle('show',on);document.body.classList.toggle('bar',on);  // 出现时页面下推 64px，不遮标题行
  bWater.classList.remove('run');bHeat.classList.remove('run');bBoil.classList.remove('run');
  if(j.fault){tbLb.textContent='⚠ 持续加热超时';tbCd.textContent='请检查水壶';tbDot.style.background='var(--red)';return}
  if(!on)return;
  var b=(j.op=='接水')?bWater:(j.op=='只加热'?bHeat:bBoil);if(b)b.classList.add('run');
  tbLb.textContent=j.op+(j.op=='只加热'?'':' '+j.lv+'档');
  tbCd.textContent=(j.remain<0)?'':((j.over?'超时 ':'')+j.remain+' 秒');
  tbDot.style.background=j.heat?'var(--red)':(ph=='press'?'var(--warn)':'var(--blue)');
}
function spClick(){if(tbBtn.textContent=='知道了'){faultAck=true;topbar.classList.remove('show')}else stp();}
var stFail=0,prevPhase='';
/* 状态提示行：优先级 水已烧好 > 可能有水 > 水壶不在 */
function renderNote(j){var t='',c='';if(j.yzuv==2&&j.boiled){t='水已烧好，记得喝';c='ok'}else if(j.yzuv==1){t='壶中可能有水，再接水会先提醒';c='info'}else if(j.kettle===0){t='没检测到水壶，请放回';c='warn'}if(!t){note.className='note';return}note.className='note show '+c;noteIco.textContent=c==='ok'?'✓':(c==='info'?'💧':'🫖');noteTxt.textContent=t}
function tick(){api('/state').then(function(r){return r.json()}).then(function(j){
  stFail=0;live.classList.remove('off');liveTxt.textContent='在线';
  g_heat.classList.toggle('on',!!j.heat);v_heat.textContent=j.heat?'加热中':'待机';
  g_kettle.classList.toggle('on',!!j.kettle);v_kettle.textContent=j.kettle?'在位':'不在';
  g_yzuv.classList.toggle('on',j.yzuv>0);g_yzuv.style.setProperty('--ac',j.yzuv==2?'var(--blue)':'var(--warn)');v_yzuv.textContent=j.yzuv==2?(j.boiled?'已烧开':'有水'):(j.yzuv==1?'可能有水':'无水');
  if(typeof j.voice_muted!=='undefined')sw_voice.className='sbtn'+(j.voice_muted?'':' on');
  if(typeof j.beep_muted!=='undefined')sw_beep.className='sbtn'+(j.beep_muted?'':' on');
  if(j.servo!==undefined){var a=Math.max(0,Math.min(180,+j.servo||0));svDeg.textContent=a;var rad=(a-90)*Math.PI/180;svArm.setAttribute('x2',(28+19*Math.cos(rad)).toFixed(1));svArm.setAttribute('y2',(28+19*Math.sin(rad)).toFixed(1));}
  if(j.phase!==undefined)bar(j);
  if(j.yzuv!==undefined){renderNote(j);if(prevPhase==='boil'&&!j.phase&&j.boiled)toast('✓ 烧水完成');prevPhase=j.phase||'';}  // 亲眼看到烧水结束才弹一次
  if(j.heap!==undefined){var used=Math.max(0,81920-j.heap),mp=Math.round(used/81920*100);memPct.textContent=(100-mp)+'%';memPct.style.color=(100-mp)<15?'var(--red)':(mp>70?'var(--warn)':'var(--txt)');memTxt.textContent='内存 · '+Math.round(j.heap/1024)+' KB';memBar.style.width=mp+'%';memBar.style.background=mp>85?'var(--red)':(mp>70?'var(--warn)':'var(--grn)');}
  if(j.rd!==undefined){rdShort.textContent=j.rd?'有人':'无人';rdTxt.textContent='开机触发 '+(j.re||0)+' 次';rdDot.className='rddot'+(j.rd?' on':'');}
  if(j.yzuv!==undefined){yzTxt.textContent=j.yzuv==2?(j.boiled?'已烧开':'有水'):(j.yzuv==1?'可能有水':'无水');yzTxt.style.color=j.yzuv==2?(j.boiled?'var(--grn)':'var(--blue)'):(j.yzuv==1?'var(--warn)':'var(--txt3)');}  /* 雷达测试：对着它挥手，信号应变成高、次数增加 */
}).catch(function(){if(++stFail>=4){live.classList.add('off');liveTxt.textContent='离线'}});}  // 连续 2 秒拿不到状态 → 顶部显示离线

/* ---------- OLED 镜像：拉取显存 → 逐像素绘制（2 倍分辨率） ---------- */
var octx=oled.getContext('2d'),mTimer=null;
octx.fillStyle='#000';octx.fillRect(0,0,256,128);
function drawOLED(u8){
  if(!u8||u8.length<1024)return;
  octx.fillStyle='#000';octx.fillRect(0,0,256,128);octx.fillStyle='#fff';
  for(var y=0;y<64;y++){var page=y>>3,bit=y&7,base=page*128;for(var x=0;x<128;x++){if((u8[base+x]>>bit)&1)octx.fillRect(x*2,y*2,2,2);}}  // u8g2 显存 = SSD1306 页格式，最低位是最上面一行
}
function pollMirror(){
  if(document.hidden)return;
  fetch('/screen?token='+encodeURIComponent(T)).then(function(r){return r.arrayBuffer()}).then(function(ab){drawOLED(new Uint8Array(ab))}).catch(function(){});
}
function startMirror(){if(mTimer)clearInterval(mTimer);mTimer=setInterval(pollMirror,500);pollMirror();}
document.addEventListener('visibilitychange',function(){if(!document.hidden){pollMirror();tick();}});  // 回到前台立即刷新一次；后台期间两路轮询都暂停

/* ---------- 模拟按键：短按/双击/长按（与设备 OneButton 手势一致）----------
   用 Pointer 事件：触摸后浏览器不会再补发合成鼠标事件（不会一次点击算两次）；
   .keybtn 为 touch-action:pan-y，手指一滑动浏览器就发 pointercancel → 取消按压，滚屏不会误触 */
function bindSimKey(el,btn){
  var t1=0,t2=0,longFired=false,lastUp=0,pending=false,pressed=false,t0=0;
  function fb(){el.classList.add('did');setTimeout(function(){el.classList.remove('did')},600);if(navigator.vibrate)navigator.vibrate(12)}  /* 立即给反馈：高亮 + 触感，不等设备回复 */
  /* 与物理按键（OneButton 默认 clickTicks=500 / pressTicks=800）一致：按住≥800ms=长按（到时即发）；<800ms 松手=单击候选，500ms 内再按一次=双击 */
  function start(e){if(e.pointerType==='mouse'&&e.button!==0)return;pressed=true;longFired=false;t0=Date.now();el.classList.add('down');fb();t1=setTimeout(function(){if(!pressed)return;longFired=true;el.classList.remove('down');keyApi(btn,'long')},800);}
  function end(){if(!pressed)return;pressed=false;el.classList.remove('down');clearTimeout(t1);if(longFired)return;if(Date.now()-t0<50)return;var now=Date.now();if(pending&&now-lastUp<500){pending=false;clearTimeout(t2);keyApi(btn,'double');}else{pending=true;clearTimeout(t2);t2=setTimeout(function(){if(pending){pending=false;keyApi(btn,'short');}},500);}lastUp=now;}
  function cancel(){pressed=false;clearTimeout(t1);el.classList.remove('down');}  /* 滑动取消：不影响已松手等待判定的单击 */
  el.addEventListener('pointerdown',start);el.addEventListener('pointerup',end);el.addEventListener('pointercancel',cancel);el.addEventListener('pointerleave',cancel);
  el.addEventListener('contextmenu',function(e){e.preventDefault()});  // 长按不弹系统菜单
}
/* ---------- 启动 ---------- */
function start(){tick();setInterval(function(){if(!document.hidden)tick();},500);loadSch();loadBoil();loadLog();loadRadar();startMirror();bindSimKey(wk1,1);bindSimKey(wk2,2);loadCfg();paint(lv);}  // 页面在后台时不轮询，多开网页零开销
/* 登录：回车或点解锁都走这里。失败时给出可见提示（红字 + 输入框抖动），不再只清空输入框 */
function login(){T=(pw.value||'').trim();if(!T){pinMsg.textContent='请输入密码';return}btnLogin.textContent='验证中…';btnLogin.disabled=true;pinMsg.textContent='';api('/state').then(function(r){btnLogin.textContent='解锁';btnLogin.disabled=false;if(r.ok){localStorage.wa_t=T;gate.style.display='none';app.style.display='';start();}else{pw.classList.add('error');setTimeout(function(){pw.classList.remove('error')},400);pw.value='';pinMsg.textContent='密码错误';}}).catch(function(){btnLogin.textContent='解锁';btnLogin.disabled=false;pinMsg.textContent='连不上设备，请检查 WiFi'});}
if(T){api('/state').then(function(r){if(r.ok){gate.style.display='none';app.style.display='';start();}}).catch(function(){});}
try{if(localStorage.wa_th==='d'){document.body.classList.add('dark')}}catch(e){}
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
  // 运行阶段（供网页吸顶条）：press=按压/甩，water=放水倒计时，boil=烧水监控（jiui2）；空闲为空串
  const char *phase = ""; int remain = -1, over = 0;
  if (jxre_ticker.active() || drop_ticker.active()) {
    phase = "press";
  } else if (jiui_ticker.active() && safety_ticker.active()) {
    phase = "water"; remain = jishi;
  } else if (jiui_ticker.active()) {
    phase = "boil"; uint16_t avg = log_boil_estimate(uvww_s);
    if (avg > 0 && jishi < avg) remain = avg - jishi; else { remain = jishi; over = (avg > 0); }
  }
  char buf[328];
  snprintf(buf, sizeof(buf),
           "{\"heat\":%d,\"kettle\":%d,\"yzuv\":%d,\"servo\":%d,\"voice_muted\":%d,\"beep_muted\":%d,"
           "\"phase\":\"%s\",\"op\":\"%s\",\"lv\":%d,\"remain\":%d,\"over\":%d,\"fault\":%d,\"fseq\":%d,\"heap\":%d,\"boiled\":%d,\"rd\":%d,\"re\":%d,\"up\":%lu,\"ver\":\"%s\"}",
           heat, kettle, yzuv, servo_now, voice_muted ? 1 : 0, beep_muted ? 1 : 0,
           phase, cur_op.c_str(), cur_op_level, remain, over, fault, fault_seq, (int)ESP.getFreeHeap(), boiled ? 1 : 0, radar_raw, radar_edges, (unsigned long)(millis() / 1000UL), FW_VERSION);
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
  String s = "{\"up\":" + String(up) +
             ",\"down\":" + String(down) +
             ",\"downmax\":" + String(down_max) +
             ",\"maxwater\":" + String(uvww_max) +
             ",\"low\":" + String(uvww_didh) +
             ",\"high\":" + String(uvww_gcdh) +
             ",\"default\":" + String(default_level) +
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
  web_server.on("/radar", handleRadar);
  web_server.on("/clearradar", handleClearRadar);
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
