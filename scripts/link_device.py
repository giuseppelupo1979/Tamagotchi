#!/usr/bin/env python3
"""Provision the downloaded PRIVATE account credential over USB, never in a shell argument."""
import argparse,json,os,sys,time
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
parser=argparse.ArgumentParser(description='Collega ESP32 alla partita online. Installa prima firmware 5 e configura il Wi-Fi.')
parser.add_argument('--port',required=True,help='Es. /dev/cu.usbserial-2140')
parser.add_argument('--credentials',required=True,help='File PRIVATO scaricato dal tuo account')
parser.add_argument('--confirm-replace-local-game',action='store_true')
a=parser.parse_args()
if not a.confirm_replace_local_game:parser.error('Il primo collegamento carica la partita online e conserva quella locale nei backup web. Conferma con --confirm-replace-local-game.')
c=json.loads(Path(a.credentials).read_text())
if c.get('format')!='tamagotchi-device-v5' or not isinstance(c.get('id'),str) or not isinstance(c.get('key'),str) or '\n' in c['id']+c['key']:sys.exit('Credenziale non valida')
# Match the firmware serial K command, using pyserial for cross-platform installation.
try:import serial
except ImportError:sys.exit('Installa pyserial: python3 -m pip install pyserial')
with serial.Serial(a.port,115200,timeout=1) as port:
    port.dtr=False
    port.rts=False
    time.sleep(2)
    port.reset_input_buffer()
    port.write(('K'+c['id']+' '+c['key']+'\n').encode())
    deadline=time.monotonic()+8
    while time.monotonic()<deadline:
        if b'Provisioned.' in port.readline():
            print('Credenziale salvata. ESP32 si riavvia e carica la partita online.');break
    else:sys.exit('Nessuna conferma ricevuta. Verifica porta USB e firmware.')
