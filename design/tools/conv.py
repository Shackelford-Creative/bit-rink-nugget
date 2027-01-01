"""conv.py: turns the current game's own picture (native pixels) into black, white and dots at 1.5x,
for the mockups (a record)."""
from PIL import Image
import numpy as np
WHITE,DITH,BLACK,LDITH=0,1,2,3
def classify(n, interior=None):
    n=n.astype(int); r,g,b=n[...,0],n[...,1],n[...,2]
    lum=(r*3+g*6+b)//10
    ice=(lum>195)&((b-r>=12)|((r>=246)&(r<255)&(b==255)))
    red=(r>190)&(r-g>50)&(b<200)
    blue=(b>200)&(b-r>60)&(r<135)
    ice|=(b>225)&(b-r>60)&(r>=135)   # light blue scratches in the ice
    gold=(r>150)&(g>100)&(b<90)
    c=np.where(lum<70,BLACK,np.where(lum<140,DITH,WHITE))
    c[ice]=WHITE; c[red]=BLACK; c[blue]=DITH; c[gold]=BLACK
    sprite=~(ice|red|blue|gold)
    if interior is not None: sprite&=interior
    return c,sprite
def dilate(m):
    d=m.copy(); d[1:]|=m[:-1]; d[:-1]|=m[1:]; d[:,1:]|=m[:,:-1]; d[:,:-1]|=m[:,1:]; return d
def scale15(c):
    # 3x up, then 2x2 blocks down; the darkest class in a block wins if it fills half of it
    u=np.repeat(np.repeat(c,3,0),3,1); h,w=u.shape; h-=h%2; w-=w%2
    blk=u[:h,:w].reshape(h//2,2,w//2,2).transpose(0,2,1,3).reshape(h//2,w//2,4)
    out=np.zeros((h//2,w//2),int)
    for cls in (WHITE,LDITH,DITH,BLACK):
        out[(blk==cls).sum(2)>=2]=cls
    return out
def to1bit(c):
    h,w=c.shape; yy,xx=np.mgrid[0:h,0:w]
    out=np.ones((h,w),np.uint8)*255
    out[c==BLACK]=0
    out[(c==DITH)&(((xx+yy)&1)==0)]=0
    out[(c==LDITH)&((xx&1)==0)&((yy&1)==0)]=0
    return out
