"""compose8.py: the same mockups from the 8-bit look, which wasn't the one picked (a record)."""
import sys
sys.path.insert(0,'/home/user/nugget/mock')
exec(open('/home/user/nugget/mock/compose.py').read().split('# ================= game screen')[0])
OUT='/mnt/project-files/nugget-linux-mockups'
PAL={(252,252,252):WHITE,(0,0,0):BLACK,(248,56,0):BLACK,(0,88,248):DITH,(248,184,0):BLACK,(124,124,124):DITH,
     (0,168,68):DITH,(188,188,188):LDITH,(164,228,252):LDITH,(172,124,0):BLACK,(88,216,84):LDITH,(248,216,120):WHITE}
def pal(n):
    n=n.astype(int); lum=(n[...,0]*3+n[...,1]*6+n[...,2])//10
    c=np.where(lum<50,BLACK,np.where(lum<130,DITH,np.where(lum<176,LDITH,WHITE)))
    for k,v in PAL.items(): c[(n==np.array(k)).all(2)]=v
    return c
def put(a,c,x,y,scale,key=None):
    c=np.repeat(np.repeat(c,scale,0),scale,1); bits=to1bit(c); h,w=bits.shape
    if key is None: a[y:y+h,x:x+w]=bits
    else:
        m=c!=key; a[y:y+h,x:x+w][m]=bits[m]
def crowd8(a,x0,y0,x1,y1,seed=1,dens=0.5):
    rnd=random.Random(seed)       # the 8-bit crowd: square dots on a grid
    for y in range(y0,y1-2,5):
        for x in range(x0,x1-2,5):
            if rnd.random()<dens: a[y:y+3,x:x+3]=255
def dots(a,x,y,s,scale=3):
    for ch in s:
        gl=FONT.get(ch)
        if gl:
            for r,row in enumerate(gl):
                for cc,p in enumerate(row):
                    if p=='#': a[y+r*scale:y+r*scale+scale-1, x+cc*scale:x+cc*scale+scale-1]=255
        x+=6*scale
# ================= game screen, laid out as the 8-bit look is on Apple TV
g=np.zeros((H,W),np.uint8)
crowd8(g,2,12,W,H-10,seed=5)
n=np.array(Image.open('game8_native.png'))
RX,RY=130,15; NX,NY=6,56
put(g,pal(n[NY:NY+104,NX:NX+84]),RX,RY,3)
# scoreboard, top right
box(g,390,14,506,104,0); box(g,392,16,504,102,0)
text(g,398,24,'NUT HEADS'); dots(g,488,20,'0',2)
text(g,398,44,'SCREWDRIVERS'); dots(g,488,40,'0',2)
g[59:60,396:500]=255
dots(g,398,68,'0:56',3); text(g,478,72,'P1',2)
# keys, bottom left (the TV's box of remote hints)
box(g,6,236,124,328,0)
for i,(k,wd) in enumerate((('ARROWS','SKATE'),('SPACE','SHOOT'),('X','PASS'),('C','PASS BACK'),('G','PULL GOALIE'),('P','PAUSE'))):
    y=243+i*14; text(g,12,y,k); x=12+tw(k)+6; text(g,x,y,wd)
    g[y-2:y+9,10:12+tw(k)+3]=255-g[y-2:y+9,10:12+tw(k)+3]
# game type, bottom right
box(g,390,290,506,328,0); ctext(g,448,302,'2 ON 2',2)
Image.fromarray(g).save(OUT+'/mac-plus-game-8bit.png')

# ================= main menu, laid out as the 8-bit menu is
M8='/home/user/nugget/mock/menu8.png'
m=np.zeros((H,W),np.uint8)
crowd8(m,2,4,110,280,seed=9); crowd8(m,404,4,W,280,seed=11)
ln=np.array(grab(M8,(725,73,1200,152),9.5)).astype(int); ll=(ln[...,0]*3+ln[...,1]*6+ln[...,2])//10
lg=np.where(ll<40,BLACK,np.where(ll<130,DITH,WHITE))
put(m,lg,W//2-lg.shape[1]*2,12,4,key=BLACK)
box(m,118,62,252,276); text(m,124,68,'YOUR MATCHUP')
box(m,124,80,178,178,0); box(m,126,82,176,176,0); box(m,192,80,246,178,0)     # the chosen side: a double edge
def art(bx,cx,y):
    a_=np.array(grab(M8,bx,4.75)).astype(int); bg=(np.abs(a_-a_[0,0]).sum(2)<12)
    c=pal(a_); c[bg]=BLACK; bits=to1bit(np.repeat(np.repeat(c,2,0),2,1))
    bits[np.repeat(np.repeat(dilate(~bg)&bg,2,0),2,1)]=255        # a white edge, so black outlines show on black
    m[y:y+bits.shape[0],cx-bits.shape[1]//2:cx-bits.shape[1]//2+bits.shape[1]]=bits
art((488,328,612,408),151,98); art((748,328,872,408),219,98)
ctext(m,151,86,'YOU'); ctext(m,219,86,'CPU')
ctext(m,151,136,'NUT'); ctext(m,151,146,'HEADS'); ctext(m,219,136,'SCREW'); ctext(m,219,146,'DRIVERS')
for cx in (151,219):
    for dx,ch in ((-12,'<'),(12,'>')):
        box(m,cx+dx-10,158,cx+dx+10,174,0)
        for k in range(5):
            half=k if ch=='<' else 4-k; m[166-half:167+half, cx+dx-2+k]=255
ctext(m,185,124,'VS')
text(m,124,186,'CPU LEVEL')
button(m,124,198,164,218,'ROOKIE'); button(m,166,198,204,218,'PRO',selected=True); button(m,206,198,246,218,'LEGEND')
text(m,124,228,'ARROWS MOVE'); text(m,124,240,'RETURN CHOOSES'); text(m,124,252,'Q QUITS')
box(m,260,62,394,276); text(m,266,68,'PLAY')
button(m,266,80,326,108,'1 ON 1',selected=True); button(m,328,80,388,108,'2 ON 2')
button(m,266,112,388,140,'SHOOTOUT',2)
button(m,266,204,326,224,'STATS'); button(m,328,204,388,224,'HOW TO')
button(m,266,228,326,248,'SETTINGS'); button(m,328,228,388,248,'ABOUT')
# the ice along the bottom
m[284:288,:]=255; m[288:290,:]=0; m[290:,:]=255
yy,xx=np.mgrid[0:H,0:W]
for x0 in (176,330): m[290:,x0:x0+6][((xx[290:,x0:x0+6]+yy[290:,x0:x0+6])&1)==0]=0
m[290:,253:259]=0
for cx in (60,452):
    d=np.hypot(xx-cx,yy-350); m[(yy>=290)&(d>38)&(d<41)]=0
sk=pal(np.array(grab(M8,(330,850,640,1030),12)))
put(m,sk,86,342-sk.shape[0]*3,3,key=WHITE)
Image.fromarray(m).save(OUT+'/mac-plus-menu-8bit.png')
