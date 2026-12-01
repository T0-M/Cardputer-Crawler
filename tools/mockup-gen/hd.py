import numpy as np
from PIL import Image, ImageDraw, ImageFont
rng0=np.random.default_rng(7)
G=rng0.random((256,256))
def vnoise(x,y):
    xi=np.floor(x).astype(int); yi=np.floor(y).astype(int); fx=x-xi; fy=y-yi
    fx=fx*fx*(3-2*fx); fy=fy*fy*(3-2*fy)
    a=G[xi&255,yi&255]; b=G[(xi+1)&255,yi&255]; c=G[xi&255,(yi+1)&255]; d=G[(xi+1)&255,(yi+1)&255]
    return a+(b-a)*fx+(c-a)*fy+(a-b-c+d)*fx*fy
def fbm(x,y,o=3):
    s=0;a=0.5;t=0
    for i in range(o): s+=a*vnoise(x*(2**i)+i*17.3,y*(2**i)+i*9.1); t+=a; a*=0.5
    return s/t
def h2(a,b,c=0):
    n=(np.asarray(a,dtype=np.int64)*73856093) ^ (np.asarray(b,dtype=np.int64)*19349663) ^ (np.asarray(c,dtype=np.int64)*83492791)
    n=(n^(n>>13))*1274126177
    return ((n>>8)&0xffff)/65535.0

INK=(12,8,10)
def ramp(*c): return [INK]+list(c)
DUN={ # material -> 5-step ramp incl ink
 'stone':ramp((52,40,38),(104,84,70),(168,140,108),(226,204,164)),
 'floor':ramp((44,36,34),(88,74,62),(140,120,96),(196,176,140)),
 'ceil': ramp((30,26,30),(60,52,54),(100,88,84),(150,134,120)),
 'wood': ramp((62,34,20),(118,70,34),(170,112,56),(220,170,100)),
 'iron': ramp((44,44,52),(92,92,104),(150,146,150),(230,214,160)),
 'fur':  ramp((70,40,22),(128,84,44),(184,136,78),(232,200,140)),
 'eye':  [(90,16,8),(170,30,14),(230,80,20),(255,170,60),(255,236,170)],
 'glass':ramp((36,44,96),(64,96,170),(110,160,214),(214,236,250)),
 'teeth':ramp((120,110,96),(180,170,150),(220,212,190),(250,246,230)),
}
OUT={
 'sky':  [(70,104,160),(92,132,186),(126,166,208),(170,198,224),(222,232,236)],
 'cloud':[(126,166,208),(170,198,224),(206,220,232),(236,240,240),(255,255,255)],
 'mtn':  ramp((56,56,78),(92,92,116),(136,134,154),(186,184,196)),
 'snow': [(136,134,154),(186,184,196),(214,214,224),(236,236,242),(255,255,255)],
 'grass':ramp((30,54,30),(58,94,40),(100,136,54),(168,184,92)),
 'road': ramp((86,62,40),(132,98,62),(176,140,94),(214,186,138)),
 'water':ramp((30,60,110),(52,96,150),(96,146,196),(200,224,240)),
 'leaf': ramp((22,48,30),(42,84,40),(84,124,48),(150,176,78)),
 'bark': ramp((52,34,24),(90,62,40),(130,96,60),(170,132,88)),
 'sun':  [(230,170,70),(244,200,90),(252,226,130),(255,244,190),(255,255,235)],
}
def night_ramps(R):
    o={}
    for k,v in R.items():
        o[k]=[INK]+[(int(c[0]*0.18+6),int(c[1]*0.22+8),int(c[2]*0.35+22)) for c in v[1:]]
    o['sky']=[(6,8,20),(10,14,30),(16,20,42),(24,30,58),(34,42,76)]
    o['moon']=[(120,120,110),(170,170,150),(210,206,180),(236,232,210),(255,252,236)]
    o['star']=o['moon']
    return o

class Buf:
    def __init__(s,w,h):
        s.w,s.h=w,h
        s.lum=np.zeros((h,w)); s.mat=np.full((h,w),'',dtype=object)
        s.z=np.full((h,w),1e9); s.oid=np.zeros((h,w),dtype=np.int64)
