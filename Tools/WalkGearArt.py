"""Draw the field bag icons and Japanese economics book. Synthesize a paired brass chime."""
from pathlib import Path
from math import sin,cos,pi,exp
from PIL import Image,ImageDraw,ImageFont
import numpy as np
import wave

root=Path(__file__).resolve().parents[1]
out=root/'Content/AnzuData/Media/Gear'
out.mkdir(parents=True,exist_ok=True)
def sheet(w,h,col):
    global img,d
    img=Image.new('RGBA',(w,h),col)
    d=ImageDraw.Draw(img)
def emit(name):
    img.save(out/(name+'.png'))
def label(x,y,text,size,c,font='msmincho.ttc',anchor='mm'):
    d.text((x,y),text,fill=c,font=ImageFont.truetype('C:/Windows/Fonts/'+font,size),anchor=anchor)
def dot(x,y,r,c,line=None,t=1):
    d.ellipse((x-r,y-r,x+r,y+r),fill=c,outline=line,width=t)
def box(x,y,w,h,r,c,line=None,t=1):
    d.rounded_rectangle((x,y,x+w,y+h),radius=r,fill=c,outline=line,width=t)

paper='#fffdf7'
forest='#233c30'
amber='#ffad0e'
for back in (False,True):
    sheet(768,1024,paper)
    for i in range(1024):
        k=(i/1024)**2
        d.line((0,i,768,i),(255,254-int(k*35),251-int(k*52)))
    for x,y,hue in [(460,269,'#ffe5a7'),(585,268,'#f78685'),(454,397,'#d2ff9b'),(589,391,'#ff975b'),(492,529,'#d3d7d2'),(620,522,'#ffab73')]:
        layer=Image.new('RGBA',img.size)
        ImageDraw.Draw(layer).ellipse((x-126,y-126,x+126,y+126),fill=hue+'83')
        img.alpha_composite(layer)
    d.rectangle((0,791,768,1024),fill=amber)
    d.rectangle((12,0,26,1024),fill='#11796f')
    if not back:
        d.rectangle((34,38,303,125),fill='#119fe8')
        label(168,81,'精 選',68,'white','msgothic.ttc')
        for i,c in enumerate('経済学'):
            label(168,237+196*i,c,200,forest)
        label(594,85,'新訂版',38,'#b18b63')
        label(385,858,'この一冊で全体がわかる',44,'white','msgothic.ttc')
        label(385,917,'基礎から学ぶ経済学の決定版',44,'white','msgothic.ttc')
        label(384,988,'経 済 学 研 究 会 編',24,'white')
    else:
        label(80,125,'精選　経済学',59,forest,anchor='lm')
        for i,s in enumerate(['市場と価格の仕組み','消費者と生産者の行動','国民所得の決定','貨幣と金融政策','国際経済の基礎']):
            label(85,246+74*i,str(i+1)+'    '+s,33,forest,anchor='lm')
        d.rectangle((460,833,707,953),fill='white')
        for i in range(63):
            x=479+i*3.3
            d.line((x,849,x,936),forest,1+(i*5%7)%3)
    emit('back' if back else 'cover')
for i in (0,1):
    sheet(768,1024,'#fff9e9')
    label(65,63,'精選  経済学     /     第三章',25,forest,anchor='lm')
    d.line((65,99,703,99),'#41858c',3)
    label(65,157,['需要と供給の関係','市場の均衡と価格'][i],54,forest,anchor='lm')
    for j in range(18):
        if 5<=j<=12: continue
        for k in range(28-(j%4==3)*8):
            x=70+22*k;y=227+39*j
            d.rectangle((x,y,x+15,y+16),outline='#777264',width=3)
            d.line((x,y+5,x+15,y+11),'#777264',3)
    for k in range(7):
        y=451+k*41
        d.line((115,y,650,y),'#dbd5bf',2)
    d.line((116,436,116,713,665,713),forest,5)
    d.line((138,466,590,681),'#198e96',8)
    d.line((134,680,603,456),'#dc8749',8)
    if i: d.line((187,687,656,463),'#dcba57',5)
    dot(358,570,10,forest)
    label(384,970,str(74+i),25,forest)
    emit('page'+str(i))

sheet(1560,870,(0,0,0,0))
box(12,22,1536,841,58,'#27180e4d')
box(4,4,1536,840,57,'#fff9ec','#dbb97e',4)
box(17,17,1510,814,45,None,'#e8d4a8',2)
d.line((80,201,1460,201),'#dbc8a0',3)
for i in range(0,1360,21):
    d.line((82+i,641,92+i,641),'#d9c79e',3)
