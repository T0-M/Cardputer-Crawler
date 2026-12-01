import numpy as np
from PIL import Image, ImageDraw
from hd import *
import sprites as S
import scenes as SC
SW,SH=320,170
PARCH=[INK,(150,120,84),(186,156,112),(214,190,146),(232,214,176)]
INKC=(40,26,18); REDINK=(150,36,24)
def parchment(w,h,seed=1):
    Yp,Xp=np.mgrid[0:h,0:w]
    l=0.66+0.22*(fbm(Xp*0.05+seed,Yp*0.05,4)-0.5)+0.08*(np.random.default_rng(seed).random((h,w))-0.5)
    # darker edges
    e=np.minimum(np.minimum(Xp,w-1-Xp),np.minimum(Yp,h-1-Yp))
    l-=np.clip((8-e)/8,0,1)*0.3
    b=Buf(w,h); b.lum=l; b.mat[:]='p'; b.oid[:]=0
    return Image.fromarray(dither(b,{'p':PARCH},ink_edges=False))
def dim(img,f=0.35):
    a=np.asarray(img).astype(float)*f; return Image.fromarray(a.astype(np.uint8))

# ---------- inventory ----------
def inventory():
    base=dim(SC.corridor())
    d=ImageDraw.Draw(base)
    x0,y0,x1,y1=60,0,319,169
    d.rectangle([x0,y0,x1,y1],fill=INK); d.line([x0,0,x0,169],fill=(120,100,80))
    lines=[('Weapons',None),('a','a +1 long sword (weapon in hand)'),('b','4 daggers (in quiver)'),
           ('Armor',None),('c','an uncursed ring mail (being worn)'),('d','a dented pot (on head)'),
           ('Comestibles',None),('e','2 food rations'),('f','a jackal corpse'),
           ('Scrolls',None),('g','a scroll labeled VELOX NEB'),
           ('Potions',None),('h','a murky potion'),('i','2 holy waters'),
           ('Wands',None),('j','an oak wand')]
    y=1
    d.text((x0+4,y),'Inventory   12/52 wt   Burdened',font=FONT,fill=GOLD); y+=11
    for k,t in lines:
        if t is None:
            d.text((x0+4,y),k,font=FONT,fill=(170,140,100)); 
            for xx in range(x0+4+len(k)*5+4,x1-4,2): d.point((xx,y+5),fill=(90,70,50))
            y+=9
        else:
            d.text((x0+10,y),k+' - '+t,font=FONT,fill=TXT); y+=9
    d.text((x0+4,160),'(1 of 2)  space:more  a-z:select  Esc',font=FONT,fill=DIM)
    return base
