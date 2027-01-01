"""compose.py: the first mockups, from the current game's pictures (kept as a record: its paths are
those of the machine it ran on, and nothing builds from it)."""
import re, sys, random
sys.path.insert(0,'/home/user/nugget/mock')
from conv import *
REPO='/home/user/bit-rink-apps'
OUT='/mnt/project-files/nugget-linux-mockups'
W,H=512,342
# ---- the game's own 5x7 font
src=open(REPO+'/BitRink/PixelFont.swift').read()
first=src[src.index('private static let source'):]
first=first[:first.index(']\n')]
FONT={m.group(1):m.group(2).split('/') for m in re.finditer(r'"(.)": "([.#/]+)"',first)}
def text(a,x,y,s,scale=1,v=255,spacing=6):
    for ch in s:
        g=FONT.get(ch)
        if g:
            for r,row in enumerate(g):
                for c,p in enumerate(row):
                    if p=='#': a[y+r*scale:y+(r+1)*scale, x+c*scale:x+(c+1)*scale]=v
        x+=spacing*scale
def tw(s,scale=1): return (len(s)*6-1)*scale
def ctext(a,cx,y,s,scale=1,v=255): text(a,cx-tw(s,scale)//2,y,s,scale,v)
def box(a,x0,y0,x1,y1,fill=0,edge=255):
    a[y0:y1,x0:x1]=edge; a[y0+1:y1-1,x0+1:x1-1]=fill
def button(a,x0,y0,x1,y1,label,scale=1,selected=False):
    box(a,x0,y0,x1,y1,255 if selected else 0)
    if not selected: a[y1-3:y1-1,x0+1:x1-1][::2, ::2]=255   # a hint of the current buttons' lower edge
    ctext(a,(x0+x1)//2,(y0+y1)//2-(7*scale)//2-(0 if selected else 1),label,scale,0 if selected else 255)
def crowd(a,x0,y0,x1,y1,seed=1,dens=0.16):
    rnd=random.Random(seed)
    for y in range(y0,y1-1,3):
        for x in range(x0+(y//3%2),x1-1,3):
            if rnd.random()<dens: a[y:y+2,x:x+2]=255
def tone(img,bg_dark=True):
    n=np.array(img.convert('RGB')).astype(int); r,g,b=n[...,0],n[...,1],n[...,2]; lum=(r*3+g*6+b)//10
    return np.where(lum<60,BLACK,np.where(lum<140,DITH,WHITE))
def paste(a,c,x,y,scale=2,keyblack=False):
    c=np.repeat(np.repeat(c,scale,0),scale,1); bits=to1bit(c); h,w=bits.shape
    if keyblack:
        m=c!=BLACK; a[y:y+h,x:x+w][m]=bits[m]
    else: a[y:y+h,x:x+w]=bits
def grab(path,box_,s):
    im=Image.open(path).convert('RGB').crop(box_); w,h=im.size
    n=np.array(im); xs=[int((i+.5)*s) for i in range(int(w/s))]; ys=[int((j+.5)*s) for j in range(int(h/s))]
    return Image.fromarray(n[np.ix_(ys,xs)])
TV=REPO+'/AppStore/Screenshots/AppleTV/7-menu.png'

# ================= game screen
g=np.zeros((H,W),np.uint8)
crowd(g,0,0,W,H,seed=3)
n=np.array(Image.open('game_native.png'))[113:321,12:180]
hh,ww=n.shape[:2]; yy,xx=np.mgrid[0:hh,0:ww]
c,spr=classify(n,(xx>=11)&(xx<ww-11)&(yy>=12)&(yy<hh-12))
c[dilate(spr)&~spr]=BLACK
rink=to1bit(scale15(c)); RX,RY=130,15
g[RY:RY+312,RX:RX+252]=rink
# scoreboard, left: the current one's parts stacked
box(g,6,40,124,262); box(g,9,43,121,259)
def dots(a,x,y,s,scale=4):   # dot-matrix numerals like the current scoreboard
    for ch in s:
        gl=FONT.get(ch)
        if gl:
            for r,row in enumerate(gl):
                for cc,p in enumerate(row):
                    if p=='#': a[y+r*scale:y+r*scale+scale-1, x+cc*scale:x+cc*scale+scale-1]=255
        x+=6*scale
ctext(g,65,50,'NUT HEADS'); dots(g,55,62,'0')
g[96:97,14:116]=255
ctext(g,65,104,'SCREWDRIVERS'); dots(g,55,116,'0')
g[150:151,14:116]=255
dots(g,65-(4*24-4)//2,160,'0:52'); ctext(g,65,196,'P1',2)
g[218:219,14:116]=255
ctext(g,65,228,'2 ON 2'); ctext(g,65,242,'PRO')
# keys, right: where the touch controls are today
box(g,388,40,506,262); box(g,391,43,503,259)
ctext(g,447,52,'KEYS')
rows=[('ARROWS','SKATE'),('SPACE','SHOOT'),('X','PASS'),('C','PASS BACK'),('G','PULL GOALIE'),('P','PAUSE')]
for i,(k,wd) in enumerate(rows):
    y=72+i*30; box(g,398,y,496,y+24,0); text(g,403,y+3,k); text(g,403,y+13,wd)
    g[y+1:y+11,399:495]=255-g[y+1:y+11,399:495] if i==1 else g[y+1:y+11,399:495]
Image.fromarray(g).save(OUT+'/mac-plus-game.png')

# ================= main menu
m=np.zeros((H,W),np.uint8)
crowd(m,0,0,W,286,seed=7)
logo=grab(TV,(1380,150,2400,380),12.4)
lc=tone(logo); lx=W//2-lc.shape[1]*3//2; m[6:14+lc.shape[0]*3,lx-8:lx+lc.shape[1]*3+8]=0; paste(m,lc,lx,10,3,keyblack=True)
# left panel: your matchup, CPU level
box(m,20,78,250,278)
text(m,28,86,'YOUR MATCHUP')
you=tone(grab(TV,(1037,672,1248,816),5)); cpu=tone(grab(TV,(1536,672,1747,816),5))
box(m,28,98,128,200,0); box(m,142,98,242,200,255)
ctext(m,78,103,'YOU')
yn=np.array(grab(TV,(1037,672,1248,816),5)).astype(int); bgc=yn[0,0]; ym=(np.abs(yn-bgc).sum(2)>30)
yc=you.copy(); yc[~ym]=BLACK; edge=dilate(ym)&~ym
big=np.repeat(np.repeat(yc,2,0),2,1); bits=to1bit(big); e2=np.repeat(np.repeat(edge,2,0),2,1); bits[e2]=255
ys_,xs_=113,78-you.shape[1]; m[ys_:ys_+bits.shape[0],xs_:xs_+bits.shape[1]]=bits; ctext(m,78,172,'RUBBER DUCKS')
ctext(m,192,103,'CPU',v=0); paste(m,cpu,192-cpu.shape[1],113,2); ctext(m,192,172,'THUNDER HAWKS',v=0)
for cx,inv in ((78,False),(192,True)):
    for dx,ch in ((-14,'<'),(14,'>')):
        box(m,cx+dx-11,182,cx+dx+11,197,0)
        for k in range(5):
            xx0=cx+dx-2+k; half=k if ch=='<' else 4-k
            m[189-half:190+half, xx0:xx0+1]=255
ctext(m,135,146,'VS')
text(m,28,210,'CPU LEVEL')
button(m,28,222,98,246,'ROOKIE'); button(m,100,222,170,246,'PRO',selected=True); button(m,172,222,242,246,'LEGEND')
text(m,28,256,'ARROWS AND RETURN TO CHOOSE')
# right panel: play, then the other pages
box(m,262,78,492,278)
text(m,270,86,'PLAY')
button(m,270,98,376,130,'1 ON 1',2,selected=True); button(m,378,98,484,130,'2 ON 2',2)
button(m,270,134,484,166,'SHOOTOUT',2)
button(m,270,186,376,210,'STATS'); button(m,378,186,484,210,'HOW TO PLAY')
button(m,270,214,376,238,'SETTINGS'); button(m,378,214,484,238,'ABOUT')
text(m,270,256,'Q TO QUIT')
# the ice along the bottom, as the current menu has
m[286:290,:]=255; m[290:292,:]=0; m[292:,:]=255
yy,xx=np.mgrid[0:H,0:W]
for x0 in (166,340): m[292:,x0:x0+8][((xx[292:,x0:x0+8]+yy[292:,x0:x0+8])&1)==0]=0
m[292:,252:260]=0
for cx in (70,442):
    d=np.hypot(xx-cx,yy-352); m[(yy>=292)&(d>38)&(d<41)]=0
sk=tone(grab(TV,(0,1730,330,2060),9.6))   # the skater waiting at the boards in the current menu
Image.fromarray(m).save(OUT+'/mac-plus-menu.png')
