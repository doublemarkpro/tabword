// Pack the original transparent ImageGen sheets and sample covers into
// on-device RGB565+A8 pixels. This is a build step, no PNG decoder on the P4.
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const sharp=require('sharp'),assert=require('node:assert/strict');
const root=path.resolve(__dirname,'../data/ui');
const tables=[
  ['controls',[0,318,628,932,1254],[0,341,648,939,1254], [60,40,39,45,39,43,42,36,34,32,30,30,44,38,40,52]],
  ['grade3',[0,312,629,944,1254],[0,313,626,937,1254], Array(8).fill(83).concat(Array(6).fill(100),[88,90])],
  ['grade4',[0,309,620,938,1254],[0,316,616,935,1254], Array(12).fill(100).concat([88,137,206,138])]
];
// Pre-filter translucent edges at each on-screen size. This keeps the ESP32
// path a single 565+A8 blit even on game pages with many copies of a sprite.
const sheets=[
  ['island-games',[0,320,620,920,1254],[0,321,632,937,1254]],
  ['island-tools',[0,315,620,940,1254],[0,318,634,934,1254]],
  ['island-actions',[0,418,815,1254],[0,439,836,1254]]
];
const sizes=[
 [66,81,138],[66,82,84,108,124,126,138],[54,66,86,138],[66,138],
 [66,138,150,154],[84,104,108,138,150,154],[84,150,164],[37,44,46,47,52,57,84],
 [100,104],[48,104],[48,104],[48,104],[104],[104],[42,76,104,156],[104],
 [40,52],[82,104],[54],[54,68],[82,116],[82,116],[116],[110],
 [42],[54],[48,82],[46,128],[82],[82],[82],[82],
 [48],[42,54],[48],[46],[48],[44],[62],[62],[198]
];
const stickers=[],files=[],tiles=[],chunks=[];let offset=0;
const hash=buf=>crypto.createHash('sha256').update(buf).digest('hex');
function read(filename){
  const b=fs.readFileSync(path.join(root,filename));
  files.push({filename,sha256:hash(b)});return sharp(b);
}
async function append(source,width,height){
  const {data,info}=await source.resize({width,height,fit:'inside',kernel:'lanczos3'})
      .ensureAlpha().raw().toBuffer({resolveWithObject:true});
  assert.equal(info.channels,4);
  const pixels=Buffer.alloc(info.width*info.height*3);
  for(let j=0,i=0;i<data.length;i+=4,j+=3){
    const r=data[i],g=data[i+1],b=data[i+2],a=data[i+3];
    pixels.writeUInt16LE(((r>>3)<<11)|((g>>2)<<5)|(b>>3),j);
    pixels[j+2]=a;
  }
  tiles.push([offset,info.width,info.height]);chunks.push(pixels);offset+=pixels.length;
}
(async function(){
  for(const [name,cols,rows,limits] of tables){
    const sheet=read(name+'.png');
    const {data,info}=await sheet.clone().raw().toBuffer({resolveWithObject:true});
    assert.deepEqual([info.width,info.height,info.channels],[1254,1254,4]);
    for(let i=0;i<16;i++){
      const u=i%4,v=i>>2;
      let left=cols[u+1],right=cols[u],top=rows[v+1],bottom=rows[v];
      for(let y=rows[v];y<rows[v+1];y++)for(let x=cols[u];x<cols[u+1];x++){
        if(data[4*(y*info.width+x)+3]<85)continue;
        left=Math.min(x,left);right=Math.max(x,right);
        top=Math.min(y,top);bottom=Math.max(y,bottom);
      }
      assert(right-left>75 && bottom-top>75);
      left=Math.max(cols[u],left-2);top=Math.max(rows[v],top-2);
      right=Math.min(cols[u+1],right+3);bottom=Math.min(rows[v+1],bottom+3);
      await append(sheet.clone().extract({left,top,width:right-left,height:bottom-top}),limits[i],limits[i]);
    }
  }
  const covers=read('covers.png');
  const {width,height}=await covers.metadata();
  assert.equal(width%2+height%2,0);
  for(let slot=0;slot<4;slot++){
    const area={left:slot%2*width/2+1,top:(slot>>1)*height/2+1,width:width/2-2,height:height/2-2};
    await append(covers.clone().extract(area),128,180);
  }
  assert.equal(tiles.length,52);
  for (const [name,cols,rows] of sheets){
    const sheet=read(name+'.png');
    const {data,info}=await sheet.clone().raw().toBuffer({resolveWithObject:true});
    assert.deepEqual([info.width,info.height,info.channels],[1254,1254,4]);
    const colsPerRow=cols.length-1;
    // A faint matte on the action sheet would form boxes on dark surfaces.
    const actions=name==='island-actions';
    if(actions)for(let p=3;p<data.length;p+=4)
      data[p]=Math.max(0,Math.round((data[p]-80)*255/175));
    const source=actions?sharp(data,{raw:info}):sheet;
    for(let i=0;i<colsPerRow*(rows.length-1);i++){
      const col=i%colsPerRow,row=Math.floor(i/colsPerRow),slot=stickers.length;
      const x0=cols[col],x1=cols[col+1],y0=rows[row],y1=rows[row+1];
      let l=x1,t=y1,r=x0,b=y0,opaque=0;
      for(let y=y0;y<y1;y++)for(let x=x0;x<x1;x++){
        const a=data[(y*info.width+x)*4+3];
        if(a<65)continue;
        if(a>240)opaque++;
        l=Math.min(l,x);r=Math.max(r,x);t=Math.min(t,y);b=Math.max(b,y);
      }
      assert(opaque>10500 && r-l>95 && b-t>95,'Empty artwork '+slot);
      assert(l>x0 && r<x1-1 && t>y0 && b<y1-1,'Cropped artwork '+slot);
      const left=Math.max(x0,l-2),top=Math.max(y0,t-2);
      const area={left,top,width:Math.min(x1,r+3)-left,height:Math.min(y1,b+3)-top};
      stickers.push([tiles.length,sizes[slot].length]);
      for(const side of sizes[slot])await append(source.clone().extract(area),side,side);
    }
  }
  assert.equal(stickers.length,sizes.length);
  const bin=Buffer.concat(chunks);
  fs.writeFileSync(path.join(root,'tiles.bin'),bin);
  fs.writeFileSync(path.join(root,'tiles.json'),JSON.stringify({files,tiles,stickers,sha256:hash(bin)},null,1)+'\n');
  console.log(tiles.length,'tiles',bin.length,'bytes',hash(bin));
})().catch(e=>{console.error(e);process.exitCode=1;})