# ---------- full map ----------
LEVEL=[
"                                                            ",
"   -------                         ----------               ",
"   |.....|          ###############+........|               ",
"   |..<..+##########                |....!...|     -------   ",
"   |.....|                          |........+#####+.....|   ",
"   ---.---                          ---+------     |..>..|   ",
"      #                                #           |.....|   ",
"      #               ---------        #           ---+---   ",
"      ################+.......|        ####           #      ",
"                      |...d...+############          #      ",
"                      |.......|        #             #      ",
"                      ---------        ####^##########      ",
]
def fullmap():
    img=parchment(320,170,3); d=ImageDraw.Draw(img)
    d.text((6,3),'Dlvl 1  -  The Upper Cistern',font=FONT,fill=INKC)
    d.text((240,3),'N',font=FONT,fill=REDINK)
    cs=5; ox=10; oy=18
    H=len(LEVEL); W=len(LEVEL[0])
    g=lambda i,j: LEVEL[j][i] if 0<=j<H and 0<=i<W else ' '
    for j in range(H):
        for i in range(W):
            c=g(i,j); x=ox+i*cs; y=oy+j*cs*2
            if c in '.<>!d^@':
                d.rectangle([x,y,x+cs,y+cs*2],fill=PARCH[4])
                if (i+j)%2==0: d.point((x+2,y+4),fill=PARCH[2])
            if c=='#':
                d.point((x+2,y+4),fill=INKC); d.point((x+1,y+6),fill=INKC); d.point((x+3,y+2),fill=INKC)
    for j in range(H):
        for i in range(W):
            c=g(i,j); x=ox+i*cs; y=oy+j*cs*2
            if c in '-|':
                hor=g(i-1,j) in '-|+' or g(i+1,j) in '-|+'
                if c=='-': d.line([x,y+cs,x+cs,y+cs],fill=INKC,width=2)
                else: d.line([x+2,y,x+2,y+cs*2],fill=INKC,width=2)
            if c=='+':
                d.rectangle([x,y+2,x+cs,y+cs*2-2],fill=(140,86,40),outline=INKC)
            if c=='<': d.text((x,y),'<',font=FONT,fill=INKC)
            if c=='>': d.text((x,y),'>',font=FONT,fill=INKC)
            if c=='!': d.text((x,y),'!',font=FONT,fill=(40,70,140))
            if c=='d': d.text((x,y),'d',font=FONT,fill=REDINK)
            if c=='^': d.text((x,y),'^',font=FONT,fill=REDINK)
    # player arrow facing north in corridor
    px,py=ox+40*cs,oy+7*cs*2
    d.polygon([(px+2.5,py),(px,py+8),(px+5,py+8)],fill=REDINK)
    # annotations
    d.line([ox+43*cs,oy+11*cs*2+5,ox+46*cs,oy+12*cs*2+3],fill=INKC)
    d.text((ox+45*cs,oy+12*cs*2-1),'trapdoor!',font=FONT,fill=REDINK)
    d.text((ox+2*cs,oy+8*cs*2+3),'rats here',font=FONT,fill=INKC)
    d.rectangle([0,160,319,169],fill=INK)
    d.text((2,160),'M/Esc close  ;./,  scroll  n note  G travel  <> stairs',font=FONT,fill=TXT)
    return img
# ---------- dialogue ----------
def hooded():
    W,H=48,64; X,Y=S.grid(W,H)
    L=np.zeros((H,W)); M=np.full((H,W),'robe',dtype=object); A=np.zeros((H,W),bool)
    def paint(m,l,mat='robe'): L[m]=l[m] if isinstance(l,np.ndarray) else l; M[m]=mat; A[m]=True
    fold=0.18*(vnoise(X*0.6,Y*0.08)-0.5)
    robe=S.tri(X,Y,(24,14),(4,64),(44,64))|S.ell(X,Y,24,34,13,20)
    paint(robe,0.5+fold-0.35*((X-24)/20)**2+0.1*(Y<30))
    hood=S.ell(X,Y,24,16,11,13); paint(hood,0.62+fold-0.3*((X-24)/11)**2)
    face=S.ell(X,Y,24,19,6.5,8); paint(face,np.full((H,W),0.05))
    for ex in (21.5,26.5): paint(S.ell(X,Y,ex,18,1.0,0.7),np.full((H,W),0.9),'eye')
    hands=S.ell(X,Y,24,40,6,3.2); paint(hands,np.full((H,W),0.7),'skin')
    lamp=S.ell(X,Y,34,44,3,4); paint(lamp,np.full((H,W),0.95),'eye')
    paint((X>33)&(X<35)&(Y>36)&(Y<41),np.full((H,W),0.3),'iron')
    return L,M,A
