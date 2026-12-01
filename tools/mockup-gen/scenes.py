import numpy as np
from PIL import Image, ImageDraw
from hd import *
import sprites as S
SW,SH=320,170
S1='HP:14(16) Pw:5(5) AC:6 XL:1 $:12 T:342'; S2='Dlvl:1  Lawful  Hungry  Burdened'
def compose(view_rgb,vw=320):
    img=Image.new('RGB',(SW,SH),INK); img.paste(Image.fromarray(view_rgb),(0,10)); return img
CMAP=["#######",
      "##...##",
      "##.>.##",
      "###+###",
      "###..##",
      "###.###",
      "###.###",
      "#######"]
def corridor(vw=320,minimap=False):
    b=Buf(vw,132); f=125*vw/320 if vw==320 else 105
    raycast(b,CMAP,(3.5,5.85),(0,-1),f,lit=False)
    img=compose(dither(b,DUN),vw)
    if minimap: draw_minimap(img,vw)
    ui(img,'You hear scrabbling behind you.',S1,S2,behind='r',vw=vw)
    return img
RMAP=["#########",
      "#.......#",
      "#.......#",
      "#.......#",
      "#.......#",
      "#.......#",
      "#########"]
def room():
    b=Buf(320,132)
    L,M,A=S.jackal(); jk=dict(L=L,M=M,A=A,pos=(4.5,4.35),h=0.92,oid=50,gain=1.05)
    L2,M2,A2=S.potion(); po=dict(L=L2,M=M2,A=A2,pos=(3.5,3.5),h=0.2,oid=51,gain=1.1)
    raycast(b,RMAP,(4.5,5.85),(0,-1),125,lit=True,sprites=[po,jk],stairs=(5,3))
    img=compose(dither(b,DUN))
    ui(img,'A jackal snarls. Another flanks you!','HP:11(16) Pw:5(5) AC:6 XL:1 $:12 T:351',S2,right='d')
    return img
def outdoor(night=False):
    w,h=320,132; b=Buf(w,h); cy=h/2-8; f=125; b.cy=cy
    R=night_ramps(OUT) if night else OUT
    Yp,Xp=np.mgrid[0:h,0:w]+0.5
    sky=Yp<cy
    # sky
    t=(Yp/cy)
    b.lum[sky]=(0.35+0.55*t)[sky] if not night else (0.15+0.75*t)[sky]
    b.mat[sky]='sky'; b.oid[sky]=3; b.z[sky]=1e8
    if not night:
        cl=(fbm(Xp*0.02,Yp*0.07,4)>0.6)&sky&(Yp<cy-14)
        b.lum[cl]=0.35+0.9*(fbm(Xp*0.05,Yp*0.1)[cl]-0.4); b.mat[cl]='cloud'
        sun=((Xp-252)**2+(Yp-20)**2)<81
        b.lum[sun]=0.95-0.006*((Xp-252)**2+(Yp-20)**2)[sun]; b.mat[sun]='sun'; b.oid[sun]=4
    else:
        r=np.random.default_rng(3)
        for i in range(90):
            x=r.integers(0,w); y=r.integers(0,int(cy)-4)
            b.lum[y,x]=0.6+0.4*r.random(); b.mat[y,x]='star'
        moon=((Xp-240)**2+(Yp-20)**2)<56; bite=((Xp-244.5)**2+(Yp-17.5)**2)<40
        m=moon&~bite; b.lum[m]=0.95; b.mat[m]='moon'; b.oid[m]=4
    # mountains: two ranges
    xs=np.arange(w)+0.5
    for k,(base,amp,sc,lum0,oid) in enumerate(((cy-6,30,0.012,0.62,20),(cy-1,16,0.025,0.42,21))):
        hgt=base-amp*fbm(xs*sc+k*40,np.full(w,k*3.0),4)**1.6*1.8
        for x in range(w):
            ys=np.arange(int(hgt[x]),int(cy)+1)
            slope=(hgt[min(w-1,x+3)]-hgt[max(0,x-3)])
            lit=float(np.clip(-slope*0.06,-0.14,0.24))
            l=lum0+lit+0.18*(fbm(x*0.08,ys*0.25)-0.5)
            b.lum[ys,x]=l; b.mat[ys,x]='mtn'; b.oid[ys,x]=oid; b.z[ys,x]=1e7-k
            if k==0 and not night:
                snow=ys<hgt[x]+4+3*vnoise(x*0.2,1.0)
                if (cy-hgt[x])>22:
                    b.mat[ys[snow],x]='snow'; b.lum[ys[snow],x]=0.55+lit*1.2
    # ground
    g=Yp>=cy
    z=np.where(g,f*0.5/np.maximum(Yp-cy,0.3),1e9)
    X=z*(Xp-w/2)/f
    Xr=X-0.15*np.sin(z*0.25)
    road=g&(np.abs(Xr)<0.6)
    water=g&(X>2.6+0.12*z+0.4*vnoise(z*2,1))&(z>3.2)&(z<9.5+vnoise(X,3)*2)
    grass=g&~road&~water
    gl=0.55+0.32*(fbm(X*2.5,z*2.5)-0.5)+0.3*(vnoise(Xp*1.4,Yp*0.35)-0.5)*np.clip(1.6/z,0,1)
    b.lum[grass]=gl[grass]; b.mat[grass]='grass'; b.oid[grass]=5
    rl=0.6+0.25*(fbm(X*5,z*2)-0.5)
    rut=(np.abs(np.abs(Xr)-0.3)<0.06)
    rl=np.where(rut,rl-0.25,rl); rl=np.where(h2((X*20).astype(int),(z*20).astype(int))<0.04,0.15,rl)
    b.lum[road]=rl[road]; b.mat[road]='road'; b.oid[road]=6
    wl=0.5+0.3*np.sin(z*14+4*vnoise(X*2,z*2))+0.1*(vnoise(Xp*0.3,Yp*2)-0.5)
    b.lum[water]=wl[water]; b.mat[water]='water'; b.oid[water]=7
    b.z[g]=z[g]
    if not night:
        hz=g&(z>12); b.lum[hz]=b.lum[hz]*0.6+0.62*0.4
    if night:
        fog=np.exp(-((z-0.5)/2.2)**2)*1.1
        b.lum[g]=np.maximum(b.lum[g]*fog[g],0.16)
    # trees (billboards); camera at origin looking +z
    trees=[(-1.8,1.9,2.1,1),(-3.2,6,1.8,2),(-6,11,1.8,3),(-4.2,15,1.6,4),(3.5,17,1.6,5),(-9,9,2,6),(6.5,24,1.6,7),(-2.3,22,1.4,8)]
    light=(lambda zz:1.0) if not night else (lambda zz: 1.1*np.exp(-((zz-0.5)/1.9)**2))
    for (tx,tz,th,sd) in sorted(trees,key=lambda t:-t[1]):
        if night and tz>3.2: continue
        L,M,A=S.tree(sd)
        draw_sprite(b,dict(L=L,M=M,A=A,pos=(tx,tz),h=th,oid=60+sd,y=-0.5),(0,0),np.array([0,1.0]),np.array([1.0,0]),f,light)
    # draw_sprite assumes floor at cy=h/2; shift handled by offset below
    img=Image.new('RGB',(SW,SH),INK); img.paste(Image.fromarray(dither(b,R)),(0,10))
    if night:
        ui(img,'Far off, something howls.','HP:16(16) Pw:5(5) AC:6 XL:1 $:12 T:2290','Fenwold Moor  Day 3 23:10  Hungry')
    else:
        ui(img,'The road climbs north toward the hills.','HP:16(16) Pw:5(5) AC:6 XL:1 $:12 T:1840','Fenwold Moor  Day 3 15:40  Not Hungry')
    return img
