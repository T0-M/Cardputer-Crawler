import numpy as np
from hd import vnoise, fbm, h2
def grid(w,h):
    Y,X=np.mgrid[0:h,0:w].astype(float); return X+0.5,Y+0.5
def ell(X,Y,cx,cy,rx,ry): return ((X-cx)/rx)**2+((Y-cy)/ry)**2<=1
def tri(X,Y,a,b,c):
    def s(p,q,r): return (p[0]-r[0])*(q[1]-r[1])-(q[0]-r[0])*(p[1]-r[1])
    P=(X,Y); d1=s(P,a,b); d2=s(P,b,c); d3=s(P,c,a)
    neg=(d1<0)|(d2<0)|(d3<0); pos=(d1>0)|(d2>0)|(d3>0)
    return ~(neg&pos)
def jackal():
    W,H=64,64; X,Y=grid(W,H)
    L=np.zeros((H,W)); M=np.full((H,W),'fur',dtype=object); A=np.zeros((H,W),bool)
    def paint(mask,lum,mat='fur'):
        L[mask]=lum[mask] if isinstance(lum,np.ndarray) else lum; M[mask]=mat; A[mask]=True
    streak=0.2*(vnoise(X*0.9,Y*0.22)-0.5)+0.12*(vnoise(X*2.1,Y*0.6)-0.5)
    shade=1.08-0.55*(Y/H)
    paint(ell(X,Y,17,47,9,10)|ell(X,Y,47,47,9,10),(0.34+streak)*shade)
    body=ell(X,Y,32,41,17,13); paint(body,(0.46+streak-0.18*((X-32)/17)**2)*shade)
    for x0 in (21,36):
        leg=(X>=x0)&(X<x0+7)&(Y>=44)&(Y<62)
        paint(leg,(0.55+streak-0.2*((X-x0-3.5)/3.5)**2)*shade)
        paw=(X>=x0-1)&(X<x0+8)&(Y>=58)&(Y<63)
        paint(paw,0.3+0.1*(vnoise(X,Y)-0.5))
        for t in (x0+2,x0+5): paint((X>=t)&(X<t+1)&(Y>=59)&(Y<63),np.full((H,W),0.06))
    ruff=ell(X,Y,32,42,8,11); paint(ruff,(0.74+1.2*streak)*shade)
    for ea,eb,ec in (((21,22),(18,2),(29,15)),((43,22),(46,2),(35,15))):
        paint(tri(X,Y,ea,eb,ec),(0.6+streak)*shade)
        ia=((ea[0]*2+eb[0])/3,(ea[1]*2+eb[1])/3)
        paint(tri(X,Y,(ea[0]+(ec[0]-ea[0])*0.25,ea[1]-2),(eb[0]+(ec[0]-eb[0])*0.3,eb[1]+5),(ec[0]-(ec[0]-ea[0])*0.2,ec[1])),np.full((H,W),0.16))
    head=ell(X,Y,32,24,12.5,10); paint(head,(0.64+streak-0.25*((X-32)/12.5)**2)*shade)
    muz=ell(X,Y,32,31,6.5,6); paint(muz,(0.82+0.6*streak))
    paint(ell(X,Y,32,29.5,2.4,1.7),np.full((H,W),0.03))
    mouth=(X>=26)&(X<39)&(Y>=33)&(Y<37); paint(mouth,np.full((H,W),0.28),'eye')
    paint(mouth&((Y<34)|(Y>=36))&((X.astype(int)%2)==0),np.full((H,W),0.95),'teeth')
    for ex in (26.5,37.5):
        paint(ell(X,Y,ex,22,2.3,1.4),np.full((H,W),0.88),'eye')
        brow=(np.abs(Y-(19.6+(0.35 if ex<32 else -0.35)*(X-ex)))<0.7)&(np.abs(X-ex)<3.2)
        paint(brow,np.full((H,W),0.04))
    # dark ticks for hand-drawn fur
    ticks=A&(h2(X.astype(int),Y.astype(int),5)<0.07)&(M=='fur')
    L[ticks]*=0.35
    return L,M,A
def potion():
    W,H=12,16; X,Y=grid(W,H)
    L=np.zeros((H,W)); M=np.full((H,W),'glass',dtype=object); A=np.zeros((H,W),bool)
    body=ell(X,Y,6,11,5,4.6); neck=(X>=4.5)&(X<7.5)&(Y>=2)&(Y<8); cork=(X>=4)&(X<8)&(Y>=0)&(Y<3)
    A|=body|neck|cork
    L[neck]=0.45; L[body]=0.35+0.3*(Y[body]>10)
    L[body&(Y>10)]=0.6
    L[ell(X,Y,4,9.5,1.1,1.6)]=0.98
    L[cork]=0.5; M[cork]='wood'
    return L,M,A
def tree(seed=1):
    W,H=48,64; X,Y=grid(W,H); r=np.random.default_rng(seed)
    L=np.zeros((H,W)); M=np.full((H,W),'leaf',dtype=object); A=np.zeros((H,W),bool)
    trunk=(np.abs(X-24-0.06*(Y-64))<3.2+0.06*(Y-40).clip(0))&(Y>30)
    L[trunk]=0.45+0.3*(vnoise(X[trunk]*1.5,Y[trunk]*0.2)-0.5)-0.15*((X[trunk]-24)/4)
    M[trunk]='bark'; A|=trunk
    can=np.zeros((H,W),bool); lum=np.zeros((H,W))
    for i in range(46):
        a=r.random()*6.283; rr=r.random()**0.6
        cx=24+np.cos(a)*rr*17; cy=22+np.sin(a)*rr*15; rad=4+r.random()*4
        m=ell(X,Y,cx,cy,rad,rad*0.9)
        sh=0.5+0.45*(((X-cx)*0.6-(Y-cy))/rad)  # light from upper right
        lum=np.where(m,np.maximum(lum,sh.clip(0.05,1)*(0.85+0.3*r.random())),lum); can|=m
    lum+=0.2*(vnoise(X*0.7,Y*0.7)-0.5)
    L[can]=lum[can]; M[can]='leaf'; A|=can
    return L,M,A
