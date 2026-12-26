// Exercise the exact embedded phone client with a simulated DOM and HTTP peer.
// No radio, network, filesystem writes, time setting or firmware changes.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const text = fs.readFileSync(__dirname+'/../src/connect3.h','utf8');
const script = text.match(/<script>([\s\S]*?)<\/script>/)[1];
function element(){
  return {children:[],value:'',append(child){this.children.push(child)},
          set textContent(s){this.s=s;this.children=[]},get textContent(){return this.s}};
}
const fields = Object.fromEntries([...text.matchAll(/ id="(\w+)"/g)].map(m=>[m[1],element()]));
fields.kind.options = [...text.matchAll(/<option value="\w+">([^<]+)/g)].map(m=>({text:m[1]}));
const requests = [];
let expiry, expired, hide;
const mock = {
  document: {getElementById(id){assert.ok(fields[id]);return fields[id]},
             querySelectorAll:()=>[],createElement:element},
  confirm:()=>true,
  window:{addEventListener(event,fn){if(event==='pagehide')hide=fn}},
  clearTimeout(){expiry=0},
  setTimeout(fn,ms){expiry=ms;expired=fn;return 1},
  async fetch(url,options){
    const headers=options.headers;
    requests.push({url,...options});
    if(headers['X-Pair']!=='12345678')return {status:403,ok:false,text:async()=>'配对失败'};
    const report=[2,3,3,10,5,1,6,7,111,3,4,2,4,90,900,3,2,55,420000,8,8,
                  Array.from({length:7},(_,i)=>[9500-i,1,2,3,5,6])];
    return {status:200,ok:true,text:async()=>url==='/report'?JSON.stringify(report):'OK'}
  }
};
vm.runInNewContext(script,mock);
async function run(){
  fields.code.value='1234';await fields.login.onclick();assert.equal(requests.length,0);
  fields.code.value='11111111';await fields.login.onclick();assert.equal(fields.panel.hidden,true);
  fields.code.value='12345678';await fields.login.onclick();
  assert.match(fields.who.textContent,/校园生活/);assert.equal(fields.days.children.length,7);
  assert.equal(fields.grid.children.length,12);assert.equal(expiry,420000);
  await fields.time.onclick();
  assert.equal(requests.at(-2).url,'/clock');
  assert.equal(requests.at(-2).headers['X-Local'].split(',').length,6);
  let chunks=0;
  for(const [slot,path] of [['0','books/3a.wib'],['1','books/3b.wib'],['2','books/4a.wib'],
                            ['3','books/4b.wib'],['ota','firmware/Word-Isle.wiu']]){
    const bytes=slot==='ota'?Buffer.alloc(530001,7):fs.readFileSync(__dirname+'/../'+path),start=requests.length;
    const blob=new Blob([bytes]);blob.name=path;
    fields.file.files=[blob];fields.kind.value=slot;
    await fields.send.onclick();
    const pieces=[];let offset=0;
    for(const req of requests.slice(start)){
      assert.equal(req.url,'/update');assert.equal(req.method,'PUT');
      assert.equal(req.headers['X-Slot'],slot);
      assert.equal(req.headers['X-At'],String(offset));
      assert.equal(req.headers['X-Size'],String(bytes.length));
      assert.equal(req.headers['X-Pair'],'12345678');
      assert.ok(req.body.size<=262144);
      pieces.push(Buffer.from(await req.body.arrayBuffer()));offset+=req.body.size;
      ++chunks;
    }
    assert.ok(bytes.equals(Buffer.concat(pieces)));
  }
  expired();assert.equal(fields.panel.hidden,true);assert.equal(fields.grid.children.length,0);
  fields.code.value='12345678';await fields.login.onclick();hide();
  assert.equal(fields.panel.hidden,true);assert.equal(fields.days.children.length,0);
  console.log('PASS simulated family page: PIN, report, 7 days, clock, timeout, pagehide, 4 books + simulated update, '+chunks+' chunks byte-exact');
}
run().catch(e=>{console.error(e);process.exitCode=1});
