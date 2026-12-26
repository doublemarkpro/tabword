(() => {
'use strict';
const $ = s => document.querySelector(s);
const status = $('output');
function failed(e) {
  status.hidden=false;
  status.textContent='预览加载失败。请使用新版 Chrome、Edge 或 Safari 打开。';
  console.error(e);
}
try {
const canvas=$('canvas'), ctx=canvas.getContext('2d',{alpha:false});
const [W,H]=[canvas.width,canvas.height];
const image=ctx.createImageData(W,H);
const out=new Uint32Array(image.data.buffer), rgb=new Uint32Array(65536);
for(let v=0;v<65536;v++) rgb[v]=0xff000000|(Math.round((v&31)*255/31)<<16)|
  (Math.round((v>>5&63)*255/63)<<8)|Math.round((v>>11)*255/31);
function bytes(text) {
  const raw=atob(text), data=new Uint8Array(raw.length);
  for(let i=0;i<raw.length;i++) data[i]=raw.charCodeAt(i);
  return data;
}
const wasm=new WebAssembly.Module(bytes('@@WASM@@'));
const api=new WebAssembly.Instance(wasm,{env:{photo,save,play,backup,saveOrientation}}).exports;
api.construct();
const heap=api.memory.buffer;
const book=loadBook();
function loadBook() {
  let offset=0;
  for(const data of ['@@BOOK@@']){
    offset=(offset+3)&~3;
    const chunk=bytes(data);
    new Uint8Array(heap,api.book()+offset,chunk.length).set(chunk);
    offset+=chunk.length;
  }
  if(!api.scan())throw Error('Invalid Tabword sample');
  return new Uint8Array(heap,api.book(),offset);
}
const frame=new Uint16Array(heap,api.frame(),W*H);
const ids=['3a','3b','4a','4b'];
const prefix='tabword-samples-'+api.version();
// Include the word order of every volume in its key, even the first one.
const keys=[0,1,2].flatMap(profile=>ids.map((id,i)=>
  prefix+'-'+id+'-'+(api.layout(i)>>>0).toString(16)+(profile?'-pupil-'+(profile+1):'')));
const progress=keys.map((_,i)=>new Uint8Array(heap,api.progress(i),api.progressSize()));
const stats=keys.map((_,i)=>new Uint8Array(heap,api.stats(i),api.statsSize()));
function unpack(i,p,h) {
  const record=bytes(p), history=h&&bytes(h);
  if(record.length!==progress[i].length || (history && history.length!==stats[i].length)) throw Error('Record size');
  progress[i].set(record);
  if(history)stats[i].set(history);
}
function restore(i,key){
  const data=localStorage.getItem(key);
  if(!data)return false;
  const [p,h]=JSON.parse(data);
  unpack(i,p,h);
  return true;
}
function backup(i,recover){
  const key=keys[i]+'-manual';
  try {
    if(recover)return +restore(i,key);
    localStorage.setItem(key,JSON.stringify([progress[i],stats[i]].map(a=>btoa(String.fromCharCode(...a)))));
    return 1;
  } catch {return 0;}
}
// Shared across pupils. The active orientation stays fixed until reload.
const orientationKey=prefix+'-orientation';
function saveOrientation(inverted) {
  try {
    const value=inverted?'180':'0';
    localStorage.setItem(orientationKey,value);
    return +(localStorage.getItem(orientationKey)===value);
  } catch {return 0;}
}
let storage=true,current=0,settings=0,pupil=0,rotated=false;
try {
  rotated=localStorage.getItem(orientationKey)==='180';
  current=Number(localStorage.getItem(prefix+'-current'));
  settings=Number(localStorage.getItem(prefix+'-settings'));
  pupil=Number(localStorage.getItem(prefix+'-pupil'));
  for(const [i,key] of keys.entries()){
    const data=localStorage.getItem(key);
    try {
      if(data)unpack(i,data,localStorage.getItem(key+'-stats'));
      else restore(i,key+'-previous');
    } catch {
      try {restore(i,key+'-previous');} catch {console.warn('Invalid saved record',ids[i%4]);}
    }
  }
} catch { storage=false; }
function save(i,common,onlyRecord) {
  // Clearing progress and undoing it must keep the per-word history and
  // the lesson cursors together, even when localStorage rejects a write.
  const rollback=[];
  try {
    const key=keys[i],old=localStorage.getItem(key),history=localStorage.getItem(key+'-stats');
    const p=btoa(String.fromCharCode(...progress[i])),h=btoa(String.fromCharCode(...stats[i]));
    const write=(k,value)=>{
      const was=onlyRecord?localStorage.getItem(k):null;
      localStorage.setItem(k,value);
      if(onlyRecord){
        rollback.push([k,was]);
        if(localStorage.getItem(k)!==value)throw Error('Incomplete record');
      }
    };
    if(old && (old!==p || history!==h))write(key+'-previous',JSON.stringify([old,history]));
    write(key,p);write(key+'-stats',h);
    if(!onlyRecord){
      localStorage.setItem(prefix+'-current',String(i%ids.length));
      localStorage.setItem(prefix+'-pupil',String(Math.floor(i/ids.length)));
      if(common)localStorage.setItem(prefix+'-settings',String(common));
    }
    storage=true;
  }
  catch {
    for(const [k,was] of rollback.reverse()){
      try {
        if(was===null)localStorage.removeItem(k);
        else localStorage.setItem(k,was);
      } catch { /* Storage permissions can change during a write. */ }
    }
    storage=false;
  }
  return +storage;
}
function day() {
  const now=new Date();
  return 1+Math.floor((Date.UTC(now.getFullYear(),now.getMonth(),now.getDate())-Date.UTC(2000,0,1))/86400000);
}

const Audio=window.AudioContext||window.webkitAudioContext;
let audio, voice;
function unlock() {
  if(!Audio) return;
  if(!audio) audio=new Audio();
  if(audio.state!=='running') audio.resume().catch(console.warn);
}
function play(ptr,n,volume,rate) {
  if(voice) {voice.stop();voice=null;}
  if(!audio||!n) return;
  const pcm=new Int16Array(heap,ptr,n);
  const track=audio.createBuffer(1,n,16000), channel=track.getChannelData(0);
  for(let i=0;i<n;i++) channel[i]=pcm[i]/32768;
  const gain=audio.createGain();
  gain.gain.value=volume/200;
  voice=audio.createBufferSource();
  voice.buffer=track;
  voice.playbackRate.value=rate/16000;
  voice.connect(gain).connect(audio.destination);
  voice.start();
}

// Decode the JPEG asynchronously, then ask the UI to draw again so its
// foreground text and rounded masks are composited after the RGB565 blit.
const cache=new Map(), tmp=document.createElement('canvas');
const scratch=tmp.getContext('2d',{willReadFrequently:true});
let pending=[], busy=false;
async function decode(name,offset,size,w,h) {
  const url=URL.createObjectURL(new Blob([book.subarray(offset,offset+size)],{type:'image/jpeg'}));
  try {
    const jpg=new Image();
    jpg.src=url;
    await jpg.decode();
    tmp.width=w;tmp.height=h;
    scratch.drawImage(jpg,0,0,w,h);
    const data=scratch.getImageData(0,0,w,h).data, raster=new Uint16Array(w*h);
    for(let i=0,j=0;i<raster.length;i++,j+=4)
      raster[i]=(data[j]>>3<<11)|(data[j+1]>>2<<5)|(data[j+2]>>3);
    cache.set(name,raster);
    if(cache.size>16) cache.delete(cache.keys().next().value);
  } finally {URL.revokeObjectURL(url);}
}
function photo(offset,size,x,y,w,h) {
  const name=[offset,w,h].join('-'), raster=cache.get(name);
  if(!raster) {pending.push(decode(name,offset,size,w,h));return;}
  cache.delete(name);cache.set(name,raster);
  for(let row=0;row<h;row++) frame.set(raster.subarray(row*w,row*w+w),(y+row)*W+x);
}
const instructions=[
  '按 B 切换教材 · C 学习中心 · Enter 开始学习 · 首次操作后启用声音',
  '',
  '点击调节设置 · Esc 返回',
  '点击词卡查看详情 · 可添加、移除生词 · Esc 返回',
  '按 A–D 或 1–4 选择 · 空格重听 · Esc 返回',
  '空格重听单词 · 点击「听例句」听整句 · Esc 返回',
  '输入字母 · 退格删除 · Enter 确认 · 空格重听 · Esc 返回',
  '点击屏幕继续 · Esc 返回',
  '按 1–4 切换教材 · 四册已内嵌，无需 SD 卡 · Esc 返回',
  '按数字键选单元 · 点击词卡加入或移出生词本 · Enter 完成',
  '点击选择学习活动 · Esc 返回首页',
  '点击加减号调整今日目标 · Esc 返回',
  '点击错词查看详情 · Esc 返回',
  '点击切换学习报告 · Esc 返回',
  '档案和备份保存在当前浏览器 · Esc 返回',
  '选择单元和听写方式 · Enter 开始 · Esc 返回',
  '点击单词听发音 · 连读可按顺序播放 · Esc 返回',
  '选择范围后按 Enter 开始考试 · Esc 返回',
  '点击选项或输入字母 · Enter 确认 · Esc 退出',
  '点击查看结果或重新练习 · Esc 返回',
  '空格播放示范 · 录音和对比请使用 Tab5 实机 · Esc 返回',
  '家长热点和网络同步请使用 Tab5 实机 · Esc 返回',
  '点击进入游戏 · Esc 返回学习中心',
  '按 1–5 进入游戏 · Esc 返回学习中心',
  '点击作答 · 空格重听 · Enter 继续 · Esc 返回游戏列表',
  '四册样例已内嵌 · 点击重新读卡以校验',
  '今天的学习已结束',
  '长按解锁按钮 1.5 秒 · 提前松开或移开可取消 · 10 秒无操作自动灭屏',
  '仅管理当前学员的本册进度 · 清除后可在结果页撤销 · Esc 返回',
  '选择屏幕方向后刷新页面生效 · Esc 返回学习设置'
];
function paint(){
  // Rotate the final RGB565 image so exported canvas PNGs match the screen.
  if(rotated){
    for(let i=0,j=frame.length-1;i<frame.length;i++,j--)out[i]=rgb[frame[j]];
  }else{
    for(let i=0;i<frame.length;i++)out[i]=rgb[frame[i]];
  }
  ctx.putImageData(image,0,0);
}
function guidance(){
  if(api.panelOff())return '已锁屏 · 轻触屏幕唤醒，松开后再长按解锁';
  return instructions[api.page()]||'按 1–'+api.lessons()+' 选单元 · B 切换教材 · Esc 返回';
}
async function draw(recheck=false) {
  if(busy) return;
  busy=true;
  canvas.setAttribute('aria-busy','true');
  try {
    if(recheck){
      const count=ids.length+1;
      for(let n=0;n<=count;n++){
        if(n && !api.scanPart(n-1))throw Error('Invalid embedded material: '+(ids[n-2]||'ui'));
        const percent=Math.floor(100*n/count);
        api.checkMeter(percent);paint();
        canvas.dataset.checking=String(percent);
        $('footer span').textContent='正在检查教材 · '+percent+'%';
        await new Promise(resolve=>requestAnimationFrame(resolve));
      }
    }
    while(true) {
      pending=[];api.render();
      if(!pending.length) break;
      await Promise.all(pending);
    }
    paint();
    canvas.style.filter='brightness('+(0.5+api.light()/320)+')';
    document.documentElement.dataset.theme=api.darkMode()?'dark':'light';
    canvas.dataset.page=api.page();
    canvas.dataset.book=ids[api.volume()];
    canvas.dataset.panel=api.panelOff()?'off':'on';
    canvas.dataset.orientation=rotated?'180':'0';
    canvas.dataset.profile=api.profile()+1;
    $('footer span').textContent=(recheck?'四册样例已重新校验 · ':'')+guidance();
    status.hidden=true;
  } catch(e) {failed(e);}
  finally {busy=false;delete canvas.dataset.checking;canvas.removeAttribute('aria-busy');}
}
function xy(e) {
  const r=canvas.getBoundingClientRect();
  const x=Math.floor((e.clientX-r.left)*W/r.width);
  const y=Math.floor((e.clientY-r.top)*H/r.height);
  return rotated?[W-1-x,H-1-y]:[x,y];
}
function input(action,...args) {
  if(busy || api.page()===27) return;
  try {unlock();} catch(e) {console.warn(e);}
  api.setDay(day());
  const result=action(...args);
  if(result){
    draw(result===2);
    if(result===3){
      $('#hardware p').textContent=api.page()===20?'跟读录音和对比需要 Tab5 实机。预览中可以切换单词、例句并播放示范。':'开启家长热点及网络同步需要 Tab5 实机。离线预览只使用内嵌教材。';
      $('#hardware').showModal();
    }
  }
}
canvas.addEventListener('pointermove',e=>canvas.style.cursor=api.panelOff()||api.hit(...xy(e))?'pointer':'default');
const fingers=new Map();
let blockClick=false;
function hold(fresh=false){
  if(api.page()!==27||busy)return;
  const [id,[x,y]]=fingers.entries().next().value||[-1,[-1,-1]];
  if(api.hold(Math.floor(performance.now()),fingers.size,id,+fresh,x,y))draw();
}
canvas.addEventListener('pointerdown',e=>{
  if(api.page()!==27){blockClick=fingers.size>0;return}
  blockClick=true;
  canvas.setPointerCapture(e.pointerId);
  fingers.set(e.pointerId,xy(e));hold(true);
});
canvas.addEventListener('pointermove',e=>{
  if(fingers.has(e.pointerId)){fingers.set(e.pointerId,xy(e));hold()}
});
for(const event of ['pointerup','pointercancel','lostpointercapture']){
  canvas.addEventListener(event,e=>{if(fingers.delete(e.pointerId))hold()});
}
window.addEventListener('blur',()=>{fingers.clear();hold()});
setInterval(()=>{if(api.page()===27 && (fingers.size || !api.panelOff()))hold()},32);
canvas.addEventListener('click',e=>{
  canvas.focus({preventScroll:true});
  if(!blockClick && api.page()!==27)input(api.touch,...xy(e));
});
document.addEventListener('keydown',e=>{
  if($('dialog[open]')||e.altKey||e.ctrlKey||e.metaKey||e.target.tagName==='BUTTON'||e.isComposing) return;
  const k=e.key.toLowerCase();
  const code=/^[a-z1-8]$/.test(k)?k.charCodeAt(0):({backspace:8,enter:13,escape:27,' ':32})[k];
  if(!code||(code===27&&document.fullscreenElement)) return;
  e.preventDefault();
  if(!e.repeat||code===8) input(api.key,code);
});
$('#more').onclick=()=>{
  $('#storage').textContent=storage?'每册的学习进度、生词和复习记录分别保存在当前浏览器，与实体设备分开。移动文件、清除浏览器数据或使用隐私模式可能导致进度丢失。':'浏览器禁止本地存储，本次进度只在当前页面有效。';
  $('dialog').showModal();
};
$('dialog').onclose=()=>canvas.focus({preventScroll:true});
$('#full').hidden=!document.fullscreenEnabled;
$('#full').onclick=()=>{$('section').requestFullscreen().catch(console.warn);canvas.focus({preventScroll:true});};
api.init((Math.random()*0xffffffff)|1,day(),+storage,+!!Audio,current,settings,pupil,+rotated);
draw();
setInterval(()=>{
  if(busy || document.hidden || $('dialog[open]'))return;
  api.setDay(day());
  if(api.tick(Math.floor(performance.now())))draw();
},80);
window.addEventListener('pagehide',()=>api.flush());
} catch(e) {failed(e);}
})();
