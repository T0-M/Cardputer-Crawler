import numpy as np
from PIL import Image, ImageDraw, ImageFont
from hd import *
import sprites as S
F5=ImageFont.load('/home/user/hd/f5x8.pil')
W,H=320,132
def letter_sprite(ch,size=64):
    f=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf',size)
    d=ImageDraw.Draw(Image.new('L',(1,1))); bb=d.textbbox((0,0),ch,font=f)
    im=Image.new('L',(bb[2]-bb[0]+6,bb[3]-bb[1]+6),0); ImageDraw.Draw(im).text((3-bb[0],3-bb[1]),ch,font=f,fill=255)
    a=np.asarray(im)>100; Hh,Ww=a.shape; Y,X=np.mgrid[0:Hh,0:Ww]
    return 0.9-0.35*(Y/Hh)+0.15*(fbm(X*0.15,Y*0.15)-0.5), np.full((Hh,Ww),'fur',dtype=object), a

def scene(night):
    b=Buf(W,H); cy=H/2-8; f=125; b.cy=cy
    Yp,Xp=np.mgrid[0:H,0:W]+0.5
    sky=Yp<cy
    t=Yp/cy
    b.lum[sky]=((0.35+0.55*t) if not night else (0.15+0.75*t))[sky]; b.mat[sky]='sky'; b.oid[sky]=3; b.z[sky]=1e8
    if not night:
        cl=(fbm(Xp*0.02,Yp*0.07,4)>0.6)&sky&(Yp<cy-14)
        b.lum[cl]=0.35+0.9*(fbm(Xp*0.05,Yp*0.1)[cl]-0.4); b.mat[cl]='cloud'
        sun=((Xp-262)**2+(Yp-18)**2)<81
        b.lum[sun]=0.95-0.006*((Xp-262)**2+(Yp-18)**2)[sun]; b.mat[sun]='sun'; b.oid[sun]=4
    else:
        r=np.random.default_rng(3)
        for i in range(90):
            x=r.integers(0,W); y=r.integers(0,int(cy)-4); b.lum[y,x]=0.6+0.4*r.random(); b.mat[y,x]='star'
        moon=((Xp-60)**2+(Yp-18)**2)<56; bite=((Xp-64.5)**2+(Yp-15.5)**2)<40
        m=moon&~bite; b.lum[m]=0.95; b.mat[m]='moon'; b.oid[m]=4
    xs=np.arange(W)+0.5
    for k,(base,amp,sc,lum0,oid) in enumerate(((cy-6,30,0.012,0.62,20),(cy-1,16,0.025,0.42,21))):
        hgt=base-amp*fbm(xs*sc+k*40,np.full(W,k*3.0),4)**1.6*1.8
        for x in range(W):
            ys=np.arange(int(hgt[x]),int(cy)+1)
            slope=(hgt[min(W-1,x+3)]-hgt[max(0,x-3)]); lit=float(np.clip(-slope*0.06,-0.14,0.24))
            b.lum[ys,x]=lum0+lit+0.18*(fbm(x*0.08,ys*0.25)-0.5); b.mat[ys,x]='mtn'; b.oid[ys,x]=oid; b.z[ys,x]=1e7-k
            if k==0 and not night and (cy-hgt[x])>22:
                snow=ys<hgt[x]+4+3*vnoise(x*0.2,1.0); b.mat[ys[snow],x]='snow'; b.lum[ys[snow],x]=0.55+lit*1.2
    # ground
    g=Yp>=cy
    z=np.where(g,f*0.5/np.maximum(Yp-cy,0.3),1e9); X=z*(Xp-W/2)/f
    Xr=X-0.12*np.sin(z*0.3)*(z<9)
    road=g&(np.abs(Xr)<0.6+0.04*z)
    water=g&(X>3.0+0.12*z+0.4*vnoise(z*2,1))&(z>2.6)&(z<8.2)
    grass=g&~road&~water
    gl=0.55+0.32*(fbm(X*2.5,z*2.5)-0.5)+0.3*(vnoise(Xp*1.4,Yp*0.35)-0.5)*np.clip(1.6/z,0,1)
    b.lum[grass]=gl[grass]; b.mat[grass]='grass'; b.oid[grass]=5
    rl=0.6+0.25*(fbm(X*5,z*2)-0.5); rut=np.abs(np.abs(Xr)-0.3)<0.06
    rl=np.where(rut,rl-0.25,rl); rl=np.where(h2((X*20).astype(int),(z*20).astype(int))<0.04,0.15,rl)
    b.lum[road]=rl[road]; b.mat[road]='road'; b.oid[road]=6
    wl=0.5+0.3*np.sin(z*14+4*vnoise(X*2,z*2))+0.1*(vnoise(Xp*0.3,Yp*2)-0.5)
    b.lum[water]=wl[water]; b.mat[water]='water'; b.oid[water]=7
    b.z[g]=z[g]
    if not night:
        hz=g&(z>12); b.lum[hz]=b.lum[hz]*0.6+0.62*0.4
    # buildings behind the wall (z=11.5) then the town wall (z=9)
    def column_X(zz): return zz*(xs-W/2)/f
    emissive=np.zeros((H,W),bool)
    Zb=11.5; Xb=column_X(Zb)
    houses=[(-3.6,1.4,1.9),(-2.0,1.2,2.3),(-0.4,1.0,1.8),(1.1,1.5,2.1),(2.8,1.2,1.9),(4.4,1.3,2.2),(-5.2,1.1,1.8)]
    for (xc,wd,hh) in houses:
        for x in range(W):
            dx=Xb[x]-xc
            if abs(dx)>wd/2: continue
            apex=hh+0.7*(1-abs(dx)/(wd/2))
            ytop=int(cy-f*(apex-0.5)/Zb); yeave=int(cy-f*(hh-0.5)/Zb); ybot=int(cy+f*0.5/Zb)
            for y in range(max(0,ytop),min(H,ybot)):
                if Zb>=b.z[y,x]: continue
                if y<yeave:
                    b.lum[y,x]=0.45+0.25*(1 if dx>0 else -0.3)*0.5+0.15*(vnoise(x*0.7,y*1.5)-0.5)-0.25*((y%3)==0); b.mat[y,x]='roof'
                else:
                    hv=(cy-y)*Zb/f+0.5
                    b.lum[y,x]=0.62+0.12*(vnoise(x*0.5,y*0.5)-0.5)-(0.2 if dx<0 else 0); b.mat[y,x]='plaster'
                    wx=(dx/(wd/2)); 
                    if abs(abs(wx)-0.45)<0.14 and abs(hv-(hh-0.35))<0.12:
                        b.mat[y,x]='window'; b.lum[y,x]=0.9 if night else 0.15; emissive[y,x]=night
                b.z[y,x]=Zb; b.oid[y,x]=80+houses.index((xc,wd,hh))
    Zw=9.0; Xw=column_X(Zw)
    for x in range(W):
        Xc=Xw[x]
        if abs(Xc)>6.5: continue
        tower=0.95<abs(Xc)<1.75 or abs(Xc)>5.9
        Hh=2.1 if tower else 1.45
        cren=(Xc*3.4)%1.0<0.5
        top=Hh+(0.14 if cren else 0)
        ytop=int(cy-f*(top-0.5)/Zw); ybot=int(cy+f*0.5/Zw)
        gate=abs(Xc)<0.62
        for y in range(max(0,ytop),min(H,ybot)):
            hv=(cy-(y+0.5))*Zw/f+0.5
            if gate:
                arch=0.95+0.3*np.sqrt(max(0,1-(Xc/0.62)**2))
                if hv<arch:
                    port=((Xc*8)%1.0<0.22) or ((hv*7)%1.0<0.2)
                    b.lum[y,x]=0.55 if port else 0.05; b.mat[y,x]='iron' if port else 'stone2'
                    b.z[y,x]=Zw+0.3; b.oid[y,x]=91; continue
            r=np.floor(hv*7); fv=hv*7-r; s=Xc*2.2+h2(int(r),3)*0.6; fu=s-np.floor(s)
            l=0.55+0.2*(h2(int(np.floor(s)),int(r),5)-0.5)+0.2*(vnoise(Xc*9,hv*9)-0.5)
            if fv>0.8: l+=0.12
            if fu<0.06 or fv<0.08: l=0.1
            if tower: l+=0.08 if Xc>0 else -0.05
            b.lum[y,x]=l; b.mat[y,x]='stone2'; b.z[y,x]=Zw; b.oid[y,x]=90 if not tower else (92 if Xc>0 else 93)
            if tower and abs(hv-1.6)<0.09 and abs((abs(Xc)-1.35))<0.08:
                b.mat[y,x]='window'; b.lum[y,x]=0.85 if night else 0.08; emissive[y,x]=night
    # flags on gate towers
    for sgn in (-1,1):
        px=W/2+f*sgn*1.35/Zw; py=cy-f*(2.25-0.5)/Zw
        for yy in range(int(py)-6,int(py)+1): 
            b.lum[yy,int(px)]=0.3; b.mat[yy,int(px)]='iron'; b.z[yy,int(px)]=Zw
        for yy in range(int(py)-6,int(py)-3):
            for xx in range(int(px)+1,int(px)+5):
                b.lum[yy,xx]=0.7; b.mat[yy,xx]='flag'; b.z[yy,xx]=Zw; b.oid[yy,xx]=95
    # torches beside the gate
    for sgn in (-1,1):
        px=int(W/2+f*sgn*0.8/Zw); py=int(cy-f*(0.9-0.5)/Zw)
        for dy in range(-1,2):
            for dx in range(-1,1):
                b.lum[py+dy,px+dx]=0.95; b.mat[py+dy,px+dx]='torch'; emissive[py+dy,px+dx]=True; b.z[py+dy,px+dx]=Zw-0.1
    # night fog (emissive pixels keep their light)
    if night:
        fog=np.exp(-((z-0.5)/2.2)**2)*1.1
        b.lum[g]=np.maximum(b.lum[g]*fog[g],0.16)
        far=(b.z>2.5)&(b.z<1e6)&~g&~emissive
        b.lum[far]=b.lum[far]*0.35
    light=(lambda zz:1.0) if not night else (lambda zz: 1.1*np.exp(-((zz-0.5)/2.2)**2))
    trees=[(-1.9,1.9,2.1,1),(-3.4,5.5,1.8,2),(-7,8,1.9,3),(4.6,4.2,1.7,5),(-9,12,2,6),(8,13,1.8,7),(9.5,6,1.9,8)]
    for (tx,tz,th,sd) in sorted(trees,key=lambda t:-t[1]):
        if night and tz>3.2: continue
        L,M,A=S.tree(sd)
        draw_sprite(b,dict(L=L,M=M,A=A,pos=(tx,tz),h=th,oid=60+sd,y=-0.5),(0,0),np.array([0,1.0]),np.array([1.0,0]),f,light)
    # letter monster on the road
    L,M,A=letter_sprite('d')
    mz=3.6 if not night else 2.3
    draw_sprite(b,dict(L=L,M=M,A=A,pos=(0.25,mz),h=0.8,oid=70,y=-0.5,gain=1.1),(0,0),np.array([0,1.0]),np.array([1.0,0]),f,(lambda zz:0.72) if night else light)
    R=dict(night_ramps(OUT) if night else OUT)
    base_stone=ramp((60,56,62),(104,98,100),(156,148,140),(206,198,182))
    R['stone2']=night_ramps({'s':base_stone})['s'] if night else base_stone
    rr=ramp((84,34,26),(130,56,36),(176,86,52),(214,130,84)); R['roof']=night_ramps({'s':rr})['s'] if night else rr
    pp=ramp((120,104,84),(170,152,124),(206,190,160),(232,222,198)); R['plaster']=night_ramps({'s':pp})['s'] if night else pp
    ii=ramp((44,44,52),(92,92,104),(150,146,150),(230,214,160)); R['iron']=night_ramps({'s':ii})['s'] if night else ii
    fl=ramp((90,20,16),(150,36,24),(206,64,40),(244,140,100)); R['flag']=night_ramps({'s':fl})['s'] if night else fl
    R['window']=ramp((60,40,20),(150,100,40),(236,180,80),(255,232,150))
    R['torch']=[(120,40,10),(200,90,20),(240,150,40),(255,210,90),(255,245,200)]
    fu=ramp((92,62,20),(160,116,40),(214,170,70),(246,216,130)); R['fur']=fu  # letters stay readable at night (pillar 6)
    img=Image.new('RGB',(320,170),INK); img.paste(Image.fromarray(dither(b,R)),(0,10))
    d=ImageDraw.Draw(img)
    TXT=(226,206,166); DIM=(120,100,80); GOLD=(236,186,80)
    msg="A jackal pads out of the dark toward you." if night else "Ahead lies the walled town of Fenwold."
    d.text((2,1),msg,font=F5,fill=TXT)
    d.rectangle([0,142,319,149],fill=INK)
    for x in range(0,320,2): d.point((x,146),fill=DIM)
    d.rectangle([0,142,9,149],fill=INK); d.text((2,142),'N',font=F5,fill=GOLD)
    d.rectangle([0,150,319,169],fill=INK)
    d.text((2,151),"HP:16(16) Pw:5(5) AC:6 XL:1 $:12 T:%d"%(2290 if night else 1840),font=F5,fill=TXT)
    d.text((2,161),"Fenwold Moor  Day 3 %s  Facing N"%("23:10  Hungry" if night else "15:40"),font=F5,fill=TXT)
    return img
for n,night in (('J_outdoor_town_day',False),('K_outdoor_town_night',True)):
    im=scene(night); im.save(n+'.png'); im.resize((960,510),Image.NEAREST).save(n+'_x3.png'); print(n)
