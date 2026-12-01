#!/usr/bin/env python3
"""Capture real ESP32 rendering for visual QA. No game state is saved."""
from pathlib import Path
import subprocess
import sys
from PIL import Image, ImageDraw

root=Path(__file__).resolve().parents[1]
folder=root/'previews'
folder.mkdir(exist_ok=True)
names=['Gatto','Cagnolino','Coniglio','Volpe','Panda','Draghetto','Pinguino','Gufetto','Dinosauro','Axolotl']
def capture(key,values):
    target=folder/(key+'.ppm')
    subprocess.run([sys.executable,str(root/'scripts/serial_check.py'),'--preview',values,'--capture',str(target)],check=True,stdout=subprocess.DEVNULL)
    im=Image.open(target).convert('RGB')
    im.save(folder/(key+'.png'))
    return im

sheet=Image.new('RGB',(5*240,2*350),'#f4f1e9')
d=ImageDraw.Draw(sheet)
for kind,name in enumerate(names):
    im=capture(f'species-{kind}',f'{kind},0,0,2500')
    x=(kind%5)*240;y=(kind//5)*350
    sheet.paste(im,(x,y));d.text((x+12,y+326),name,fill='#233043')
    print('Checked '+name,flush=True)
sheet.save(folder/'creatures-gallery.png')

sheet=Image.new('RGB',(4*240,4*350),'#f4f1e9')
d=ImageDraw.Draw(sheet)
for row,(activity,label,kind) in enumerate([(1,'Pappa',3),(2,'Bagno',9),(3,'Nanna',2),(4,'Cura',5)]):
    for variant in range(4):
        im=capture(f'action-{activity}-{variant}',f'{kind},{activity},{variant},2100')
        x=variant*240;y=row*350
        sheet.paste(im,(x,y));d.text((x+12,y+326),f'{label}: variante {variant+1}',fill='#233043')
    print('Checked four variants: '+label,flush=True)
sheet.save(folder/'activities-gallery.png')

frames=[]
for phase in [100,450,800,1150,1500,1850,2200,2550,2900,3250]:
    im=capture(f'bath-frame-{phase}',f'9,2,2,{phase}')
    frames.append(im.resize((480,640),Image.Resampling.NEAREST))
frames[0].save(folder/'bath-animation.gif',save_all=True,append_images=frames[1:],duration=350,loop=0)
print('Animation frames captured',flush=True)