for x in [92,113,134]:
    dot(x,93+(x%5)*5,8,'#85a441')
emit('paper')
for name,tint,edge in [('slot','#fffefd','#ebdec5'),('focus','#fff6d9','#e0a450'),('chosen','#f3f8da','#8ba148')]:
    sheet(340,387,(0,0,0,0))
    box(3,3,333,379,36,tint,edge,5 if name!='slot' else 3)
    emit(name)
for item in ('torch','clover','bell','wand'):
    sheet(420,420,(0,0,0,0))
    ink='#4c4439'
    gold='#ffbc4e'
    dark='#ae6529'
    if item=='torch':
        d.polygon([(200,93),(236,161),(387,137),(309,6)],fill='#ffe493aa')
        box(134,154,95,218,20,'#245454',ink,7)
        box(147,171,20,180,8,'#58958d')
        for y in (281,299,317,346):
            d.line((140,y,222,y),ink,6)
        dot(184,224,20,ink);dot(184,224,13,gold)
        d.polygon([(104,93),(259,93),(229,172),(135,172)],fill='#337878',outline=ink,width=6)
        box(97,54,169,61,15,gold,ink,7)
        d.ellipse((98,29,265,91),'#fffadb',ink,7)
        d.ellipse((122,42,242,80),'#ffe590')
        img=img.rotate(-32,resample=Image.Resampling.BICUBIC)
    if item=='clover':
        d.arc((58,111,245,385),-69,75,'#356246',13)
        for j in range(4):
            a=j*pi/2+.45
            def leaf(x,y): return (202+x*cos(a)-y*sin(a),185+x*sin(a)+y*cos(a))
            pts=[leaf(92+5*(13*cos(t)-5*cos(2*t)-2*cos(3*t)-cos(4*t)),5*sin(t)**3*16) for t in np.linspace(0,2*pi,100)]
            d.polygon(pts,['#62aa62','#a5c557','#90c44b','#42a275'][j],outline='#276548',width=5)
            d.line([leaf(5,0),leaf(98,0)],'#e3ef95',6)
            for s in [-1,1]: d.line([leaf(45,0),leaf(88,40*s)],'#d6e984',4)
        dot(202,185,11,'#ffce5d')
    if item=='bell':
        box(180,34,60,174,20,'#89462d',ink,6)
        dot(210,51,35,gold,ink,7)
        dot(210,329,35,dark,ink,6)
        pts=[(98,307),(125,263),(140,194),(172,159),(248,159),(280,194),(295,263),(322,307)]
        d.polygon(pts,gold,ink,7)
        d.polygon([(145,295),(172,192),(197,185),(180,293)],'#fff1a9')
        box(81,291,258,39,16,'#e58e34',ink,6)
        for s in [-1,1]: d.polygon([(210,152),(210+s*71,111),(210+s*78,171)],'#e86a5b',ink,5)
        dot(210,149,19,'#af4334')
        img=img.rotate(-16,resample=Image.Resampling.BICUBIC)
    if item=='wand':
        d.line((112,349,232,157),ink,27)
        d.line((112,349,232,157),'#e87079',16)
        d.line((112,349,169,258),'#ae5156',44);d.line((112,349,169,258),'#ff9390',33)
        dot(237,149,84,'#c8edff72',ink,21);dot(237,149,79,None,'#ef8091',11)
        for x,y,r in [(96,112,37),(333,273,49),(254,331,22),(324,63,25),(234,156,55)]:
            dot(x,y,r,'#95e6ff59','#56a9bc',4)
            d.arc((x-r+7,y-r+7,x+r-7,y+r-7),188,287,'white',7)
            d.arc((x-r+6,y-r+6,x+r-6,y+r-6),12,105,'#f3afca',5)
    emit(item)
rate=44100
time=np.arange(int(rate*1.46))/rate
y=np.zeros(time.shape)
for delay,hz,level in [(0,1324,.125),(.173,1582,.088)]:
    t=np.maximum(time-delay,0.)
    for ratio,gain,decay in [(1,1,4.6),(1.008,.55,6),(2.55,.34,9),(4.27,.17,17)]:
        y+=np.sin(t*2*pi*hz*ratio)*level*gain*np.exp(-decay*t)*np.minimum(1,t*720)
with wave.open(str(root/'Art/Sound/gearbell.wav'),'wb') as w:
    w.setparams((1,2,rate,0,'NONE','NONE'))
    w.writeframes((y*32767).astype('<i2').tobytes())
