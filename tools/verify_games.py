"""Repeat the Tab5 3.0.1 game probes without installing anything.

Start at the Word Isle home screen. Use the matching sample books on the SD card.
By default the ten isolated trial rounds return counters only. --frames DIR
requests 18 sampled trial frames and creates a new output directory. No page
from the active student's session can be captured through the PLAY command.
"""
import argparse
from pathlib import Path
import struct
import time
import zlib

from sync import connect, response

GAMES = ('flip', 'boat', 'fish', 'pairs', 'beacon')


def require(condition, message):
    if not condition:
        raise ValueError(message)


def fields(line):
    return dict(item.split('=', 1) for item in line.split()[2:] if '=' in item)


def inspect(port, name):
    port.write(('WI2 ' + name + '\n').encode('ascii'))
    line = response(port, 40, quiet=True)
    require(line.startswith('WI2 ' + name + ' '), 'Unexpected reply')
    return fields(line)


def state(port):
    record = inspect(port, 'STATE')
    require(record['course'] == record['pass'] == '1', 'Course or progress file did not validate')
    return tuple(record[k] for k in ('id', 'profile', 'seq', 'file', 'memory', 'stats', 'build'))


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


def play(port, kind, dark, frames):
    stages = ['play']
    if kind == 0:
        stages = ['center', 'games', 'play']
    elif kind == 4:
        stages += ['result', 'island']
    if frames is None:
        stages = []
    port.write(f'WI2 PLAY {kind} {dark} {int(frames is not None)}\n'.encode())
    end = time.monotonic() + 180
    while time.monotonic() < end:
        line = port.readline().decode('ascii', 'replace').strip()
        if line.startswith('SHOT '):
            _, stage, size, checksum = line.split()
            n = int(size)
            require(stages and stages.pop(0) == stage and 0 < n <= 640*360*4 and n % 4 == 0,
                    'Unexpected display frame')
            data = bytearray()
            while len(data) < n and time.monotonic() < end:
                data.extend(port.read(min(n-len(data), 8192)))
            require(len(data) == n and zlib.crc32(data) == int(checksum, 16), 'Frame checksum')
            name = GAMES[kind] if stage == 'play' else stage
            (frames / (name + ('-dark' if dark else '') + '.png')).write_bytes(screen_png(data))
        elif line.startswith('WI2 ERROR') or 'panic' in line.lower():
            raise RuntimeError(line)
        elif line.startswith('WI2 PLAY '):
            print(line, flush=True)
            f = fields(line)
            require(not stages and f['pass'] == f['state'] == '1', 'Device probe failed')
            require((int(f['kind']), int(f['dark'])) == (kind, dark), 'Out-of-order reply')
            require(int(f['stars']) + dark == int(f['words']) > 0, 'Incorrect score')
            require(int(f['missed']) == 0 and int(f['pixels']) == 630*int(f['frames']) > 0,
                    'Display mismatch')
            return
    raise TimeoutError('Game did not complete')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--port')
    parser.add_argument('--frames', type=Path, help='New directory for trial screenshots')
    args = parser.parse_args()
    with connect(args.port) as port:
        initial = inspect(port, 'INFO')
        original = state(port)
        if args.frames is not None:
            args.frames.mkdir(parents=True, exist_ok=False)
        for i in range(len(GAMES)):
            for dark in (0, 1):
                play(port, i, dark, args.frames)
                require(state(port) == original, 'Progress or statistics changed')
        after = inspect(port, 'INFO')
        keys = 'sd counts active unit saved seen volume dark light hpvol'.split()
        require(all(initial[k] == after[k] for k in keys), 'Book or settings changed')
    print('Verified ten trial rounds and restored state.')


if __name__ == '__main__':
    main()
