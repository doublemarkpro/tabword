// Exercise the exact embedded phone client with a simulated DOM and HTTP peer.
// No radio, network, filesystem writes, time setting or firmware changes.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const books=['3a','3b','4a','4b'].map(id=>{
  const path=__dirname+'/../books/'+id;
  return {id,meta:JSON.parse(fs.readFileSync(path+'.json','utf8')),bytes:fs.readFileSync(path+'.wib')};
});
const themes=['动物朋友','美味餐桌','城市出行','校园生活'];
assert.deepEqual(books.map(b=>b.meta.title),themes);
const text = fs.readFileSync(__dirname+'/../src/family_web.h','utf8');
const script = text.match(/<script>([\s\S]*?)<\/script>/)[1];
function element(){
  return {children:[],value:'',style:{},dataset:{},setAttribute(k,v){this[k]=v},append(child){this.children.push(child)},
          set textContent(s){this.s=s;this.children=[]},get textContent(){return this.s}};
}
const fields = Object.fromEntries([...text.matchAll(/ id="(\w+)"/g)].map(m=>[m[1],element()]));
fields.kind.options = [...text.matchAll(/<option value="\w+">([^<]+)/g)].map(m=>({text:m[1]}));
assert.deepEqual(fields.kind.options.slice(0,4).map(o=>o.text),themes);
const pin='01234567';
// Populate two pages from the same public WSI2 sample as the displayed report.
const {meta,bytes:pack}=books[3];
const wordAt=ptr=>{
  const start=pack.readUInt32LE(ptr);
  return pack.toString('utf8',start,pack.indexOf(0,start));
};
const mistakes=Array.from({length:7},(_,i)=>{
  const row=32+4*meta.units.length+52*i;
  const unit=pack[row+48];
  return [i,wordAt(row),wordAt(row+4),'Unit '+(unit+1)+' · '+meta.titles[unit],
          7-i,6-i,1,i===0?'bok':'',i%3];
});
const requests = [];
let expiry, expired, hide,valid=1,goals=[10,5,5,5],limit=20,hold=null,prints=0;
const mock = {
  document: {getElementById(id){assert.ok(fields[id]);return fields[id]},
             querySelectorAll:()=>[],createElement:element},
  confirm:()=>true,
  window:{print(){++prints},addEventListener(event,fn){if(event==='pagehide')hide=fn}},
  clearTimeout(){expiry=0},
  setTimeout(fn,ms){expiry=ms;expired=fn;return 1},
  async fetch(url,options){
    const headers=options.headers;
    requests.push({url,...options});
    if(headers['X-Pair']!==pin)return {status:403,ok:false,text:async()=>'配对失败'};
    if(url==='/goals')goals=headers['X-Goals'].split(',').map(Number);
    if(url==='/limit')limit=Number(headers['X-Minutes']);
    if(url==='/mistakes'){
      const off=Number(headers['X-Offset']);
      return {status:200,ok:true,text:async()=>JSON.stringify([mistakes.length,off,mistakes.slice(off,off+5)])};
    }
    const report=[2,3,1,goals[0],2,5,6,4,meta.cards,35,42,11,14,90,840,7,7,35,420000,goals[1],goals[2],
                  Array.from({length:7},(_,i)=>[9500-i,1,2,5,5,6,120,1]),mistakes.length,1,goals[3],1,390,limit,valid,9500];
    if(url==='/report'&&hold)await hold;
    return {status:200,ok:true,text:async()=>url==='/report'?JSON.stringify(report):'OK'}
  }
};
vm.runInNewContext(script,mock);
async function run(){
  fields.code.value='1234';await fields.login.onclick();assert.equal(requests.length,0);
  fields.code.value='11111111';await fields.login.onclick();assert.equal(fields.panel.hidden,true);
  fields.code.value=pin;await fields.login.onclick();
  assert.ok(fields.who.textContent.includes(meta.title));assert.equal(fields.days.children.length,7);
  assert.equal(fields.code.value,'');assert.equal(fields.panel.hidden,false);
  assert.equal(fields.page0.hidden,false);assert.equal(fields.page1.hidden,true);
  fields.tab1.onclick();assert.equal(fields.page1.hidden,false);fields.print.onclick();assert.equal(prints,1);
  fields.tab0.onclick();
  assert.equal(fields.grid.children.length,12);assert.equal(expiry,420000);
  assert.equal(fields.words.children.length,5);assert.equal(fields.trend.children.length,7);
  assert.equal(fields.words.children[0].children[0].children[0].textContent,mistakes[0][1]);
  assert.equal(fields.days.children[0].children.length,7);
  assert.equal(fields.days.children[0].children[4].textContent,1);
  assert.equal(fields.days.children[0].children[5].textContent,2);
  assert.equal(fields.totals.children[2].children[0].textContent,'83%');
  await fields.more.onclick();assert.equal(requests.at(-1).headers['X-Offset'],'5');
  assert.equal(fields.words.children.length,2);assert.equal(fields.more.disabled,true);
  assert.equal(fields.words.children[0].children[0].children[0].textContent,mistakes[5][1]);
  await fields.prev.onclick();assert.equal(requests.at(-1).headers['X-Offset'],'0');
  fields.edit.onclick();assert.equal(fields.page2.hidden,false);
  assert.deepEqual(fields.goal0.children.map(option=>option.value),['5','10','12']);
  for(const id of ['goal1','goal2','goal3'])
    assert.deepEqual(fields[id].children.map(option=>option.value),['0','5','10','15','20']);
  fields.goal0.value='12';fields.goal1.value='0';fields.goal2.value='20';fields.goal3.value='5';
  await fields.goals.onclick();assert.equal(requests.at(-3).url,'/goals');
  assert.equal(requests.at(-3).headers['X-Goals'],'12,0,20,5');
  assert.equal(fields.goal0.value,'12');
  assert.deepEqual(fields.goal0.children.map(option=>option.value),['5','10','12']);
  fields.minutes.value='120';await fields.limit.onclick();
  assert.equal(requests.at(-3).url,'/limit');
  assert.equal(requests.at(-3).headers['X-Minutes'],'120');
  valid=0;await fields.refresh.onclick();
  const mark=requests.length;
  await fields.limit.onclick();assert.equal(requests.length,mark);assert.match(fields.msg.textContent,/时间/);
  fields.minutes.value='0';await fields.limit.onclick();assert.equal(limit,0);
  valid=1;fields.tab3.onclick();assert.equal(fields.page3.hidden,false);
  await fields.time.onclick();
  assert.equal(requests.at(-3).url,'/clock');
  assert.equal(requests.at(-3).headers['X-Local'].split(',').length,6);
  let chunks=0;
  const uploads=books.map(({id,bytes},i)=>[String(i),id+'.wib',bytes]);
  // Exercise the client's chunking, never a signed artifact or the OTA installer.
  const fake=Buffer.alloc(530001);
  for(let i=0;i<fake.length;i++)fake[i]=i%251;
  uploads.push(['ota','simulated.wiu',fake]);
  for(const [slot,name,bytes] of uploads){
    const start=requests.length;
    const blob=new Blob([bytes]);blob.name=name;
    fields.file.files=[blob];fields.kind.value=slot;
    await fields.send.onclick();
    const pieces=[];let offset=0;
    for(const req of requests.slice(start)){
      assert.equal(req.url,'/update');assert.equal(req.method,'PUT');
      assert.equal(req.headers['X-Slot'],slot);
      assert.equal(req.headers['X-At'],String(offset));
      assert.equal(req.headers['X-Size'],String(bytes.length));
      assert.equal(req.headers['X-Pair'],pin);
      assert.equal(req.headers['Content-Type'],'application/octet-stream');
      assert.ok(req.body.size>0&&req.body.size<=262144);
      pieces.push(Buffer.from(await req.body.arrayBuffer()));offset+=req.body.size;
      ++chunks;
    }
    assert.ok(bytes.equals(Buffer.concat(pieces)));
  }
  expired();assert.equal(fields.panel.hidden,true);assert.equal(fields.grid.children.length,0);
  fields.code.value=pin;await fields.login.onclick();
  let release;hold=new Promise(resolve=>release=resolve);
  const delayed=fields.refresh.onclick();
  hide();release();await delayed;
  assert.equal(fields.panel.hidden,true);assert.equal(fields.days.children.length,0);
  assert.equal(fields.words.children.length,0);assert.equal(fields.minutes.value,'');
  for(const req of requests){
    assert.equal(req.method,req.url==='/update'?'PUT':'POST');
    assert.equal(req.cache,'no-store');assert.equal(req.credentials,'omit');
  }
  console.log('PASS simulated family page: PIN, weekly report, print, paging, goals, limit, clock, timeout, late response after pagehide, 4 sample books + simulated update, '+chunks+' chunks byte-exact');
}
run().catch(e=>{console.error(e);process.exitCode=1});
