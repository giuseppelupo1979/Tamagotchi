#!/usr/bin/env python3
"""Verify that a controlled ESP32 hardware reset restores the saved pets."""
import argparse
import fcntl
import os
from pathlib import Path
import re
import select
import struct
import termios
import time

parser=argparse.ArgumentParser()
parser.add_argument('--output',type=Path,default=Path('previews/v3-restart-check.txt'))
args=parser.parse_args()
fd=os.open('/dev/cu.usbserial-2140',os.O_RDWR|os.O_NOCTTY|os.O_NONBLOCK)
try:
    attrs=termios.tcgetattr(fd)
    attrs[0]=attrs[1]=attrs[3]=0
    attrs[2]=termios.CS8|termios.CREAD|termios.CLOCAL
    attrs[4]=attrs[5]=termios.B115200
    termios.tcsetattr(fd,termios.TCSANOW,attrs)
    def status(timeout=12):
        output=bytearray()
        deadline=time.monotonic()+timeout
        while time.monotonic()<deadline:
            if select.select([fd],[],[],.1)[0]:
                output.extend(os.read(fd,8192))
                value=output.decode(errors='replace')
                header=re.search(r'TAMAGOTCHI v?[345](?:\.\d+)* ready;[^\n]*selected=(\d+);[^\n]*',value)
                pets=re.findall(r'^pet=[12] [^\n]*\n',value,re.M)
                if header and len(pets)>=2:
                    return header.group(1),[line.strip() for line in pets[:2]],value
        raise RuntimeError('No complete firmware diagnostic response: '+output.decode(errors='replace'))
    termios.tcflush(fd,termios.TCIFLUSH)
    os.write(fd,b'?')
    before=status()
    fcntl.ioctl(fd,termios.TIOCMBIC,struct.pack('I',termios.TIOCM_DTR))
    fcntl.ioctl(fd,termios.TIOCMBIS,struct.pack('I',termios.TIOCM_RTS))
    time.sleep(.15)
    fcntl.ioctl(fd,termios.TIOCMBIC,struct.pack('I',termios.TIOCM_RTS))
    after=status()
    log='BEFORE RESET\n'+before[2]+'\nAFTER RESET\n'+after[2]
    args.output.write_text(log)
    assert before[0]==after[0], 'Selected profile changed'
    assert before[1]==after[1], f'Pet parameters changed; inspect {args.output}'
    print('PASS: selected profile and every reported parameter of both pets restored unchanged')
    print('\n'.join(after[1]))
finally:
    os.close(fd)
