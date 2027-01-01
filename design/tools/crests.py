"""crests.py: Bit Rink's 14 crests and marks, turned to black, white and dots."""
import re, glob
B='/home/user/bit-rink-apps/BitRink/'
src=''.join(open(f).read() for f in glob.glob(B+'*.swift'))
pal={m[1]:int(m[2].replace('_',''),16) for m in re.finditer(r'static let (\w+): UInt32 = (0x[0-9A-Fa-f_]+)',src)}
def val(x):
    x=x.strip()
    return int(x.replace('_',''),16) if x.startswith('0x') else pal[x.split('.')[-1]]
ramp={m[1]:(val(m[2]),val(m[3]),val(m[4])) for m in re.finditer(r'static let (\w+) = Ramp\(hi: ([^,]+), base: ([^,]+), dark: ([^)]+)\)',src)}
teams=re.search(r'enum HockeyTeam[^{]*\{\s*case ([^\n]+)\n\s*case ([^\n]+)',src); NAMES=[t.strip() for t in (teams[1]+','+teams[2]).split(',')]
cols={m[1]:(m[2],m[3],m[4]) for m in re.finditer(r'case \.(\w+): \(\.(\w+), \.(\w+), \.(\w+)\)',src)}
title={m[1]:m[2] for m in re.finditer(r'case \.(\w+): "([A-Z ]+)"',open(B+'Teams.swift').read().split('var goalieName')[0])}
code={m[1]:m[2] for m in re.finditer(r'case \.(\w+): "([A-Z]{3})"',open(B+'Teams.swift').read().split('var code')[1].split('}')[0])}
cs=open(B+'Crests.swift').read()
art={}
for m in re.finditer(r'case \.(\w+): \(\s*crest: \[(.*?)\],\s*mark: \[(.*?)\]\)',cs,re.S):
    art[m[1]]=[re.findall(r'"([^"]+)"',m[k]) for k in (2,3)]
def lum(c): r,g,b=c>>16&255,c>>8&255,c&255; return (.299*r+.587*g+.114*b)/255
def color(ch,t):
    j,tr,p=(ramp[x] for x in cols[t])
    w=ramp['white']
    return {'o':pal['ink'],'W':w[0],'w':w[1],'v':w[2],'1':j[0],'2':j[1],'3':j[2],'4':tr[0],'5':tr[1],'6':tr[2],'7':p[0],'8':p[1],'9':p[2],'Y':0xFFF08A,'y':pal['yellow'],'z':pal['gold'],'O':pal['orange']}.get(ch)
def tone(ch,t):
    """None clear, 0 black, 1 white, 2 dots (half), 3 light dots (a quarter black)"""
    c=color(ch,t)
    if c is None: return None
    if ch=='o': return 0
    l=lum(c)
    return 0 if l<.2 else 2 if l<.5 else 3 if l<.74 else 1
def bitmap(rows,t,scale):
    """rows of 0 white / 1 black / None clear, each art pixel scale x scale"""
    out=[]
    for y,row in enumerate(rows):
        for sy in range(scale):
            line=[]
            for x,ch in enumerate(row):
                for sx in range(scale):
                    k=tone(ch,t); X,Y=x*scale+sx,y*scale+sy
                    line.append(None if k is None else 1 if k==0 else 0 if k==1 else (X+Y)%2 if k==2 else int(X%2==0 and Y%2==0))
            out.append(line)
    return out
