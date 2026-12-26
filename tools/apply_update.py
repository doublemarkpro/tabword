"""Verify, send and read back a signed Word Isle 3 update. Does not enter the bootloader."""
import argparse
import hashlib
import re
import struct
import time
import zlib
from pathlib import Path
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import ec
from serial import SerialException
from sync import ROOT, connect, command, response

def package(path):
    data = Path(path).read_bytes()
    if not 4096 < len(data) <= 0x7e0000+80 or data[0]!=233 or data[12:14]!=b'\x12\x00':
        raise ValueError('Not an ESP32-P4 update')
    end = len(data)-1-data[-1]
    sig = data[end:-1]
    header = (ROOT/'src/ota_key.h').read_text('ascii')
    key = bytes(map(int,re.search(r'OtaKey\[\]\s*=\s*\{([\d,\s]+)\}',header)[1].split(',')))
    public = serialization.load_der_public_key(key)
    public.verify(sig, data[:end], ec.ECDSA(hashes.SHA256()))
    app = data[:end-4]
    if len(app)>0x7e0000 or app[-32:] != hashlib.sha256(app[:-32]).digest() or key not in app:
        raise ValueError('Unexpected firmware or signing key')
    build = struct.unpack_from('<I',data,len(app))[0]
    print('VERIFIED_UPDATE build',build,'bytes',len(data),flush=True)
    return data,app,build,sig

def apply(port, path, check_only=False):
    data,app,build,sig = package(path)
    if check_only:
        return
    with connect(port) as p:
        port = p.port
        before = command(p,'INFO',30)
        if not before.startswith('WI2 INFO ') or 'sd=1' not in before or 'active=255' in before:
            raise RuntimeError('Exit recording or family mode and insert the SD card before updating.')
        p.write(('WI2 UPGRADE %d\n'%len(data)).encode())
        pos = 0
        while pos < len(data):
            fields = response(p,40,True).split()
            if len(fields)!=4 or fields[:2]!=['WI2','NEXT'] or int(fields[2])!=pos:
                raise RuntimeError(fields)
            n = int(fields[3])
            if not 0<n<=8192 or pos+n>len(data):
                raise ValueError('Invalid USB request')
            chunk = data[pos:pos+n]
            if p.write(struct.pack('<I',zlib.crc32(chunk))+chunk)!=4+n:
                raise IOError('Incomplete USB write')
            pos += n
            if pos%1048576==0 or pos==len(data):
                print('Sending',pos,'/',len(data),flush=True)
        if response(p,120) != 'WI2 COMMITTED':
            raise RuntimeError('Update was not committed')
        deadline = time.monotonic()+22
        try:
            while time.monotonic()<deadline:
                line=p.readline().decode('utf8','replace').strip()
                if line:
                    print(line,flush=True)
                if 'HOME ready' in line:
                    break
        except SerialException:
            pass
    # On Windows the USB serial handle can go away after the new boot ROM
    # has already printed its banner. Retry only the inspection, never UPGRADE.
    deadline=time.monotonic()+60
    while True:
        try:
            with connect(port) as p:
                time.sleep(1)
                after=command(p,'INFO',35)
                if not after.startswith('WI2 INFO '):
                    raise ValueError('Unexpected post-update status')
                p.write(('WI2 SIGN %d %d\n'%(len(app),len(sig))).encode()+sig)
                if response(p,45)!='WI2 SIGN pass=1 build=%d'%build:
                    raise ValueError('Running partition signature mismatch')
            break
        except (SerialException, TimeoutError, RuntimeError) as exc:
            if str(exc).startswith('WI2 ERROR') or time.monotonic()>=deadline:
                raise
            time.sleep(1)
    print('BOARD_IMAGE_VERIFIED',len(app),'app SHA256',hashlib.sha256(app).hexdigest())
    # A newer firmware may add book slots. Compare every existing slot
    # and user setting independently of new fields and runtime counters.
    def snapshot(line):
        return dict(pair.split('=',1) for pair in line.split()[2:] if '=' in pair)
    previous,current=snapshot(before),snapshot(after)
    slots=previous['counts'].split(',')
    keys='sd active unit saved seen volume audio touch nvs hpvol dark light'.split()
    if (slots!=current['counts'].split(',')[:len(slots)] or
        any(previous[k]!=current.get(k) for k in keys if k in previous)):
        raise RuntimeError('Installed. Check SD, volume and learning state before continuing.')
    print('USER_STATE_RESTORED')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port')
    parser.add_argument('--file',type=Path,default=ROOT/'firmware/Word-Isle.wiu')
    parser.add_argument('--check-only',action='store_true')
    args=parser.parse_args()
    apply(args.port,args.file,args.check_only)
