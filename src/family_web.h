#pragma once
// Embedded document. No CDN, cookies or persistent browser storage.
const char FamilyHTML[]=R"ISLE(<!doctype html><html lang="zh-CN"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>词屿 · 家长中心</title>
<style>
*{box-sizing:border-box} [hidden]{display:none!important}
:root{--ink:#162f3b;--sea:#07695f;--sub:#506b73;--edge:#dbe6e1;--mint:#e3f4ec}
body{margin:auto;padding:18px 15px 32px;max-width:680px;background:#f6f7f1;color:var(--ink);font:16px/1.52 -apple-system,BlinkMacSystemFont,"PingFang SC","Microsoft YaHei",sans-serif;font-variant-numeric:tabular-nums}
h1,h2,h3,p{margin:0}h1{font-size:22px;letter-spacing:-.5px}h2{font-size:19px}h3{font-size:17px}p,small,footer{font-size:14px;color:var(--sub)}p{margin:7px 0}
header,.row,nav,label{display:flex;justify-content:space-between;align-items:center;gap:8px}
header{margin-bottom:12px}header span,.tag{color:var(--sea);background:var(--mint);font-size:13px;font-weight:600;padding:5px 11px;border-radius:18px}
section{background:white;padding:17px;border-radius:21px;border:1px solid var(--edge);margin:13px 0;box-shadow:0 3px 6px #17383005}
button,input,select{font:inherit;font-size:16px;color:inherit;max-width:100%;padding:10px 13px;min-height:45px;border:1px solid var(--edge);background:white;border-radius:13px}
input,select,.wide{width:100%;margin-top:12px}button{cursor:pointer;color:var(--sea);font-weight:600}
button:disabled{opacity:.5}button:active{filter:brightness(.92)}button:focus-visible{outline:3px solid #ecb75d}
.wide{border:0;background:var(--sea);color:white}button.flat{border:0;padding:6px;background:transparent;font-size:14px}
nav{border-radius:16px;background:#e3ece6;padding:4px;gap:2px}
nav button{flex:1;padding:7px 3px;font-size:15px;background:none;border:0;color:#48615f}
nav button[aria-pressed=true]{background:white;color:var(--sea);box-shadow:0 2px 4px #07544916}
#code{text-align:center;letter-spacing:5px;font-size:24px}#code::placeholder{font-size:15px;letter-spacing:0}
#pair{margin-top:40px;padding:26px 20px}
#who{font-size:16px}.hero{background:linear-gradient(125deg,#085c59,#10796d);color:white;border:none;padding:20px}
.hero h2{font-size:26px;margin-top:7px}.hero p,.hero small{color:#d9f4ed}.hero b{color:#ffe6aa;font-size:14px}
.hero hr{border:0;border-top:1px solid #ffffff40;margin:16px 0}
#progress,#grid,#totals{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:10px;margin-top:12px}
#progress{gap:16px 20px}#progress b{font-size:15px;color:var(--sea)}
.track{height:8px;border-radius:9px;background:#e4efe9;overflow:hidden;margin-top:7px}
.track i{display:block;height:100%;border-radius:9px;background:#139982}
#totals{grid-template-columns:repeat(3,1fr);gap:6px}
#grid div,#totals div{padding:12px 9px;background:#eff6f1;border-radius:13px;font-size:13px;color:var(--sub)}
strong{display:block;color:var(--sea);font-size:21px}
article{padding:14px 0;border-bottom:1px solid var(--edge);overflow-wrap:anywhere}
article b{font:bold 22px Georgia,serif;color:var(--ink)}
article p{margin:4px 0}article .tag{flex-shrink:0}
.miss{padding:8px 12px;color:#96411c;background:#fff1df;border-radius:10px;font-size:14px;margin:7px 0}
#pager{margin-top:14px}
#trend{display:flex;gap:5px;margin:20px 0 10px;justify-content:space-evenly}
#trend div{flex:1;display:flex;flex-direction:column;align-items:center;font-size:12px;color:var(--sub)}
#trend span{display:flex;align-items:end;height:86px;width:65%;margin:5px 0;background:#edf6ef;border-radius:7px}
#trend i{width:100%;background:#71bfa8;border-radius:7px}#trend div:last-child i{background:var(--sea)}
table{width:100%;border-collapse:collapse}td,th{border-bottom:1px solid var(--edge);padding:8px 0;text-align:right;font-size:13px}
td:first-child,th:first-child{text-align:left;color:var(--sea)}
label{margin-top:10px}label select{width:50%;margin:0}
#msg{position:sticky;bottom:10px;padding:12px 17px;border-radius:15px;background:var(--ink);color:white}#msg:empty{display:none}
footer{text-align:center;padding-top:10px}#lock{background:transparent;width:100%;margin-top:10px}
@media(max-width:360px){body{padding:14px 10px}section{padding:13px}h1{font-size:19px}#progress{gap:14px 10px}#progress b{font-size:13px}}
@page{size:A4 portrait;margin:11mm}
@media print{
body{padding:0;max-width:none;background:white;line-height:1.3}
nav,button,#msg,footer,#remaining{display:none!important}
section{break-inside:avoid;box-shadow:none;padding:14px;margin:12px 0}
#grid{grid-template-columns:repeat(4,1fr)}#totals{grid-template-columns:repeat(6,1fr)}
#grid div,#totals div{padding:8px}#grid strong,#totals strong{font-size:19px}
#trend{margin:10px 0}#trend span{height:78px}td,th{padding:6px 0}
*{-webkit-print-color-adjust:exact;print-color-adjust:exact}
}
</style>
<header><h1>词屿 · 家长中心</h1><span>本机直连</span></header>
<section id="pair"><h2>查看孩子的学习情况</h2><p>保持单词机的家长中心页面打开，输入屏幕上的 8 位配对码。</p>
<input id="code" type="password" inputmode="numeric" maxlength="8" placeholder="8 位配对码" aria-label="8 位配对码" autocomplete="off">
<button id="login" class="wide">连接并查看报告</button>
<p>热点最多开放 10 分钟。配对失败 5 次后需在单词机上重新开启。</p></section>
<main id="panel" hidden>
<div class="row"><b id="who"></b><button id="refresh" class="flat">刷新报告</button></div>
<nav aria-label="家长中心"><button id="tab0">今天</button><button id="tab1">周报</button><button id="tab2">计划</button><button id="tab3">设备</button></nav>
<div id="page0">
<section class="hero"><div class="row"><small id="date"></small><b id="streak"></b></div>
<h2 id="next"></h2><p id="tip"></p><hr><div class="row"><small>今天已学 · 本学员全部教材</small><b id="usage"></b></div></section>
<section><div class="row"><h2>本册今日目标</h2><button id="edit" class="flat">调整计划</button></div><div id="progress"></div></section>
<section><div class="row"><h2>需要巩固的词</h2><span id="count" class="tag"></span></div>
<p id="guide"></p><div id="words"></div>
<div id="pager" class="row" hidden><button id="prev">上一页</button><small id="range"></small><button id="more">下一页</button></div></section>
</div>
<div id="page1" hidden>
<section><div class="row"><h2>最近七天</h2><button id="print" class="flat">打印周报</button></div>
<p id="dates"></p><div id="totals"></div>
<h3 style="margin-top:20px">每天答题数</h3><div id="trend"></div>
<table><thead><tr><th>日期</th><th>新学</th><th>听写</th><th>复习</th><th>纠正</th><th>分钟</th><th>正确率</th></tr></thead><tbody id="days"></tbody></table>
<p>听写可能同时算作新学或复习。正确率仅统计独立答对的题目。</p></section>
<section><h2>本册学习概况</h2><div id="grid"></div></section></div>
<div id="page2" hidden>
<section><h2>本册每日目标</h2><p>新学词数最多为本册总词数，最高 20 词。听写、复习和纠错可单独关闭。</p>
<label>新学词数<select id="goal0"></select></label><label>听写次数<select id="goal1"></select></label>
<label>复习次数<select id="goal2"></select></label><label>纠正词数<select id="goal3"></select></label>
<button id="goals" class="wide">保存本册目标</button></section>
<section><h2>每天学习时长</h2><p>限时用于培养学习习惯，不另设家长口令。从本版本开始计时，同一学员跨册累计。修改限额不会重置今天已用时间。设备日期无效时，请先在设备页校时。</p>
<label>每日限时<select id="minutes"></select></label><button id="limit" class="wide">保存每日限时</button></section></div>
<div id="page3" hidden>
<section><h2>设备时间</h2><p>请先确认手机日期和时间正确，再同步到单词机。</p><button id="time" class="wide">同步手机时间</button></section>
<section><h2>更新教材或固件</h2><p>使用本机配套的 .wib 教材包或签名的 .wiu 固件。更新时请保持供电和本页连接。</p>
<select id="kind" aria-label="安装位置"><option value="0">动物朋友</option><option value="1">美味餐桌</option><option value="2">城市出行</option><option value="3">校园生活</option><option value="ota">固件升级</option></select>
<input type="file" id="file" accept=".wiu,.wib" aria-label="更新文件"><button id="send" class="wide">验证并安装</button></section></div>
<footer><div id="remaining"></div><button id="lock">清除本页信息并退出配对</button><p>离开单词机上的家长中心页面即可关闭热点。</p></footer>
</main><div id="msg" role="status"></div>
<script>
const el=id=>document.getElementById(id),msg=t=>el('msg').textContent=t;
const set=(id,v)=>el(id).textContent=v;
function node(tag,t='',cls=''){const d=document.createElement(tag);d.textContent=t;d.className=cls;return d}
function append(p,...items){for(const d of items)p.append(d)}
const percent=(a,n)=>n?Math.round(100*a/n)+'%':'暂无';
const date=(n,year=false)=>{if(!n)return '今天';const d=new Date(Date.UTC(2000,0,n));return (year?d.getUTCFullYear()+'/':'')+(d.getUTCMonth()+1)+'/'+d.getUTCDate()};
let pin='',expiry=0,session=0,deadline=0,page=0,total=0,offset=0,busy=false;
function nav(i){
 page=i;
 for(let j=0;j<4;j++){el('page'+j).hidden=j!==i;el('tab'+j).setAttribute('aria-pressed',String(i===j))}
 msg('');
}
function controls(){
 for(const b of document.querySelectorAll('button,input,select'))if(b.id!=='lock')b.disabled=busy;
 el('prev').disabled=busy||!offset;el('more').disabled=busy||offset+5>=total;
}
function lock(reason=''){
 ++session;clearTimeout(expiry);pin='';deadline=offset=total=0;busy=false;el('panel').hidden=true;el('pair').hidden=false;
 for(const id of 'who remaining progress count guide words range date streak next tip usage dates totals trend days grid'.split(' '))set(id,'');
 for(const id of 'code file goal0 goal1 goal2 goal3 minutes'.split(' '))el(id).value='';
 el('kind').value='0';el('pager').hidden=true;nav(0);controls();msg(reason);
}
window.addEventListener('pagehide',()=>lock());
el('lock').onclick=()=>lock('本页信息已清除。请在单词机上关闭热点。');
for(let i=0;i<4;i++)el('tab'+i).onclick=()=>nav(i);
el('edit').onclick=()=>nav(2);el('print').onclick=()=>window.print();
for(const id of ['goal1','goal2','goal3','minutes']){
 const m=id==='minutes';
 for(let n=0;n<=(m?120:20);n+=5){
  const option=node('option',n?n+(m?' 分钟':''):m?'不限时':'不设目标');option.value=String(n);el(id).append(option)
 }
}
async function call(url,method='POST',more={},body=null){
 const token=session;
 if(!pin||deadline&&deadline<=Date.now()){lock('配对已结束。');throw Error('配对已结束。')}
 const r=await fetch(url,{method,credentials:'omit',cache:'no-store',headers:{'X-Pair':pin,...more},body});
 const t=await r.text();
 if(token!==session)throw Error('配对已结束。');
 if(r.status===403)lock(t||'请重新配对。');
 if(!r.ok)throw Error(t||'请求失败');return t;
}
function click(id,fn){el(id).onclick=async()=>{
 if(busy)return;const token=session;busy=true;controls();msg('');
 try{await fn()}catch(e){if(token===session)msg(e.name==='TypeError'?'请检查热点连接和剩余时间。':e.message)}
 finally{if(token===session){busy=false;controls()}}
}}
function metrics(id,rows){
 set(id,'');
 for(const [name,n] of rows){const d=node('div',name);d.append(node('strong',n));el(id).append(d)}
}
function remaining(){
 if(!deadline)return;
 const sec=Math.ceil((deadline-Date.now())/1000);
 if(sec<=0){lock('本次配对已结束。');return}
 set('remaining','热点剩余 '+Math.floor(sec/60)+' 分 '+sec%60+' 秒');
}
if(typeof setInterval==='function')setInterval(remaining,1000);
async function mistakes(start){
 const [count,at,rows]=JSON.parse(await call('/mistakes','POST',{'X-Offset':String(start)}));
 total=count;offset=at;set('words','');set('count',count+' 词');
 set('guide',count?'按历史错误次数排列。连续独立答对 3 次可移出。':'目前没有需要巩固的词。');
 for(const [,word,zh,unit,n,meaning,spell,last,clean] of rows){
  const item=node('article'),head=node('div','','row');
  append(head,node('b',word),node('span',n?'错 '+n+' 次':'需巩固','tag'));
  append(item,head,node('p',unit+' · '+zh));
  if(last)item.append(node('div','曾拼作　'+last,'miss'));
  item.append(node('small','词义错 '+meaning+' 次　拼写错 '+spell+' 次　连续答对 '+clean+'/3'));
  el('words').append(item);
 }
 set('range',(at+1)+'–'+(at+rows.length)+' / '+count);el('pager').hidden=count<=5;
}
click('prev',()=>mistakes(Math.max(0,offset-5)));click('more',()=>mistakes(offset+5));
function week(a){
 const days=a[21],sum=k=>days.reduce((b,r)=>b+(r[k]||0),0),max=Math.max(1,...days.map(d=>d[5]));
 set('dates',a[28]===0?'请在设备页同步日期。':days.length?date(days[days.length-1][0],true)+' – '+date(days[0][0],true):'暂无记录');
 metrics('totals',[['新学词数',sum(1)],['答题次数',sum(5)],['独立正确率',percent(sum(4),sum(5))],['听写次数',sum(2)],['纠正词数',sum(7)],['学习分钟',Math.floor(sum(6)/60)]]);
 set('days','');set('trend','');
 for(const [d,f,s,r,ok,n,secs=0,fixed=0] of days){
  const tr=node('tr');
  for(const v of [date(d),f,s,r,fixed,secs>0&&secs<60?'<1':Math.floor(secs/60),percent(ok,n)])tr.append(node('td',v));
  tr.title='学习 '+Math.floor(secs/60)+' 分钟，纠正 '+fixed+' 词';
  el('days').append(tr);
 }
 for(const [d,,,,,n] of days.slice().reverse()){
  const col=node('div'),rail=node('span'),bar=node('i');
  bar.style.height=(100*n/max)+'%';rail.append(bar);
  append(col,node('b',n),rail,node('small',d===days[0][0]?'今天':date(d)));el('trend').append(col)
 }
 metrics('grid',[['今日新学',a[2]+' / '+a[3]],['今日听写',a[19]?a[4]+' / '+a[19]:a[4]],['今日复习',a[20]?a[5]+' / '+a[20]:a[5]],['到期待复习',a[6]],
 ['已掌握',a[7]+' / '+a[8]],['独立正确率',percent(a[9],a[10])],['拼写正确率',percent(a[11],a[12])],['考试最佳',a[25]===0?'暂无':a[13]+' 分'],
 ['累计学习',Math.floor(a[14]/60)+' 分钟'],['学习天数',a[15]+' 天'],['连续学习',a[16]+' 天'],['星星',a[17]]]);
}
async function report(){
 const a=JSON.parse(await call('/report'));
 clearTimeout(expiry);deadline=Date.now()+a[18];expiry=setTimeout(()=>lock('本次配对已结束。'),a[18]);
 el('pair').hidden=true;el('panel').hidden=false;el('code').value='';
 set('who','学员 '+a[0]+' · '+el('kind').options[a[1]].text);
 const valid=a[28]!==0,used=a[26]||0,limit=a[27]||0;
 total=a[22]||0;offset=0;
 set('date',valid?date(a[29]||a[21][0]?.[0],true):'日期待同步');
 set('streak','连续学习 '+a[16]+' 天');
 const next=!valid?['先校准设备时间','打开设备页，使用手机时间校准单词机。']:
 limit&&used>=limit*60?['今天先休息一下','已达到本学员的每日学习时长。']:
 total?['先巩固 '+Math.min(5,total)+' 个词','打开单词机的错词本，先练下面这些词。']:
 a[6]?['复习 '+a[6]+' 个到期词','先回想词义，再听发音核对。']:
 a[2]<a[3]?['再学 '+(a[3]-a[2])+' 个新词','从单词机首页继续上次的单元。']:
 a[4]<a[19]?['再听写 '+(a[19]-a[4])+' 次','选几个刚学过的词，试着独立拼写。']:
 ['今天的新词目标已完成','让孩子选一个喜欢的词，说说它的意思。'];
 set('next',next[0]);set('tip',next[1]);
 set('usage',valid?Math.floor(used/60)+' 分 '+used%60+' 秒'+(limit?' / '+limit+' 分':''):'待校时');
 set('progress','');
 set('goal0','');
 const cap=Math.min(a[8],20);
 for(let n=0;n<cap;){
  n=Math.min(n+5,cap);
  const option=node('option',String(n));option.value=String(n);el('goal0').append(option)
 }
 const aims=[a[3],a[19],a[20],a[24]||0];
 for(const [k,v] of [a[2],a[4],a[5],a[23]||0].entries()){
  const box=node('div'),top=node('div','','row'),rail=node('div','','track'),fill=node('i');
  append(top,node('small',['新学','听写','复习','纠正'][k]),node('b',aims[k]?v+' / '+aims[k]:v+''));
  fill.style.width=(aims[k]?Math.min(100,100*v/aims[k]):0)+'%';rail.append(fill);
  append(box,top,rail);el('progress').append(box);el('goal'+k).value=String(aims[k])
 }
 el('minutes').value=String(limit);el('minutes').dataset.valid=valid?'1':'0';
 week(a);remaining();
 set('words','');set('count',total+' 词');el('pager').hidden=true;
 set('guide',total?'正在读取词卡…':'目前没有需要巩固的词。');
 if(total)try{await mistakes(0)}catch(e){if(pin)set('guide','读取失败，请刷新报告。');else throw e}
}
click('login',async()=>{
 const code=el('code').value;if(!/^\d{8}$/.test(code))throw Error('请输入 8 位配对码');
 pin=code;nav(0);await report();
});
el('code').onkeydown=e=>{if(e.key==='Enter')el('login').click()};
click('refresh',report);
async function save(url,headers){
 const t=await call(url,'POST',headers);
 await report();msg(t);
}
click('time',async()=>{
 const d=new Date(),parts=[d.getFullYear(),d.getMonth()+1,d.getDate(),d.getHours(),d.getMinutes(),d.getSeconds()];
 await save('/clock',{'X-Local':parts.join(',')})
});
click('goals',async()=>save('/goals',{'X-Goals':[0,1,2,3].map(i=>el('goal'+i).value).join(',')}));
click('limit',async()=>{
 if(el('minutes').value!=='0'&&el('minutes').dataset.valid!=='1')throw Error('请先在设备页同步手机时间。');
 await save('/limit',{'X-Minutes':el('minutes').value})
});
click('send',async()=>{
 const f=el('file').files[0],kind=el('kind').value,ota=kind==='ota';
 if(!f || !f.name.toLowerCase().endsWith(ota?'.wiu':'.wib'))throw Error('请检查文件类型和安装位置。');
 if(!f.size || f.size>(ota?0x7e0000+80:12582912))throw Error('文件大小不符合要求。');
 if(!confirm(ota?'确认安装已签名的固件？':'确认覆盖所选教材？'))return;
 const step=262144;
 for(let p=0;p<f.size;p+=step){
  msg(p+step>=f.size?'正在校验并写入，请稍候…':'传输中 '+Math.floor(p/f.size*100)+'%');
  const t=await call('/update','PUT',{'X-Slot':kind,'X-At':String(p),'X-Size':String(f.size),'Content-Type':'application/octet-stream'},f.slice(p,p+step));
  if(p+step>=f.size)msg(t)
 }
});
nav(0);
</script></html>)ISLE";
