"""USB uploader and read-only content verifier for Word Isle 3 on original Tab5."""
import argparse,hashlib,json,struct,time,zlib
from pathlib import Path
import serial
from serial.tools.list_ports import comports

ROOT=Path(__file__).resolve().parents[1]
BOOKS=['3a','3b','4a','4b']

def connect(port=None):
    available=[x for x in comports() if (x.vid,x.pid)==(0x303a,0x1001) and (not port or x.device==port)]
    if len(available)!=1:raise RuntimeError("Select one Tab5 using --port COMx")
    p=serial.Serial(baudrate=115200,timeout=.25,write_timeout=5)
    p.port=available[0].device;p.dtr=False;p.rts=False;p.open()
    return p

def response(p,timeout=18,quiet=False):
    until=time.monotonic()+timeout
    while time.monotonic()<until:
        line=p.readline().decode('utf8','replace').strip()
        if not line:continue
        if not quiet or not line.startswith('WI2 NEXT'):print(line,flush=True)
        if line.startswith('WI2 ERROR'):raise RuntimeError(line)
        if line.startswith('WI2 '):return line
    raise TimeoutError('No Word Isle reply')

def command(p,cmd,timeout=18):
    p.write(('WI2 '+cmd+'\n').encode('ascii'))
    return response(p,timeout)

def send(p,book):
    slot=BOOKS.index(book)
    path=ROOT/'books'/(book+'.wib')
    meta=json.loads(path.with_suffix('.json').read_text('utf8'))
    data=path.read_bytes()
    if hashlib.sha256(data).hexdigest()!=meta['sha256']:raise ValueError('SHA256 '+book)
    if struct.unpack_from('<4s3I',data)!=(b'WSI2',slot,len(data),zlib.crc32(data[16:])):raise ValueError('header '+book)
    crc=zlib.crc32(data)
    print('Uploading',book,len(data),flush=True)
    start=time.monotonic();sent=0;last=-1;step=0
    p.write(('WI2 PUT %d %d %08x\n'%(slot,len(data),crc)).encode('ascii'))
    while True:
        reply=response(p,90,True)
        if reply=='WI2 STORED %d %d %08x'%(slot,len(data),crc) and sent==len(data):break
        prefix,op,off,n=reply.split()
        off,n=int(off),int(n)
        if op!='NEXT' or off not in (last,sent) or not 0<n<=8192 or off+n>len(data):raise ValueError(reply)
        chunk=data[off:off+n]
        frame=struct.pack('<I',zlib.crc32(chunk))+chunk
        if p.write(frame)!=len(frame):raise IOError('USB short write')
        last=off;sent=off+n
        if sent>=step+1048576 or sent==len(data):print(book,sent,'/',len(data),flush=True);step=sent
    print('SD readback matched',book,round(time.monotonic()-start,1),'s',flush=True)

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--port')
    ap.add_argument('--books',nargs='+',choices=BOOKS,default=BOOKS)
    ap.add_argument('--status',action='store_true')
    ap.add_argument('--check',nargs='+',choices=BOOKS)
    ap.add_argument('--open',choices=BOOKS)
    ap.add_argument('--rescan',action='store_true')
    args=ap.parse_args()
    with connect(args.port) as p:
        info=command(p,'SCAN' if args.rescan else 'INFO')
        if not info.startswith('WI2 INFO '):raise RuntimeError(info)
        if not (args.status or args.check or args.open or args.rescan):
            counts=next((kv[7:] for kv in info.split() if kv.startswith('counts=')), '')
            if len(counts.split(','))!=len(BOOKS):
                raise RuntimeError('Unexpected book slots. Refusing to replace books on a different edition.')
            if 'sd=1' not in info:raise RuntimeError('SD unavailable')
            for b in args.books:send(p,b)
            command(p,'INFO')
        if args.check:
            old=int(info.split('active=')[1].split()[0])
            try:
                for b in args.check:
                    idx=BOOKS.index(b)
                    if 'active=%d '%idx not in command(p,'OPEN %d'%idx,60):raise RuntimeError(b)
                    line=command(p,'CHECK',150)
                    fields=dict(pair.split('=',1) for pair in line.split()[2:])
                    meta=json.loads((ROOT/('books/'+b+'.json')).read_text('utf8'))
                    count=meta['cards']
                    for k,v in dict(id=idx,images=count,audio=count*2,choices=count,spelling=count,flow=1,word=1,sentence=1).items():
                        if int(fields[k])!=v:raise ValueError((b,k,fields[k],v))
                    if len(set(fields['frame'].split('/')))!=1:raise ValueError('panel mismatch')
                    if 'pcm_crc32' in meta and fields['pcm']!=meta['pcm_crc32']:raise ValueError('audio CRC')
            finally:command(p,'OPEN %d'%old,60)
        if args.open:command(p,'OPEN %d'%BOOKS.index(args.open),60)
if __name__=='__main__':main()
