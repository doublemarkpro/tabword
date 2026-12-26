"""Repeat the Tab5 game, interface or parent-center probes without installing anything.

Start at the Word Isle home screen. Use the matching sample books on the SD card.
By default the ten isolated trial rounds return counters only. --frames DIR
requests 18 sampled game frames and creates a new output directory.
--parent-only runs the offline parent-center probe instead. Its four test
screens always arrive over USB and are saved only when --frames is given.
--ui-only runs the 3.2.2 UI probe and returns nineteen fixed screenshots.
All commands use a temporary pupil. The QR codes contain synthetic data.
"""
import argparse
from pathlib import Path
import struct
import time
import zlib

from sync import connect

GAMES = ('flip', 'boat', 'fish', 'pairs', 'beacon')
TUNE = ('home', 'lock', 'lock-start', 'lock-part', 'settings', 'orientation', 'books', 'check', 'loading', 'quiz', 'detail', 'spelling', 'progress', 'confirm-unit', 'cleared', 'confirm-book', 'restored', 'night', 'lock-night')
PARENT = ('qr-day', 'qr-night', 'rest', 'clock-rest')


def require(condition, message):
    if not condition:
        raise ValueError(message)


def fields(line):
    return dict(item.split('=', 1) for item in line.split()[2:] if '=' in item)


def state(port):
    record = inspect(port, 'STATE')
    require(record['course'] == record['pass'] == '1', 'Course or progress file did not validate')
    return tuple(record[k] for k in ('id', 'profile', 'seq', 'file', 'memory', 'stats', 'slot', 'build'))


def chunk(name, data):
    return struct.pack('>I', len(data)) + name + data + struct.pack('>I', zlib.crc32(name + data))


def screen_png(data):
    """Tab5 display readback, little-endian (length, RGB565) runs."""
    rgb = bytearray()
    for n, color in struct.iter_unpack('<HH', data):
        require(n > 0 and len(rgb) + n*3 <= 640*360*3, 'Invalid display run')
        r, g, b = color >> 11, (color >> 5) & 63, color & 31
        rgb.extend(bytes(((r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2))) * n)
    require(len(rgb) == 640*360*3, 'Truncated display frame')
    rows = b''.join(b'\0' + rgb[i:i+1920] for i in range(0, len(rgb), 1920))
    header = struct.pack('>IIBBBBB', 640, 360, 8, 2, 0, 0, 0)
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header)
            + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))


def inspect(port, command, shots=(), frames=None):
    """Accept only the requested trial frames. Keep INFO and STATE private."""
    name = command.split()[0]
    port.write(('WI2 ' + command + '\n').encode('ascii'))
    end = time.monotonic() + (180 if name in ('PLAY', 'PARENT', 'TUNE') else 40)
    received = 0
    while time.monotonic() < end:
        line = port.readline().decode('ascii', 'replace').strip()
        if line.startswith('SHOT '):
            _, stage, size, checksum = line.split()
            n = int(size)
            require(received < len(shots) and shots[received][0] == stage
                    and 0 < n <= 640*360*4 and n % 4 == 0,
                    'Unexpected display frame')
            data = bytearray()
            while len(data) < n and time.monotonic() < end:
                data.extend(port.read(min(n-len(data), 8192)))
            require(len(data) == n and zlib.crc32(data) == int(checksum, 16), 'Frame checksum')
            png = screen_png(data)
            if frames is not None:
                (frames / (shots[received][1] + '.png')).write_bytes(png)
            received += 1
        elif line.startswith('WI2 ERROR') or 'panic' in line.lower():
            raise RuntimeError(line if line.startswith('WI2 ERROR') else 'Device panic')
        elif line.startswith('WI2 '):
            require(line.startswith('WI2 ' + name + ' '), 'Unexpected reply')
            require(received == len(shots), 'Missing trial frame')
            if name in ('PLAY', 'PARENT'):
                print(line, flush=True)
            return fields(line)
    raise TimeoutError(name + ' did not complete')


def play(port, kind, dark, frames):
    stages = ['play']
    if kind == 0:
        stages = ['center', 'games', 'play']
    elif kind == 4:
        stages += ['result', 'island']
    shots = []
    if frames is not None:
        for stage in stages:
            name = GAMES[kind] if stage == 'play' else stage
            shots.append((stage, name + ('-dark' if dark else '')))
    f = inspect(port, f'PLAY {kind} {dark} {int(frames is not None)}', shots, frames)
    require(f['pass'] == f['state'] == '1', 'Device probe failed')
    require((int(f['kind']), int(f['dark'])) == (kind, dark), 'Out-of-order reply')
    require(int(f['stars']) + dark == int(f['words']) > 0, 'Incorrect score')
    require(int(f['missed']) == 0 and int(f['pixels']) == 630*int(f['frames']) > 0,
            'Display mismatch')


def parent(port, frames):
    f = inspect(port, 'PARENT', [(stage, stage) for stage in PARENT], frames)
    require(all(f[k] == '1' for k in ('pass', 'qr', 'rest', 'api')), 'Parent probe failed')
    # The initial connection page plus the four captured screens.
    require(int(f['missed']) == 0 and int(f['pixels']) == 630*(1+len(PARENT)),
            'Display mismatch')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--ui-only', action='store_true', help='Test the lock, book selection and word transitions')
    mode.add_argument('--parent-only', action='store_true', help='Test the offline parent center only')
    parser.add_argument('--frames', type=Path, help='New directory for trial screenshots')
    args = parser.parse_args()
    with connect(args.port) as port:
        initial = inspect(port, 'INFO')
        original = state(port)
        if args.frames is not None:
            args.frames.mkdir(parents=True, exist_ok=False)
        if args.ui_only:
            f = inspect(port, 'TUNE', [(stage, stage) for stage in TUNE], args.frames)
            require(f['pass'] == '1' and f['line'] == '0' and int(f['missed']) == 0 and
                    int(f['pixels']) == 630*int(f['frames']) > 0, 'UI probe failed')
            pwm = [int(value) for value in f['pwm'].split(',')]
            require(f['reset_undo']==f['off_wake_hold']=='1' and pwm[0]>0 and pwm==[pwm[0],0,pwm[0],0,0],
                    'Backlight did not turn off, wake at the original brightness, and turn off again')
            require(state(port) == original, 'Progress or statistics changed')
        elif args.parent_only:
            parent(port, args.frames)
            require(state(port) == original, 'Progress or statistics changed')
        else:
            for i in range(len(GAMES)):
                for dark in (0, 1):
                    play(port, i, dark, args.frames)
                    require(state(port) == original, 'Progress or statistics changed')
        after = inspect(port, 'INFO')
        keys = 'sd counts active unit saved seen volume dark light hpvol'.split()
        require(all(initial[k] == after[k] for k in keys), 'Book or settings changed')
    probe = 'four parent-center screens' if args.parent_only else 'ten trial rounds'
    if args.ui_only:
        probe = 'nineteen UI screens'
    print('Verified ' + probe + ' and restored state.')


if __name__ == '__main__':
    main()
