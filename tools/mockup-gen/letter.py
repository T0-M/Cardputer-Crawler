import numpy as np
from PIL import Image, ImageDraw, ImageFont
from hd import *
import sprites as S, scenes as SC
def letter_sprite(ch,size=64):
    f=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf',size)
    im=Image.new('L',(size,size),0); d=ImageDraw.Draw(im)
    bb=d.textbbox((0,0),ch,font=f); w=bb[2]-bb[0]; h=bb[3]-bb[1]
    im=Image.new('L',(w+6,h+6),0); d=ImageDraw.Draw(im); d.text((3-bb[0],3-bb[1]),ch,font=f,fill=255)
    a=np.asarray(im)>100
    H,W=a.shape; Y,X=np.mgrid[0:H,0:W]
    L=0.75-0.4*(Y/H)+0.18*(fbm(X*0.15,Y*0.15)-0.5)
    M=np.full((H,W),'fur',dtype=object)
    return L,M,a
b=Buf(320,132)
L,M,A=letter_sprite('d'); jk=dict(L=L,M=M,A=A,pos=(4.5,4.35),h=0.75,oid=50,gain=1.1)
L2,M2,A2=letter_sprite('!'); po=dict(L=L2,M=M2,A=A2,pos=(3.5,3.5),h=0.22,oid=51,gain=1.1)
R=dict(DUN); R['fur']=ramp((92,62,20),(160,116,40),(214,170,70),(246,216,130))
raycast(b,SC.RMAP,(4.5,5.85),(0,-1),125,lit=True,sprites=[po,jk],stairs=(5,3))
img=SC.compose(dither(b,R))
ui(img,'A jackal snarls. Another flanks you!','HP:11(16) Pw:5(5) AC:6 XL:1 $:12 T:351',SC.S2,right='d')
img.save('B2_room_letters.png'); img.resize((960,510),Image.NEAREST).save('B2_room_letters_x3.png')