def dither(buf,ramps,ink_edges=True,edge_ratio=1.25):
    h,w=buf.h,buf.w
    L=np.clip(buf.lum,0,1)*4.0
    err=np.zeros((h+1,w+2))
    out=np.zeros((h,w,3),dtype=np.uint8)
    # ink edges
    ink=np.zeros((h,w),bool)
    if ink_edges:
        z=buf.z; o=buf.oid
        for dy,dx in ((0,1),(1,0)):
            a=o[:h-dy,:w-dx]; b=o[dy:,dx:]
            za=z[:h-dy,:w-dx]; zb=z[dy:,dx:]
            e=(a!=b)&((a>0)|(b>0))
            near=np.where(za<zb,0,1)
            m1=e&(near==0); m2=e&(near==1)
            ink[:h-dy,:w-dx]|=m1; ink[dy:,dx:]|=m2
    for y in range(h):
        for x in range(w):
            v=L[y,x]+err[y,x+1]
            q=int(min(4,max(0,round(v))))
            e=v-q
            err[y,x+2]+=e*7/16; err[y+1,x]+=e*3/16; err[y+1,x+1]+=e*5/16; err[y+1,x+2]+=e*1/16
            m=buf.mat[y,x]
            if m=='' : out[y,x]=INK; continue
            if ink[y,x] and q<4: out[y,x]=INK; continue
            out[y,x]=ramps[m][q]
    return out

# ---------------- dungeon raycaster ----------------
def raycast(buf,MAP,cam,fwd,f,lit,sprites=(),door_tex=True,stairs=None):
    h,w=buf.h,buf.w; cx=w/2; cy=h/2
    right=np.array([-fwd[1],fwd[0]])*-1  # facing north (0,-1) -> right (1,0)
    right=np.array([fwd[1]*-1,fwd[0]]) if False else np.array([-fwd[1],fwd[0]])
    if fwd==(0,-1): right=np.array([1.0,0.0])
    fwd=np.array(fwd,float)
    def cell(i,j):
        if 0<=j<len(MAP) and 0<=i<len(MAP[0]): return MAP[j][i]
        return '#'
    light=lambda z: (0.95/(1+0.03*z*z)) if lit else np.minimum(0.9,1.1/(1+0.1*z+0.3*z*z))
    sy=np.arange(h)[:,None]+0.5
    for x in range(w):
        dx=(x+0.5-cx)/f
        rd=fwd+right*dx
        mx,my=int(cam[0]),int(cam[1])
        ddx=abs(1/rd[0]) if rd[0]!=0 else 1e30; ddy=abs(1/rd[1]) if rd[1]!=0 else 1e30
        if rd[0]<0: stx=-1; sdx=(cam[0]-mx)*ddx
        else: stx=1; sdx=(mx+1-cam[0])*ddx
        if rd[1]<0: sty=-1; sdy=(cam[1]-my)*ddy
        else: sty=1; sdy=(my+1-cam[1])*ddy
        for _ in range(64):
            if sdx<sdy: sdx+=ddx; mx+=stx; side=0
            else: sdy+=ddy; my+=sty; side=1
            c=cell(mx,my)
            if c in '#+': break
        pd=(sdx-ddx) if side==0 else (sdy-ddy)
        hx=cam[0]+pd*rd[0]; hy=cam[1]+pd*rd[1]
        u=(hy if side==0 else hx)%1.0
        if (side==0 and rd[0]>0) or (side==1 and rd[1]<0): u=1-u
        top=cy-f*0.5/pd; bot=cy+f*0.5/pd
        col=np.arange(h)+0.5
        wall=(col>=top)&(col<bot)
        vv=(cy-col)*pd/f+0.5
        ys=np.where(wall)[0]
        oid=1000+mx*64+my*4+side
        if len(ys):
            lum,mat=wall_tex(u,vv[ys],mx,my,c,door_tex)
            buf.lum[ys,x]=lum*light(pd); buf.mat[ys,x]=mat; buf.z[ys,x]=pd; buf.oid[ys,x]=oid
            if c=='+':
                inner=(u>0.16)&(u<0.84)&(vv[ys]<0.84)
                buf.oid[ys[inner],x]=oid+7
        # floor / ceiling
        fl=np.where(col>=bot)[0]; ce=np.where(col<top)[0]
        for idx,isf in ((fl,True),(ce,False)):
            if not len(idx): continue
            dd=(col[idx]-cy) if isf else (cy-col[idx])
            z=f*0.5/dd
            wx=cam[0]+z*rd[0]; wy=cam[1]+z*rd[1]
            if isf: lum,mat,oo=floor_tex(wx,wy,stairs)
            else: lum,mat=ceil_tex(wx,wy,lit); oo=np.full(len(idx),2)
            buf.lum[idx,x]=lum*light(z); buf.mat[idx,x]=mat; buf.z[idx,x]=z; buf.oid[idx,x]=oo
    for sp in sprites: draw_sprite(buf,sp,cam,fwd,right,f,light)

