# Gera icons.h: icones proprios, brancos com contorno preto (o mod pinta de vermelho)
from PIL import Image, ImageDraw, ImageFilter, ImageChops
S=64;K=8
def new(): return Image.new('L',(S*K,S*K),0)
def P(d,pts,f=255): d.polygon([(x*K,y*K) for x,y in pts],fill=f)
def E(d,a,b,c,e,f=255): d.ellipse((a*K,b*K,c*K,e*K),fill=f)
def R(d,a,b,c,e,r=0,f=255): d.rounded_rectangle((a*K,b*K,c*K,e*K),r*K,fill=f)
def shirt():
    i=new();d=ImageDraw.Draw(i)
    P(d,[(23,9),(41,9),(50,13),(60,28),(50,35),(46,30),(46,56),(18,56),(18,30),(14,35),(4,28),(14,13)])
    E(d,24,1,40,17,0); return i
def face():
    i=new();d=ImageDraw.Draw(i)
    E(d,19,6,45,40); P(d,[(26,34),(38,34),(38,46),(26,46)])
    d.pieslice((8*K,42*K,56*K,78*K),180,360,fill=255); d.rectangle((0,58*K,S*K,S*K),fill=0)
    return i
def gun():
    i=new();d=ImageDraw.Draw(i)
    R(d,5,17,59,29,2); P(d,[(9,29),(46,29),(46,33),(9,33)]); P(d,[(9,30),(23,30),(19,53),(5,53)])
    R(d,20,28,36,42,5); R(d,24,32,32,38,3,0); P(d,[(53,13),(57,13),(57,18),(53,18)]); return i
def car():
    i=new();d=ImageDraw.Draw(i)
    P(d,[(18,12),(46,12),(54,30),(10,30)]); R(d,6,28,58,48,5); R(d,9,44,19,56,2); R(d,45,44,55,56,2)
    P(d,[(21,16),(43,16),(48,28),(16,28)],0); E(d,11,33,20,41,0); E(d,44,33,53,41,0); R(d,25,38,39,42,1,0); return i
def mate(): # duas pessoas
    i=new();d=ImageDraw.Draw(i)
    E(d,36,8,54,30); d.pieslice((27*K,33*K,63*K,81*K),180,360,fill=255)
    E(d,7,11,33,43,0); d.pieslice((-3*K,37*K,43*K,93*K),180,360,fill=0)
    E(d,10,14,30,38); d.pieslice((1*K,41*K,39*K,89*K),180,360,fill=255); d.rectangle((0,58*K,S*K,S*K),fill=0)
    return i
out=[]
for f in (shirt,face,gun,car,mate): # ordem: CLOTHES, FACE, WEAPON, SEEN_CAR, PARTNER
    g=f(); g=g.crop(g.getbbox()); q=(S-8)/max(g.size); m=g.resize((round(g.width*q),round(g.height*q)),Image.LANCZOS); c=Image.new('L',(S,S),0); c.paste(m,((S-m.width)//2,(S-m.height)//2))
    edge=c.filter(ImageFilter.MaxFilter(5)).filter(ImageFilter.GaussianBlur(.7))
    a=ImageChops.lighter(c,edge); lum=Image.new('L',(S,S)); 
    lum.putdata([min(255,x*255//y) if y else 0 for x,y in zip(c.getdata(),a.getdata())]); out.append((lum,a))
with open('icons.h','w') as h:
    h.write('// Gerado por icons.py: {brilho, opacidade}\n#pragma once\n#include <cstdint>\nenum { ICON_SIZE = %d };\nstatic const uint8_t ICON_DATA[5][ICON_SIZE * ICON_SIZE][2] = {\n'%S)
    for l,a in out: h.write('{'+','.join('{%d,%d}'%p for p in zip(l.getdata(),a.getdata()))+'},\n')
    h.write('};\n')
# previa: 1080p, escala 0.8, sobre fundos claro e escuro
W=Image.new('RGB',(900,420),(120,150,175)); ImageDraw.Draw(W).rectangle((450,0,900,420),fill=(45,45,50))
for bx in(0,450):
    for y,z in((30,96),(200,39)):
        for j,n in enumerate((4,1,0,3,2)):
            l,a=out[n]; col=Image.merge('RGB',[l.point(lambda v,c=c:v*c//255) for c in(225,30,35)])
            W.paste(col.resize((z,z),Image.LANCZOS),(bx+20+int(j*z*1.08),y),a.resize((z,z),Image.LANCZOS))
W.save('previa.png')
