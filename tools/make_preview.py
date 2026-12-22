# -*- coding: utf-8 -*-
"""从 web.ino 的 DEBUG_PAGE 直接生成可离线查看的预览页。

用法：  python tools/make_preview.py
输出：  build/preview-live.html   （真实页面 + 假设备数据，浏览器直接打开）

不复制、不改写页面本身：HTML/CSS/JS 全部原样从固件抽取，
只在 </body> 前注入一个 fetch 拦截层，把 /cfg /state /screen /log /radar /boil
等接口换成本地样例数据。因此预览永远等于当前固件的页面。
"""
import datetime
import json
import pathlib
import re
import sys

sys.stdout.reconfigure(encoding='utf-8')
ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC = ROOT / 'web.ino'
OUT = ROOT / 'build' / 'preview-live.html'

WDA = '日一二三四五六'


def extract_page(text):
    m = re.search(r'R"=====\((.*?)\)=====";', text, re.S)
    if not m:
        raise SystemExit('没找到 DEBUG_PAGE 原始字符串（R"=====( ... )=====";）')
    return m.group(1)


def sample_radar(days=7, today=None):
    """造一段像真人的活动记录：早/午/晚/夜四个峰，按 3~5 分钟一个触发点。"""
    today = today or datetime.date.today()
    lines = []
    for off in range(days - 1, -1, -1):
        d = today - datetime.timedelta(days=off)
        head = '[%02d-%02d %s] ' % (d.month, d.day, WDA[d.isoweekday() % 7])
        blocks = [(6 * 60 + 48, 7 * 60 + 28, 4), (11 * 60 + 52, 12 * 60 + 38, 5),
                  (17 * 60 + 32, 19 * 60 + 26, 3), (20 * 60 + 4, 22 * 60 + 41, 4)]
        if d.isoweekday() >= 6:  # 周末白天也在家
            blocks.append((8 * 60 + 40, 10 * 60 + 30, 5))
            blocks.append((14 * 60 + 10, 16 * 60 + 50, 5))
        pts = []
        for start, end, step in blocks:
            t = start
            while t < end:
                pts.append(t)
                t += step + (t * 7 + off * 13) % 3  # 抖一下，别太机械
        pts += [7 * 60 + 55, 18 * 60 + 40, 21 * 60 + 12]  # 几个路过
        for t in sorted(set(pts)):
            lines.append('%s%02d:%02d' % (head, t // 60, t % 60))
    return '\n'.join(lines)


def sample_log(days=7, today=None):
    """使用记录：每天 2~3 次烧水完成（parseBoils 只认“烧水完成”），外加中止/定时等。"""
    today = today or datetime.date.today()
    lines = []
    for off in range(days - 1, -1, -1):
        d = today - datetime.timedelta(days=off)
        head = '[%02d-%02d %s ' % (d.month, d.day, WDA[d.isoweekday() % 7])
        plan = [(7, 6, 4, 279, 297), (12, 34, 8, 232, 250), (20, 41, 4, 288, 306)]
        if d.isoweekday() >= 6:
            plan.append((15, 12, 2, 96, 104))
        for h, mi, lv, boil_s, total_s in plan:
            lines.append('%s%02d:%02d] 接水+加热 %d档 → 烧水完成，烧水%d秒（系数20.0），共%d秒'
                         % (head, h, mi, lv, boil_s, total_s))
        lines.append('%s%02d:%02d] 接水 %d档 → 用户停止，共%d秒' % (head, 9, 12, 4, 3))
        lines.append('%s%02d:%02d] 定时烧水已设置 7:00（每天）' % (head, 7, 30))
    return '\n'.join(reversed(lines))  # 新的在前


MOCK_JS = r'''
<script>
/* ===== 预览用的假设备层（由 tools/make_preview.py 注入，不进入固件） ===== */
(function(){
  try{localStorage.setItem('wa_t','preview')}catch(e){}   /* 预览免登录 */
  var VER = "__VER__";
  var cfg = {up:0,down:115,downmax:160,maxwater:36,low:4,high:8,default:8,
             style:0,pmode:1,sched:420,once:0,night:1,ratio:20.0,bn:12};
  var st = {heat:0,kettle:1,yzuv:2,servo:0,voice_muted:0,beep_muted:0,phase:'',op:'',
            lv:4,remain:-1,over:0,fault:0,fseq:0,heap:36864,boiled:1,rd:0,re:0,
            bn:12,bavg:200,bsrc:1,up:7325,ver:VER};
  var LOG = __LOG__;
  var RADAR = __RADAR__;
  var BOIL = {last:{w:36,t:279,lv:4,m:0},n:12,avg:200,src:1};
  var screen = new Uint8Array(1024);
  function hhmm(sec){var h=Math.floor(sec/3600),m=Math.floor(sec%3600/60);return (h<10?'0':'')+h+':'+(m<10?'0':'')+m}
  var tick=0;
  function stateNow(){
    tick++;
    var s = JSON.parse(JSON.stringify(st));
    s.up = st.up + tick*0.5;
    s.re = st.re + (tick%20===0?1:0);
    s.rd = (tick%20) < 6 ? 1 : 0;   /* 每 10 秒"有人"一下，看得到绿点跳动 */
    return s;
  }
  function drawFakeClock(){   /* 画一个粗略的 21:36 时钟，让 OLED 不是全黑 */
    var F={'2':[7,5,5,5,7],'1':[2,6,2,2,7],'3':[7,1,3,1,7],'6':[7,4,7,1,7],':':[0,1,0,1,0]};
    screen.fill(0);
    var txt='21:36', x=16, y=16, sc=4;
    for(var i=0;i<txt.length;i++){
      var g=F[txt[i]]; if(!g){x+=sc*3;continue}
      /* 每个字形 5x5 的极简点阵：(粗) 只是为了预览好看，不是设备真显存 */
      for(var r=0;r<5;r++){var bits=g[r];for(var c=0;c<3;c++){if(bits&(1<<(2-c))){
        for(var dy=0;dy<sc;dy++)for(var dx=0;dx<sc;dx++){
          var px=x+c*sc+dx, py=y+r*sc+dy;
          if(px<128&&py<64) screen[(py>>3)*128+px] |= (1<<(py&7));
        }}}}
      x+=sc*3+sc;
    }
  }
  var clockDrawn=false;
  function R(body,type){
    return Promise.resolve({
      ok:true,status:200,type:type||'text/plain',
      json:function(){return Promise.resolve(JSON.parse(body))},
      text:function(){return Promise.resolve(body)},
      arrayBuffer:function(){return Promise.resolve((body instanceof Uint8Array? body : new Uint8Array(0)).buffer)}
    });
  }
  window.fetch = function(url){
    var p = String(url).split('?')[0];
    if(p==='/cfg')    return R(JSON.stringify(cfg),'application/json');
    if(p==='/state')  return R(JSON.stringify(stateNow()),'application/json');
    if(p==='/boil')   return R(JSON.stringify(BOIL),'application/json');
    if(p==='/log')    return R(LOG);
    if(p==='/radar')  return R(RADAR);
    if(p==='/radar2') return R('');
    if(p==='/screen'){ if(!clockDrawn){drawFakeClock();clockDrawn=true} return R(screen,'application/octet-stream') }
    if(p==='/clearyzuv'){st.yzuv=0;return R('已清除壶中水状态')}
    if(p==='/clearradar'){RADAR='';return R('雷达记录已清除')}
    if(p==='/clearlog'){LOG='';return R('记录已清除')}
    return R('OK');   /* /set /cmd /stop /night /schedule ... 一律成功 */
  };
  console.log('[preview] 假设备层已接管 fetch；页面版本', VER);
})();
</script>
'''


def main():
    page = extract_page(SRC.read_text(encoding='utf-8'))
    ver_src = (ROOT / 'WaterAdd.ino').read_text(encoding='utf-8')
    ver = re.search(r'#define FW_VERSION\s+"([^"]+)"', ver_src)
    ver = ver.group(1) if ver else '?'
    mock = (MOCK_JS.replace('__VER__', ver)
            .replace('__LOG__', json.dumps(sample_log(), ensure_ascii=False))
            .replace('__RADAR__', json.dumps(sample_radar(), ensure_ascii=False)))
    # 必须注入在页面自己的 <script> 之前：页面的内联脚本一解析就调 /cfg，
    # 晚注入会先走真实网络（404）→ 弹出解锁卡。
    m = re.search(r'<body[^>]*>', page, re.I)
    if m:
        out = page[:m.end()] + mock + page[m.end():]
    else:
        out = mock + page
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(out, encoding='utf-8')
    print('已生成 %s（页面版本 %s，%d 字节）' % (OUT.relative_to(ROOT), ver, len(out.encode('utf-8'))))


if __name__ == '__main__':
    main()