def wall_tex(u,v,mx,my,c,door_tex):
    n=len(v); u=np.full(n,u)
    rows=5
    r=np.floor(v*rows); fv=v*rows-r
    off=h2(r,mx*7+my*13,1)*0.6
    s=u*2+off; bi=np.floor(s); fu=s-bi
    base=0.52+0.22*(h2(bi,r,mx*31+my*17)-0.5)
    tex=base+0.28*(fbm(u*9+mx*3,v*9+my*5)-0.5)
    tex+=np.where(fv>0.78,0.14,0)-np.where(fv<0.22,0.16,0)+np.where(fu<0.12,0.08,0)-np.where(fu>0.88,0.12,0)
    crack=(np.abs(vnoise(u*5+mx*11,v*9+my*7)-0.5)<0.014)&(vnoise(u*3+mx*5+40,v*3+my*3)>0.62)
    mortar=(fu<0.035)|(fu>0.965)|(fv<0.05)|(fv>0.95)
    lum=np.where(mortar|crack,0.06,tex)
    mat=np.full(n,'stone',dtype=object)
    if c=='+' and door_tex:
        inner=(u>0.16)&(u<0.84)&(v<0.84)
        frame=(u>0.12)&(u<0.88)&(v<0.88)&~inner
        pl=np.floor((u-0.16)/0.68*5); pf=((u-0.16)/0.68*5)%1
        grain=0.55+0.25*(fbm(u*40,v*3)-0.5)+0.1*(h2(pl,3)-0.5)
        grain=np.where((pf<0.07)|(pf>0.95),0.08,grain)
        band=(np.abs(v-0.22)<0.035)|(np.abs(v-0.62)<0.035)
        knob=((u-0.72)**2+((v-0.42)*1.0)**2)<0.0012
        lum=np.where(inner,grain,lum); mat=np.where(inner,'wood',mat)
        lum=np.where(inner&band,0.55+0.2*vnoise(u*30,v*30),lum); mat=np.where(inner&band,'iron',mat)
        rivet=inner&band&(np.abs(((u-0.16)/0.68*5)%1-0.5)<0.08)
        lum=np.where(rivet,0.95,lum)
        lum=np.where(knob,0.95,lum); mat=np.where(knob,'iron',mat)
        lum=np.where(frame,0.42+0.2*(fbm(u*12,v*12)-0.5),lum); mat=np.where(frame,'stone',mat)
        lum=np.where(inner&(v<0.02),0.05,lum)
    return lum,mat

def floor_tex(wx,wy,stairs):
    n=len(wx)
    s=2.0
    r=np.floor(wy*s); fv=wy*s-r
    off=h2(r,5)*0.7
    q=wx*s+off; bi=np.floor(q); fu=q-bi
    base=0.5+0.2*(h2(bi,r,9)-0.5)
    tex=base+0.3*(fbm(wx*7,wy*7)-0.5)
    mortar=(fu<0.05)|(fu>0.95)|(fv<0.06)|(fv>0.94)
    lum=np.where(mortar,0.08,tex)
    mat=np.full(n,'floor',dtype=object); oid=np.full(n,1)
    if stairs:
        sx,sy=stairs
        inside=(wx>sx+0.1)&(wx<sx+0.9)&(wy>sy+0.1)&(wy<sy+0.9)
        t=(wy-sy-0.1)/0.8   # 0 far .. 1 near (north is smaller y; far edge = small y)
        steps=np.floor((1-t)*4)
        st=(1-t)*4-steps
        sl=np.where(st<0.18,0.6-steps*0.13,0.18-steps*0.04)
        lum=np.where(inside,sl,lum); mat=np.where(inside,'stone',mat); oid=np.where(inside,5,oid)
    return lum,mat,oid
