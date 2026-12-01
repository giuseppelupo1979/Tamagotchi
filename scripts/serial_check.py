#!/usr/bin/env python3
"""macOS/Linux USB diagnostics using only Python standard libraries."""
import argparse
import os
import select
import struct
import termios
import time
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument('--port', default='/dev/cu.usbserial-2140')
parser.add_argument('--capture', type=Path)
parser.add_argument('--screen', choices=['menu','restart','food','network','info'])
parser.add_argument('--tea-preview', help='species,step,style,phase_ms; render without saving')
parser.add_argument('--tap', help='x,y: inject one local touch for USB diagnostics')
parser.add_argument('--self-test', action='store_true')
parser.add_argument('--preview', help='species,activity,variant,phase_ms; render without saving')
args = parser.parse_args()
if (args.preview or args.tea_preview or args.screen) and not args.capture:
    parser.error('--preview requires --capture')
fd = os.open(args.port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
try:
    config = termios.tcgetattr(fd)
    config[0] = config[1] = config[3] = 0
    config[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
    config[4] = config[5] = termios.B115200
    config[6][termios.VMIN] = 0
    config[6][termios.VTIME] = 0
    termios.tcsetattr(fd, termios.TCSANOW, config)
    termios.tcflush(fd, termios.TCIFLUSH)
    command = b'S' if args.capture else b'?'
    if args.screen:
        command = {'menu':b'M','restart':b'C','food':b'F','network':b'N','info':b'I'}[args.screen]
    if args.self_test:
        command = b'T'
    if args.preview or args.tea_preview:
        values = [int(value) for value in (args.preview or args.tea_preview).split(',')]
        if len(values) != 4:
            raise ValueError('Preview needs four integers')
        command = (('Q ' if args.tea_preview else 'P ') + ' '.join(map(str, values)) + '\n').encode()
    if args.tap:
        x,y=map(int,args.tap.split(','));assert 0<=x<240 and 0<=y<320
        command=f'L {x} {y}\n'.encode()+command
    os.write(fd, command)
    received = bytearray()
    deadline = time.monotonic() + (40 if args.capture else 5)
    while time.monotonic() < deadline:
        ready, _, _ = select.select([fd], [], [], 0.2)
        if ready:
            received.extend(os.read(fd, 65536))
            if args.capture and b'\nFRAME_END\n' in received:
                break
    if args.capture:
        marker = b'FRAME_RLE\n240 320\n'
        if marker not in received:
            raise RuntimeError('No framebuffer received')
        frame = received.split(marker, 1)[1]
        header = b'P6\n240 320\n255\n'
        pixels = bytearray()
        offset = 0
        while len(pixels) < 240 * 320 * 3 and offset + 4 <= len(frame):
            count, color = struct.unpack_from('<HH', frame, offset)
            offset += 4
            if not count or len(pixels) + count * 3 > 240 * 320 * 3:
                raise RuntimeError('Invalid framebuffer run')
            pixel = bytes((((color >> 11) & 31) * 255 // 31,
                           ((color >> 5) & 63) * 255 // 63,
                           (color & 31) * 255 // 31))
            pixels.extend(pixel * count)
        if len(pixels) != 240 * 320 * 3:
            raise RuntimeError('Incomplete framebuffer')
        args.capture.write_bytes(header + pixels)
        print(f'Framebuffer saved: {args.capture}')
    else:
        result = received.decode('utf-8', errors='replace')
        print(result)
        if args.self_test:
            if 'UI TEST OK' not in result:
                raise RuntimeError('UI self-test did not pass')
        elif 'TAMAGOTCHI' not in result or 'ready;' not in result:
            raise RuntimeError('Firmware did not report ready')
finally:
    os.close(fd)
