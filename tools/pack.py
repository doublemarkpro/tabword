"""Build the flash-mapped UI resources and four-book C++ index. No model or network needed."""
import hashlib, json, os, zlib
from pathlib import Path
from book_index import book_hashes
from PIL import Image, ImageFont
from fontTools.ttLib import TTFont
P=Path(__file__).resolve().parents[1]
C=Path(os.getenv("ISLE_FONT_DIR",P/".work"/"fonts"))
D=P/'data'
def read(file):return json.loads((D/file).read_text('utf8'))
def emit(path,data):
    if not path.exists() or path.read_bytes()!=data:path.write_bytes(data)

def arr(x):return '{'+','.join(map(str,x))+'}'
def sha(x):return hashlib.sha256(x).hexdigest()
data=bytearray()
def append(b):
    off=len(data); data.extend(b)
    return off
def media(b):
    return arr([append(b),len(b)])
def jpeg(name,size):
    p=D/name
    with Image.open(p) as im:
        assert im.size==size and im.format=='JPEG' and 'progression' not in im.info and im.mode=='RGB'
        im.load()
    return media(p.read_bytes())
header=['#pragma once','#include <stdint.h>','namespace isle {',
 'struct Part {uint32_t offset, size;};',
 'struct Card {const char *word,*zh,*pos,*ipa,*example,*translation; Part image,voice,sentence; uint8_t unit,group,related; bool visual;};',
 'struct Glyph { uint32_t code,off; int16_t x,y,w,h,advance; };',
 'constexpr int Count=220, Lessons=8;',
 'constexpr Part cover='+jpeg('isle.jpg',(616,396))+';']
stats={'kind':'ui','books':4}
header.append(book_hashes())

sc=Path(os.getenv('ISLE_SC_FONT','C:/Windows/Fonts/NotoSansSC-VF.ttf'))
text=''.join(f.read_text('utf8') for f in (P/'src').iterdir() if f.suffix in ['.h','.cpp','.inc'] and f.name not in ['catalog.h','connect3.h','family_web.h','ota_key.h'])
chars=set(chr(i) for i in range(32,127))|set(x for x in text if ord(x)>126)
# Subset raster glyphs. Latin phonetic symbols use Noto Sans, CJK uses Noto Sans SC.
def face(path,size,weight):
    f=ImageFont.truetype(str(path),size)
    weights=[axis['default'] for axis in f.get_variation_axes()]
    weights[0]=weight
    f.set_variation_by_axes(weights)
    return f,TTFont(path).getBestCmap()
def raster(name,size,weight,alphabet,serif=False):
    a,amap=face(C/('serif.ttf' if serif else 'sans.ttf'),size,weight)
    z,zmap=face(sc,size,weight)
    header.append('constexpr Glyph '+name+'[]={')
    for ch in sorted(alphabet):
        val=ord(ch)
        assert val in amap or val in zmap, (ch,val)
        f=a if val in amap and val<0x3000 else z
        mask,(x,y)=f.getmask2(ch,mode='L',anchor='ls')
        w,h=mask.size
        off=append(bytes(mask))
        header.append(arr([val,off,x,y,w,h,round(f.getlength(ch))])+',')
    header.append('};')
start=len(data)
raster('regular',40,520,chars)
raster('bold',56,700,chars)
raster('serif',84,700,[chr(i) for i in range(32,127)],serif=True)
stats.update(font_bytes=len(data)-start,glyphs=len(chars))
atlas=read('ui/tiles.json')
raw=(D/'ui/tiles.bin').read_bytes()
assert sha(raw)==atlas['sha256'] and len(atlas['stickers'])==32 and len(atlas['tiles'])>52
for item in atlas['files']:
    assert sha((D/'ui'/item['filename']).read_bytes())==item['sha256'],'Re-run node tools/ui_assets.cjs'
base=append(raw)
header+=['struct Tile { uint32_t pos; uint16_t w,h; };','constexpr Tile tiles[]={']
for off,w,h in atlas['tiles']:
    assert 0<=off and w>0 and h>0 and off+3*w*h<=len(raw)
    header.append(arr([base+off,w,h])+',')
header.append('};')
header+=['constexpr uint8_t stickerRanges[][2]={'+','.join(arr(a) for a in atlas['stickers'])+'};']
assert atlas['stickers'][0][0]==52 and sum(atlas['stickers'][-1])==len(atlas['tiles'])<256
stats.update(ui_bytes=len(raw),ui_tiles=len(atlas['tiles']),bytes=len(data),sha256=sha(data),crc32='%08x'%zlib.crc32(data))
header+=['constexpr uint32_t BookBytes=%d, BookCRC=0x%su;'%(len(data),stats['crc32']),' }','']
emit(P/'src/catalog.h','\n'.join(header).encode())
emit(D/'book.bin',data)
emit(D/'manifest.json',(json.dumps(stats,indent=2)+'\n').encode())
print(json.dumps(stats))