def ceil_tex(wx,wy,lit):
    n=len(wx)
    beam=(np.abs((wy%1.0)-0.5)<0.09)
    tex=0.35+0.25*(fbm(wx*5,wy*5)-0.5)
    lum=np.where(beam,0.5+0.2*(fbm(wx*30,wy*2)-0.5),tex)
    edge=np.abs(np.abs((wy%1.0)-0.5)-0.09)<0.015
    lum=np.where(edge,0.05,lum)
    return lum*(0.8 if lit else 0.7),np.where(beam,'wood','ceil')

def draw_sprite(buf,sp,cam,fwd,right,f,light):
    L,M,A,wpos,wh,oid=sp['L'],sp['M'],sp['A'],sp['pos'],sp['h'],sp['oid']
    rel=np.array(wpos)-np.array(cam); z=rel@fwd; xx=rel@right
    if z<=0.2: return
    h,w=buf.h,buf.w; cx=w/2; cy=getattr(buf,'cy',h/2)
    ph=f*wh/z; sh,sw=L.shape; pw=ph*sw/sh
    sxc=cx+f*xx/z; bot=cy+f*(sp.get('y',-0.5)+0.0)/z*-1 if False else cy-f*sp.get('y',-0.5)/z
    x0=int(round(sxc-pw/2)); y0=int(round(bot-ph))
    for py in range(max(0,y0),min(h,int(bot))):
        ty=int((py-y0)/ph*sh)
        if ty<0 or ty>=sh: continue
        for px in range(max(0,x0),min(w,int(x0+pw))):
            tx=int((px-x0)/pw*sw)
            if 0<=tx<sw and A[ty,tx] and z<buf.z[py,px]:
                buf.lum[py,px]=L[ty,tx]*light(z)*sp.get('gain',1.0); buf.mat[py,px]=M[ty,tx]; buf.z[py,px]=z; buf.oid[py,px]=oid

FONT=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf',8)
TXT=(226,206,166); DIM=(120,100,80); RED=(220,64,40); GOLD=(236,186,80)
def ui(img,msg,s1,s2,face='N',behind=None,right=None,left=None,vw=320):
    d=ImageDraw.Draw(img)
    d.rectangle([0,0,319,9],fill=INK); d.text((2,0),msg,font=FONT,fill=TXT)
    d.rectangle([0,142,319,149],fill=INK)
    # hand-ruled strip
    for x in range(0,320,2): d.point((x,146),fill=DIM)
    d.rectangle([1,142,12,149],fill=INK); d.text((3,141),face,font=FONT,fill=GOLD)
    if behind:
        c=vw//2; d.rectangle([c-17,142,c+17,149],fill=INK)
        d.polygon([(c-15,143),(c-7,143),(c-11,148)],fill=RED); d.polygon([(c+7,143),(c+15,143),(c+11,148)],fill=RED)
        d.text((c-3,141),behind,font=FONT,fill=RED)
    for side,lab in (('R',right),('L',left)):
        if not lab: continue
        y=76
        x=vw-1 if side=='R' else 0; s=-1 if side=='R' else 1
        d.polygon([(x,y),(x+9*s,y-8),(x+9*s,y+8)],fill=RED,outline=INK)
        bx=x+12*s; d.rectangle([min(bx,bx+9*s),y-6,max(bx,bx+9*s),y+5],fill=INK); d.text((min(bx,bx+9*s)+2,y-6),lab,font=FONT,fill=RED)
    d.rectangle([0,150,319,169],fill=INK)
    d.text((2,150),s1,font=FONT,fill=TXT); d.text((2,160),s2,font=FONT,fill=TXT)