PARCH=[(14,10,12),(150,120,84),(186,156,112),(214,190,146),(232,214,176)]
def draw_minimap(img,vw):
    pw=320-vw; a=np.zeros((132,pw,3),np.uint8)
    Yp,Xp=np.mgrid[0:132,0:pw]
    l=0.62+0.25*(fbm(Xp*0.08,Yp*0.08)-0.5)+0.1*(np.random.default_rng(1).random((132,pw))-0.5)
    q=np.clip(np.round(l*4),1,4).astype(int)
    for i in range(1,5): a[q==i]=PARCH[i]
    a[:,0:2]=INK
    pim=Image.fromarray(a); d=ImageDraw.Draw(pim)
    cs=9; ox=(pw-7*cs)//2; oy=14
    d.text((ox+3*cs+2,2),'N',font=FONT,fill=(120,40,20))
    for j,row in enumerate(CMAP):
        for i,ch in enumerate(row):
            x=ox+i*cs; y=oy+j*cs
            if ch=='#':
                # rock adjacent to floor gets hatched
                nb=any(0<=j+dj<len(CMAP) and 0<=i+di<7 and CMAP[j+dj][i+di] in '.>+' for dj in (-1,0,1) for di in (-1,0,1))
                if nb:
                    for k in range(0,cs*2,3): d.line([x+max(0,k-cs),y+min(cs,k),x+min(cs,k),y+max(0,k-cs)],fill=(110,86,60))
    for j,row in enumerate(CMAP):
        for i,ch in enumerate(row):
            x=ox+i*cs; y=oy+j*cs
            if ch in '.>+':
                d.rectangle([x,y,x+cs,y+cs],fill=PARCH[4])
    for j,row in enumerate(CMAP):
        for i,ch in enumerate(row):
            x=ox+i*cs; y=oy+j*cs
            if ch in '.>+':
                for di,dj,seg in ((0,-1,[x,y,x+cs,y]),(0,1,[x,y+cs,x+cs,y+cs]),(-1,0,[x,y,x,y+cs]),(1,0,[x+cs,y,x+cs,y+cs])):
                    if CMAP[j+dj][i+di]=='#': d.line(seg,fill=INK,width=1)
            if ch=='+': d.rectangle([x+1,y+3,x+cs-1,y+cs-3],fill=(120,70,34),outline=INK)
            if ch=='>':
                for k in range(3): d.line([x+2+k*2,y+2+k*2,x+cs-2,y+2+k*2],fill=INK)
    px,py=ox+3*cs,oy+5*cs
    d.polygon([(px+cs/2,py+1),(px+1,py+cs-1),(px+cs-1,py+cs-1)],fill=(190,40,30),outline=INK)
    rx,ry=ox+3*cs,oy+6*cs; d.text((rx+2,ry-1),'r',font=FONT,fill=(150,30,20))
    img.paste(pim,(vw,10))
if __name__=='__main__':
    import sys
    which=sys.argv[1:] or ['A','B','C','D','E']
    fns={'A':('A_corridor',corridor),'B':('B_room',room),'C':('C_day',outdoor),'D':('D_night',lambda:outdoor(True)),'E':('E_minimap',lambda:corridor(232,True))}
    for k in which:
        n,fn=fns[k]; im=fn(); im.save(n+'.png'); im.resize((960,510),Image.NEAREST).save(n+'_x3.png'); print(n)