def dialogue():
    b=Buf(320,132)
    L,M,A=hooded(); fig=dict(L=L,M=M,A=A,pos=(4.5,4.2),h=1.15,oid=50)
    R=dict(DUN); R['robe']=ramp((46,40,58),(84,74,96),(126,114,136),(176,166,180)); R['skin']=ramp((110,76,56),(160,116,84),(200,160,120),(236,210,170))
    raycast(b,SC.RMAP,(4.5,5.85),(0,-1),125,lit=False,sprites=[fig])
    img=SC.compose(dither(b,R)); d=ImageDraw.Draw(img)
    d.rectangle([0,0,319,9],fill=INK); d.text((2,0),'Brother Aldous, keeper of the shrine',font=FONT,fill=GOLD)
    d.rectangle([0,96,319,169],fill=INK); d.line([0,96,319,96],fill=(120,100,80))
    t=['"You carry the Tithe-mark. I have seen it',' twice before. Neither came back up the',' cistern stair. Ask what you will, but','  ask quickly; the lamp is low."']
    for i,s in enumerate(t): d.text((4,99+i*9),s,font=FONT,fill=TXT)
    # keywords
    d.text((4,138),'Known:',font=FONT,fill=DIM)
    x=40
    for k,new in (('NAME',0),('JOB',0),('TITHE',1),('CISTERN',1),('LAMP',1),('BYE',0)):
        d.text((x,138),k,font=FONT,fill=(236,186,80) if new else (170,150,120)); x+=len(k)*5+8
    d.text((4,150),'Ask about: cistern_',font=FONT,fill=(240,232,210))
    d.text((4,160),'Type a word + Enter.  Tab completes.  Esc leaves.',font=FONT,fill=DIM)
    return img
# ---------- death ----------
def death():
    img=Image.new('RGB',(SW,SH),INK)
    w,h=150,120; Yp,Xp=np.mgrid[0:h,0:w]+0.5
    b=Buf(w,h)
    stone=(((Xp-75)/62)**2+((Yp-48)/46)**2<=1)&(Yp<48)|((np.abs(Xp-75)<62)&(Yp>=48)&(Yp<108))
    ground=Yp>=104
    lum=0.55+0.25*(fbm(Xp*0.08,Yp*0.08,4)-0.5)-0.35*np.clip((Xp-75)/62,0,1)**2+0.15*np.clip((75-Xp)/62,0,1)
    crack=(np.abs(vnoise(Xp*0.06+3,Yp*0.15)-0.5)<0.012)&(Xp>112)
    panel=(np.abs(Xp-75)<36)&(Yp>14)&(Yp<100)
    lum=np.where(panel,0.84+0.05*(fbm(Xp*0.1,Yp*0.1)-0.5),lum)
    lum=np.where(crack,0.05,lum)
    b.lum[stone]=lum[stone]; b.mat[stone]='stone'; b.oid[stone]=10; b.z[stone]=1
    gl=0.45+0.3*(vnoise(Xp*1.3,Yp*0.4)-0.5)
    gm=ground&~stone|(ground&(Yp>=108))
    b.lum[gm]=gl[gm]; b.mat[gm]='grass'; b.oid[gm]=11; b.z[gm]=2
    R={'stone':DUN['stone'],'grass':ramp((30,54,30),(58,94,40),(100,136,54),(168,184,92))}
    st=Image.fromarray(dither(b,R)); img.paste(st,(85,14))
    d=ImageDraw.Draw(img)
    txt=['REST','IN','PEACE','Maren','the Tithe','12 gold','slain by','a jackal','pack','Day 3, 1240']
    y=34
    for i,t in enumerate(txt):
        tw=d.textlength(t,font=FONT); d.text((160-tw/2,y),t,font=FONT,fill=INK); y+=8
    d.rectangle([0,0,319,9],fill=INK)
    d.text((2,0),'You die...  The Warden takes back your oath.',font=FONT,fill=TXT)
    d.rectangle([0,140,319,169],fill=INK)
    d.text((2,140),'Turn 1240, Dlvl 3, 438 points. Bones may remain.',font=FONT,fill=DIM)
    d.text((2,150),'Do you want your possessions identified? [ynq]',font=FONT,fill=GOLD)
    return img
if __name__=='__main__':
    import os
    out='/mnt/project-files/mockups/handdrawn/'
    for n,fn in (('F_inventory',inventory),('G_fullmap',fullmap),('H_dialogue',dialogue),('I_death',death)):
        im=fn(); im.save(n+'.png'); im.resize((960,510),Image.NEAREST).save(n+'_x3.png'); print(n)
