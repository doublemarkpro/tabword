// Run from the project root after packing book.bin, src/catalog.h and books/*.wib.
// Node.js 20+ and Zig 0.13.0 are sufficient. No package installation.
const fs = require('node:fs');
const path = require('node:path');
const crypto = require('node:crypto');
const {spawnSync} = require('node:child_process');
const assert = require('node:assert/strict');
const base = path.resolve(__dirname,'../..');
process.chdir(base);
const work = path.resolve('.work/preview');
fs.mkdirSync(work,{recursive:true});
fs.mkdirSync('preview',{recursive:true});
const packed = fs.readFileSync('data/book.bin');
const catalog = fs.readFileSync('src/catalog.h','utf8');
const meta = JSON.parse(fs.readFileSync('data/manifest.json','utf8'));
assert.equal(crypto.createHash('sha256').update(packed).digest('hex'),meta.sha256,'Repack book.bin first');
assert(catalog.includes('BookBytes='+packed.length) && catalog.includes('BookCRC=0x'+meta.crc32+'u'),'Stale catalog.h');
const {ids,readBook,crc32,hex}=require('./books.cjs');
const volumes=ids.map(readBook),blocks=[packed,...volumes.map(v=>v.raw)];
const capacity=blocks.reduce((n,buf)=>((n+3)&~3)+buf.length,0);
const local = path.resolve('.work/deps/ziglang',process.platform==='win32'?'zig.exe':'zig');
const zig = process.env.ZIG || (fs.existsSync(local)?local:'zig');
const out = path.join(work,'isle.wasm');
const compile=spawnSync(zig,['cc','-target','wasm32-freestanding','-nostdlib','-std=c++17',
  '-fno-exceptions','-fno-rtti','-fno-builtin','-O3','-DPREVIEW_BYTES='+capacity,'-Itools/preview','-Isrc',
  'tools/preview/isle.cpp','-Wl,--no-entry','-Wl,--export-memory','-Wl,--strip-all',
  '-Wl,-z,stack-size=131072','-o',out],{
    env:{...process.env,ZIG_LOCAL_CACHE_DIR:path.join(work,'local'),ZIG_GLOBAL_CACHE_DIR:path.join(work,'global')},
    stdio:'inherit'
  });
if(compile.error) throw compile.error;
if(compile.status!==0) process.exit(compile.status||1);
const wasm=fs.readFileSync(out);
const mod=new WebAssembly.Module(wasm);
assert.deepEqual(WebAssembly.Module.imports(mod).map(i=>i.name).sort(),['backup','photo','play','save','saveOrientation']);
let pictures=0, samples=0, lastImage=null, pcm=null;
const api=new WebAssembly.Instance(mod,{env:{
  saveOrientation(inverted){assert(inverted===0||inverted===1);return 1;},
  photo(offset,size) {
    assert.equal(bytes.readUInt16BE(offset),0xffd8);
    assert.equal(bytes.readUInt16BE(offset+size-2),0xffd9);
    lastImage=bytes.subarray(offset,offset+size);
    ++pictures;
  },play(ptr,n){samples+=n;if(n)pcm=Buffer.from(api.memory.buffer,ptr,2*n);},save(){return 1;},backup(){return 0;}
}}).exports;
api.construct();
const bytes=Buffer.from(api.memory.buffer,api.book(),capacity);
let offset=0;
for(const raw of blocks){offset=(offset+3)&~3;bytes.set(raw,offset);offset+=raw.length;}
assert(api.scan(),'Book validation failed');
api.init(34,9000,1,1,0,0,0,0);
// The home screen may combine flash-resident sprites and JPEG artwork.
// Browser checks exercise the full composition, including decoded JPEGs.
api.render();assert.equal(api.page(),0);assert.equal(api.volume(),0);
assert.equal(api.darkMode(),0);
assert.equal(pictures,1,'Expected the lighthouse JPEG on the home page');
assert(new Set(new Uint16Array(api.memory.buffer,api.frame(),1280*720)).size>=32,'Blank home frame');
for(const [i,vol] of volumes.entries()){
  assert(api.touch(1040,53));api.render();assert.equal(api.page(),8);
  assert(api.key(49+i));api.render();assert.equal(api.page(),1);
  assert.equal(api.volume(),i);assert.equal(api.lessons(),vol.units.length);
  assert(api.key(49));api.render();assert.equal(api.page(),0);
  const before=samples;
  assert(api.touch(201,470));api.render();assert.equal(api.page(),4);
  assert(samples>before,'Missing word audio');
  const prev=pictures;
  assert(api.key(97));api.render();assert.equal(api.page(),5);
  assert(pictures>prev,'Missing card JPEG');
  const start=samples;
  assert(api.touch(721,630));assert(samples>start,'Missing example audio');
  assert(api.key(27));api.render();assert.equal(api.page(),0);
}
if(process.argv.includes('--all-cards')) {
  const key=k=>{assert(api.key(k));api.render();};
  let count=0;
  for(const [i,vol] of volumes.entries()){
    let card=0,checksum=0;
    for(const [u,total] of vol.units.entries()){
      key(98);key(49+i);key(49+u);key(13);
      for(let n=0;n<total;n++,card++){
        if(api.page()===7)key(13); // Next group of up to ten
        assert.equal(api.page(),4);
        const before=samples;
        lastImage=null;
        key(97);assert.equal(api.page(),5);
        const entry=vol.rows[card], name=vol.title+' / '+entry.word;
        assert.equal(entry.unit,u);
        assert(lastImage&&lastImage.equals(entry.image),'Wrong illustration for '+name);
        assert.equal(samples-before,2*entry.voice.length,name+' word audio');
        checksum=crc32(pcm,checksum);
        const after=samples;
        assert(api.touch(721,630));
        assert.equal(samples-after,2*entry.sentence.length,name+' sentence audio');
        checksum=crc32(pcm,checksum);
        key(13);
      }
      assert.equal(api.page(),7);key(27);assert.equal(api.page(),0);
    }
    assert.equal(card,vol.cards);
    assert.equal(hex(checksum),vol.pcm_crc32,'Decoded audio CRC for '+vol.title);
    count+=card;
  }
  console.log('WebAssembly verified',count,'cards: every illustration, word, sentence length and decoded PCM checksum.');
}
const load=p=>fs.readFileSync(path.join(__dirname,p),'utf8');
const credits=[
  '内嵌资源校验值 · SHA-256\nui  '+meta.sha256+'\n'+volumes.map((vol,i)=>ids[i]+'  '+vol.sha256).join('\n'),
  load('../../docs/sample-books.md'),
  ...volumes.map(vol=>vol.title+'\n'+JSON.stringify(vol.credits,null,2)),
  ...['Gelasio','NotoSans','NotoSansSC'].map(f=>load('../../docs/'+f+'-OFL.txt'))
].join('\n\n').replaceAll('&','&amp;').replaceAll('<','&lt;');
const html=load('shell.html').replace('/*@@RUNTIME@@*/',()=>load('runtime.js'))
 .replace('@@CREDITS@@',()=>credits)
 .replace('@@WASM@@',()=>wasm.toString('base64'))
 .replace("'@@BOOK@@'",()=>blocks.map(buf=>'"'+buf.toString('base64')+'"').join(','));
fs.writeFileSync('preview/Word-Isle.html',html);
console.log('preview/Word-Isle.html',Buffer.byteLength(html),'bytes; WebAssembly',wasm.length,'bytes; assets',volumes.map(v=>v.sha256));
