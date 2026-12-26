"""Static instrument faces, rendered at build time. No graphics loop on the HU."""
from PIL import Image, ImageDraw, ImageFont
from math import sin, cos, radians
from pathlib import Path
import os

TABS = ['Sport', 'Temperatures', 'G-Force', 'Vehicle']
LABELS = [
    ['Speed','Engine speed','Accelerator','Throttle','Engine load','Manifold'],
    ['Oil','Coolant','Transmission','Intake air','Outside',''],
    ['Longitudinal','Peak acceleration','Peak braking','Speed','',''],
    ['Fuel level','Module voltage','Fuel rate','Air pressure','Air flow','Speed']
]
ACCENT = '#ff873b'
WHITE = '#f4f6fa'
MUTED = '#b7c3d1'


def font(size, bold=False):
    default = 'C:/Windows/Fonts/seguisb.ttf' if bold else 'C:/Windows/Fonts/segoeui.ttf'
    return ImageFont.truetype(os.getenv('VM_BOLD' if bold else 'VM_FONT', default),size)


def dial(level, signed=False):
    scale=3
    im=Image.new('RGBA',(360,360))
    d=ImageDraw.Draw(im)
    def xy(angle,r):
        return (180+scale*r*cos(radians(angle)),180+scale*r*sin(radians(angle)))
    d.arc((25,25,335,335),130,410,'#303a45',21)
    for k in range(51):
        a=130+k*5.6
        lit=level>=0 and (min(25,level)<=k<=max(25,level) if signed else k<level)
        if lit:
            d.arc((25,25,335,335),a-2,a+3,'#ff934a' if k<42 else '#ff5b37',21)
        if k%5==0:
            d.line([xy(a,39),xy(a,44)],'#8392a4',4)
    if level>=0:
        a=130+level*5.6
        d.polygon([xy(a,52),xy(a-91,3),xy(a+91,3)],WHITE)
        d.ellipse((159,159,201,201),'#d7e1ea')
        d.ellipse((167,167,193,193),'#283342')
    if signed:
        d.text((180,282),'−   0   +',font=font(37,True),anchor='mm',fill=MUTED)
    return im.resize((120,120),Image.Resampling.LANCZOS)


def face(page):
    im=Image.new('RGB',(1164,308),'#0a0e14')
    d=ImageDraw.Draw(im)
    for y in range(308):
        k=int(13*(1-y/308))
        d.line((0,y,1163,y),fill=(7+k,11+k,16+k))
    d.line((0,0,1163,0),'#4a535d')
    d.rectangle((291*page+9,0,291*page+281,3),ACCENT)
    d.line((20,154,1144,154),'#303741')
    for x in (388,776):
        d.line((x,25,x,130),'#303741')
        if page!=2 or x==388:
            d.line((x,178,x,282),'#303741')
    for i,title in enumerate(LABELS[page]):
        x,y=388*(i%3),154*(i//3)
        if title:
            d.text((x+146,y+32),title,font=font(24),fill=MUTED)
    if page==1:
        d.text((820,190),'°C',font=font(54,True),fill=ACCENT)
        d.text((915,214),'Celsius',font=font(25),fill=MUTED)
    if page==2:
        for x,t in ((414,'Braking'),(729,'0 g'),(981,'Acceleration')):
            d.text((x,185),t,font=font(21),fill=MUTED)
    return im


def strip(level):
    im=Image.new('RGBA',(710,40))
    d=ImageDraw.Draw(im)
    for k in range(51):
        x=k*14
        lit=level>=0 and min(25,level)<=k<=max(25,level)
        d.rectangle((x,8,x+9,30),ACCENT if lit else '#374451')
    d.rectangle((353,0,356,38),WHITE)
    return im


def preview(dest):
    examples=[['82 km/h','3240 rpm','44 %','39 %','64 %','128 kPa'],
              ['98 °C','93 °C','81 °C','35 °C','17 °C',''],
              ['+0.32 g','0.56 g','0.74 g','82 km/h','',''],
              ['67 %','14.2 V','8.6 L/h','101 kPa','24.8 g/s','82 km/h']]
    levels=[[16,20,22,19,32,21],[33,32,28,18,23,0],[30,19,25,16,0,0],[34,36,4,39,3,16]]
    sheet=Image.new('RGB',(1200,4*480),'#070a0f')
    d=ImageDraw.Draw(sheet)
    for page in range(4):
        y=480*page
        for i,title in enumerate(TABS):
            d.text((163+291*i,y+37),title,font=font(29,True),anchor='mm',
                   fill=ACCENT if page==i else WHITE)
        sheet.paste(face(page),(18,y+68))
        for i,v in enumerate(examples[page]):
            if not v: continue
            x,top=18+388*(i%3),y+68+154*(i//3)
            gauge=dial(levels[page][i],page==2 and i==0)
            sheet.paste(gauge,(x+13,top+18),gauge)
            d.text((x+146,top+65),v,font=font(34,True),fill=WHITE)
        if page==2:
            indicator=strip(30)
            sheet.paste(indicator,(432,y+299),indicator)
        d.text((44,y+391),TABS[page]+('  /  Estimated from speed' if page==2 else ''),
               font=font(23),fill=MUTED)
        d.text((1157,y+391),'PREVIEW',anchor='ra',font=font(20,True),fill='#8694a4')
    sheet.resize((840,1344),Image.Resampling.LANCZOS).save(dest)


if __name__=='__main__':
    preview(Path(__file__).resolve().parents[1]/'dist/vehicle-monitor/preview.png')
