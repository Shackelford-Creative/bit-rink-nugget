"""screens.py: the mockups of the menu with teams, the crests and the box score (a record; crests.py
has the crests)."""
import sys, random; sys.path.insert(0,'/tmp/br/mk')
from crests import *
from PIL import Image
FONT={}
for l in open('/home/user/bit-rink-nugget/tools/art/font.txt'):
    if l.startswith('//') or len(l)<3: continue
    FONT[l[0]]=l[2:].strip().split('/')
FONT[' ']=['.....']*7
def text(a,x,y,s,sc=1,v=255):
    for ch in s:
        g=FONT.get(ch,FONT[' '])
        for r,row in enumerate(g):
            for c,p in enumerate(row):
                if p=='#':
                    for i in range(sc):
                        for j in range(sc): a.putpixel((x+c*sc+i,y+r*sc+j),v)
        x+=6*sc
def tw(s,sc=1): return (len(s)*6-1)*sc
def ctext(a,cx,y,s,sc=1,v=255): text(a,cx-tw(s,sc)//2,y,s,sc,v)
def rtext(a,rx,y,s,sc=1,v=255): text(a,rx-tw(s,sc),y,s,sc,v)
def rect(a,x0,y0,x1,y1,fill=None,edge=None):
    for y in range(y0,y1+1):
        for x in range(x0,x1+1):
            e=x in(x0,x1) or y in(y0,y1)
            if e and edge is not None: a.putpixel((x,y),edge)
            elif fill is not None: a.putpixel((x,y),fill)
def panel(a,x0,y0,x1,y1):
    rect(a,x0,y0,x1,y1,0,255); rect(a,x0+3,y0+3,x1-3,y1-3,None,255)
def crowd(a,seed=3):
    r=random.Random(seed)
    for y in range(0,a.height,2):
        for x in range(0,a.width,2):
            if r.random()<.14: a.putpixel((x,y),255); a.putpixel((min(x+1,a.width-1),y),255)
def crest(a,t,x,y,sc=1,mark=False,plate=True):
    bm=bitmap(art[t][1 if mark else 0],t,sc); n=len(bm)
    if plate: rect(a,x-2,y-2,x+n+1,y+n+1,255)
    for j,l in enumerate(bm):
        for i,v in enumerate(l):
            if v is not None: a.putpixel((x+i,y+j),0 if v else 255)
def new(): 
    a=Image.new('L',(512,342),0); crowd(a); return a
def save(a,name): a.save('/tmp/br/mk/'+name+'.png')
YOU,CPU='cardinals','wolves'

# 1. the menu with teams
a=new()
panel(a,96,14,415,84); ctext(a,256,24,'BIT RINK',5); ctext(a,256,68,'A RETRO HOCKEY GAME')
panel(a,96,92,415,330)
def teamrow(y,label,t,sel):
    rect(a,112,y,399,y+43,255 if sel else 0,255)
    v=0 if sel else 255
    text(a,120,y+5,label,1,v)
    crest(a,t,150,y+6,2,plate=not sel)
    text(a,196,y+15,title[t],2,v)
    text(a,124,y+22,'<',2,v); rtext(a,394,y+22,'>',2,v)
teamrow(102,'YOU',YOU,True); teamrow(150,'CPU',CPU,False)
def btn(x0,y,x1,s,sel):
    rect(a,x0,y,x1,y+25,255 if sel else 0,255); ctext(a,(x0+x1)//2,y+6,s,2,0 if sel else 255)
btn(112,200,195,'1 ON 1',0); btn(201,200,284,'2 ON 2',1); btn(290,200,399,'SHOOTOUT',0)
btn(112,232,203,'ROOKIE',0); btn(210,232,301,'PRO',1); btn(308,232,399,'LEGEND',0)
ctext(a,256,268,'UP AND DOWN: ROW   LEFT AND RIGHT: CHANGE')
ctext(a,256,282,'SPACE TO PLAY')
ctext(a,256,304,'B: BOX SCORES   T: SPEED TEST   Q: QUIT')
ctext(a,256,316,'V1.0.0')
save(a,'menu-teams')

# 2. the game's scoreboard with crests
g=Image.open('/mnt/project-files/nugget-linux-game/sticks-and-glass.png').crop((0,0,512,342))
sb=g.copy()
def sbrow(y,t):
    rect(sb,22,y-4,116,y+8,0)           # over YOU / CPU
    crest(sb,t,27,y+16,1)
    ctext(sb,65,y,code[t],1)
# find the label rows by looking: YOU at y~52, CPU ~110 (2x picture: 104/2, 220/2)
sbrow(50,YOU); sbrow(108,CPU)
save(sb,'game-crests')

# 3. the box score, over the rink at the end
b=g.copy()
x0,y0,x1,y1=60,26,451,316
panel(b,x0,y0,x1,y1)
ctext(b,256,y0+12,'YOU WIN!',3)
ctext(b,256,y0+40,'FINAL')
cy=y0+56
crest(b,YOU,120,cy,2); text(b,160,cy+9,'3',2); text(b,120,cy+38,title[YOU])
crest(b,CPU,360,cy,2); rtext(b,350,cy+9,'2',2); rtext(b,392,cy+38,title[CPU])
ctext(b,256,cy+9,'-',2)
ty=cy+58
rect(b,x0+12,ty-5,x1-12,ty-5,255)
cols=[('G',200),('SOG',250),('SV%',305),('FO',350),('FO%',405)]
for n,x in cols: rtext(b,x+x0-40,ty,n)
for i,(t,vals) in enumerate(((YOU,['3','9','.778','5','63']),(CPU,['2','9','.667','3','38']))):
    y=ty+14+i*16
    crest(b,t,x0+16,y-1,1,mark=True); text(b,x0+32,y,code[t])
    for (n,x),v in zip(cols,vals): rtext(b,x+x0-40,y,v)
sy=ty+52
rect(b,x0+12,sy-6,x1-12,sy-6,255)
text(b,x0+16,sy,'SKATER'); 
for n,x in (('G',300),('A',340),('P',380)): rtext(b,x+x0-40,sy,n)
rows=[(YOU,'YOU','2','1','3'),(YOU,'TEAMMATE','1','1','2'),(CPU,'WOL 1','1','1','2'),(CPU,'WOL 2','1','0','1')]
for i,(t,n,gg,aa,pp) in enumerate(rows):
    y=sy+13+i*13
    crest(b,t,x0+16,y-1,1,mark=True); text(b,x0+32,y,n)
    for v,x in ((gg,300),(aa,340),(pp,380)): rtext(b,x+x0-40,y,v)
ctext(b,256,y1-40,'RECORD ON PRO: 12 WINS, 7 LOSSES')
ctext(b,256,y1-22,'SPACE: PLAY AGAIN    M: MENU')
save(b,'box-score')

# 4. all fourteen, big and small
s=Image.new('L',(512,342),0)
ctext(s,256,8,'THE FOURTEEN TEAMS',2)
for i,t in enumerate(NAMES):
    x=12+(i%7)*71; y=36+(i//7)*152
    rect(s,x,y,x+64,y+140,0,255)
    crest(s,t,x+16,y+8,2)
    nm=title[t].replace('SCREWDRIVERS','SCREW- DRIVERS').split(' ')
    for k,w in enumerate(nm): ctext(s,x+32,y+50+k*10,w)
    crest(s,t,x+10,y+80,1); text(s,x+32,y+85,code[t])
    crest(s,t,x+14,y+108,1,mark=True); text(s,x+32,y+108,'MARK')
    text(s,x+6,y+126,'PICK SCORE'[:0])
save(s,'crests')

# the sheet William sees: four screens at 2x, with captions
caps=[('crests','THE 14 CRESTS: PICKER SIZE, SCOREBOARD SIZE, BOX SCORE MARK'),('menu-teams','MENU: PICK YOUR TEAM AND WHO YOU PLAY'),('game-crests','GAME: CRESTS ON THE SCOREBOARD'),('box-score','END OF THE GAME: BOX SCORE')]
S=Image.new('L',(2*1024+3*24,2*(684+40)+24),90)
for i,(n,c) in enumerate(caps):
    im=Image.open('/tmp/br/mk/%s.png'%n).resize((1024,684),0)
    x=24+(i%2)*(1024+24); y=24+(i//2)*(684+40)
    S.paste(im,(x,y+28)); text(S,x,y+4,c,2,255)
    im.save('/tmp/br/mk/%s-2x.png'%n)
S.save('/tmp/br/mk/teams-mockups.png')
