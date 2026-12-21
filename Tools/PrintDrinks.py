from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import math, random

out=Path(__file__).resolve().parents[1]/'Art/Surfaces'
out.mkdir(exist_ok=True,parents=True)
im=Image.new('RGB',(2048,2048),'#f6f1e2')
d=ImageDraw.Draw(im)
rng=random.Random(1118)
def lettering(x,y,s,h,ink='white',face='meiryob.ttc',anchor='mm'):
    d.text((x,y),s,anchor=anchor,fill=ink,font=ImageFont.truetype('C:/Windows/Fonts/'+face,h))

items=[
('潮風','BLUE SODA','#076b94','#0b344f','#b5f3e9'),
('珈琲','BLUFF ROAST','#311e19','#140f13','#e6b878'),
('蜜柑','MIKAN 100','#f58315','#da3c17','#fff3a7'),
('静岡茶','SENCHA','#567632','#173224','#ebe597'),
('山手','NATURAL WATER','#7dcfea','#1958a3','#fdfdfd'),
('檸檬','LEMON FIZZ','#ffd530','#f79b14','#215235'),
('紅茶','MILK TEA','#b42c32','#611434','#ffe3ab'),
('黒','BLACK COFFEE','#242731','#080910','#fff5e3'),
('白桃','PEACH NECTAR','#ef7b93','#c72755','#fff0cf'),
('ラムネ','RAMUNE','#08a7b2','#007399','#fffed6'),
('焙茶','HOJICHA','#ad5725','#4e1f10','#ffe5bf'),
('炭酸','SPARKLING','#424fa7','#11293f','#dcfffc')]
for i,(jp,en,a,b,c) in enumerate(items):
    x,y=i%4*512,i//4*512
    d.rectangle((x,y,x+511,y+511),fill=a)
    for k in range(3):
        pts=[(x+j,y+330+k*36+38*math.sin(j*.012+k*1.1+i)) for j in range(512)]
        d.polygon(pts+[(x+511,y+511),(x,y+511)],fill=[b,c,b][k])
    for n in range(34):
        u=x+rng.randint(11,501)
        v=y+rng.randint(14,324)
        r=rng.randint(2,9)
        if abs(u-x-256)>134 or v-y<82:
            d.ellipse((u-r,v-r,u+r,v+r),outline=c,width=2)
    lettering(x+256,y+60,'Y A M A T E',20,c,'arialbd.ttf')
    d.ellipse((x+112,y+80,x+400,y+324),fill=b,outline=c,width=5)
    lettering(x+256,y+170,jp,77 if len(jp)==3 else 96,c,'BIZ-UDMinchoM.ttc')
    lettering(x+256,y+246,en,24,c,'arialbd.ttf')
    lettering(x+256,y+447,'横浜  •  山手',22,c)
    lettering(x+256,y+480,'350 mL     YOKOHAMA',16,c,'arialbd.ttf')
    for p in (10,20,502):
        d.line((x,y+p,x+511,y+p),fill=c,width=4)
def rect(x,y,w,h,col):
    d.rectangle((x,y,x+w-1,y+h-1),fill=col)
navy='#10273a'
rect(0,1536,1024,288,'#fcf9ee')
for i in range(4):
    a=i*math.pi/2+math.pi/4
    u,v=143+56*math.cos(a),1680+56*math.sin(a)
    d.ellipse((u-36,v-36,u+36,v+36),fill=['#007675','#20a389'][i%2])
lettering(588,1643,'YAMATE',129,navy,'arialbd.ttf')
lettering(586,1761,'横 浜  山 手   ド リ ン ク',46,'#027665')
rect(0,1824,1024,224,navy)
lettering(512,1903,'▽   商 品 取 出 口   ▽',74)
lettering(512,1991,'P U S H      ・      P I C K    U P',40,'#7de2e1','arialbd.ttf')
for i in range(4):
    x=1024+i*256
    rect(x,1536,256,112,'#fff9ed')
    lettering(x+128,1595,['¥120','¥140','¥160','¥150'][i],94,navy,'arialbd.ttf')
    rect(x,1648,256,88,'#0379d4' if i<2 else '#e33718')
    lettering(x+128,1693,'つめた～い' if i<2 else 'あったかい',43)
rect(1024,1736,512,150,'#081c21')
lettering(1280,1812,'販売中   ¥  0',71,'#70ffb3')
rect(1536,1736,512,150,'#263137')
lettering(1792,1812,'1000円  ▲',74)
rect(1024,1886,512,162,'#ffd745')
lettering(1280,1967,'おつり・返却',68,navy)
rect(1536,1886,512,162,'#f9eee4')
lettering(1792,1931,'硬貨投入口',54,navy)
lettering(1792,2000,'10   50   100   500',43,navy)
im.save(out/'YamateDrinks.png')
