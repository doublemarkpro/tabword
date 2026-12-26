// Independent WSI2 reader for the browser and WASM tests. Byte offsets in
// media records are relative to each .wib, never the combined memory block.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const crypto=require('node:crypto');
const ids=['3a','3b','4a','4b'];
const table=Uint32Array.from({length:256},(_,i)=>{
  for(let j=0;j<8;j++)i=(i>>>1)^((i&1)?0xedb88320:0);
  return i;
});
function crc32(bytes,previous=0) {
  let v=~previous;
  for(const b of bytes)v=(v>>>8)^table[(v^b)&255];
  return ~v>>>0;
}
const hex=n=>n.toString(16).padStart(8,'0');
function readBook(id) {
  const info=JSON.parse(fs.readFileSync('books/'+id+'.json','utf8'));
  const raw=fs.readFileSync('books/'+id+'.wib');
  const u32=offset=>raw.readUInt32LE(offset);
  assert.equal(info.book,id);
  assert.equal(info.bytes,raw.length);
  assert.equal(crypto.createHash('sha256').update(raw).digest('hex'),info.sha256,'Repack '+id);
  assert.equal(raw.toString('ascii',0,4),'WSI2');
  assert.equal(u32(4),ids.indexOf(id));
  assert.equal(u32(8),raw.length);
  assert.equal(u32(12),crc32(raw.subarray(16)));
  assert.equal(hex(u32(12)),info.crc32);
  assert.equal(u32(16),info.cards);
  assert.equal(u32(20),info.units.length);
  const base=32+4*u32(20),floor=base+info.cards*52+40*u32(24);
  const rows=Array.from({length:info.cards},(_,i)=>{
    const pos=base+52*i;
    const part=n=>{
      const off=u32(pos+n),size=u32(pos+n+4);
      assert(off>=floor && size>0 && off+size<=raw.length,'Bad media for '+id+' #'+i);
      return raw.subarray(off,off+size);
    };
    const start=u32(pos),stop=raw.indexOf(0,start);
    assert(start>=floor && stop>start && stop-start<=30);
    const word=raw.toString('utf8',start,stop);
    const image=part(24),voice=part(32),sentence=part(40);
    assert.equal(image.readUInt16BE(0),0xffd8);
    assert.equal(image.readUInt16BE(image.length-2),0xffd9);
    return {word,image,voice,sentence,unit:raw[pos+48],visual:!!raw[pos+51]};
  });
  assert.deepEqual(info.units,info.units.map((_,i)=>rows.filter(r=>r.unit===i).length));
  for(const [field,key] of [['jpeg_bytes','image'],['word_bytes','voice'],['sentence_bytes','sentence']])
    assert.equal(rows.reduce((sum,row)=>sum+row[key].length,0),info[field]);
  return {...info,raw,rows};
}
module.exports={ids,readBook,crc32,hex};
