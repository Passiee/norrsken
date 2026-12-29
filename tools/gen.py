#!/usr/bin/env python3
"""Generates all graphics, sky, font and music data -> build/data.c (plus a preview image)."""
import math, random, sys
from PIL import Image, ImageDraw
OUT = sys.argv[1] if len(sys.argv) > 1 else 'build'
random.seed(1985)

# ---------------------------------------------------------------- palette (RGB 0-7)
PAL = [(0,0,0),(0,1,2),(0,0,1),(0,0,1),(2,1,0),(4,2,1),(6,4,2),(7,7,7),
       (4,5,7),(4,4,5),(2,2,3),(6,1,1),(7,4,0),(7,7,2),(1,7,4),(6,2,6)]
def stcol(r, g, b):              # r,g,b 0..15 -> STE-compatible colour word
    f = lambda v: (v >> 1) | ((v & 1) << 3)
    return f(r) << 8 | f(g) << 4 | f(b)
CH = {'.':-1,'K':2,'b':4,'B':5,'t':6,'W':7,'s':8,'g':9,'G':10,'R':11,'O':12,'Y':13,'c':14,'m':15}

def art(txt, w):
    rows = [r for r in txt.strip('\n').split('\n')]
    for r in rows: assert len(r) <= w, (len(r), r)
    return [[CH[c] for c in r.ljust(w, '.')] for r in rows]
def canvas(w, h): return [[-1]*w for _ in range(h)]
def outline(px, col=2):
    h, w = len(px), len(px[0]); o = [r[:] for r in px]
    for y in range(h):
        for x in range(w):
            if px[y][x] < 0 and any(0<=y+j<h and 0<=x+i<w and px[y+j][x+i] >= 0
                                    for i,j in((1,0),(-1,0),(0,1),(0,-1))): o[y][x] = col
    return o

MOOSE = """
................t..t.t.....t.t..
...............tt.tt.t....tt.tt.
................ttttttt..tttttt.
.................tttttt..ttttt..
...................ttttttttt....
.....................tBBBt......
...................bBBBBBBB.....
..................BBBBBWWBBBB...
.......R....RR....BBBBBWKBBBBBB.
.....RRRR.RRRRRR.RRBBBBBBBBBBBBB
....RR..RRRR..RRRRRRBBBBBBBBBBKB
......WWWWW....RRRRRRBBBBBBBBBBB
.....gggggggBBBBRRRRBBB..bBBBBb.
.....gRRRRRgBBBBBBBBBBBb...bb...
.....gggggggBBBBBBBBBBBb...b....
.....GGGGGGGbBBBBBBBBBBb........
......GGGGG.bbBBBBBBBBBbb.......
...........bbbbBBBBBBBbbBBb.....
..........bBBb.bbbbbbbb..bBBK...
.........bBBb..bBb.........KK...
.......KbBb...bBb...............
.......KK....KBb................
.............KK.................
"""
def moose(f):
    p = art(MOOSE, 32)
    fl = [["OO...","YYO..","WYYO.","YYO..","OO..."],["O....","YOO..","YYOOO","YOO..","O...."]][f]
    for j, r in enumerate(fl):
        r = r[::-1]
        for i, c in enumerate(r):
            if CH[c] >= 0: p[12+j-0][i] = CH[c]
    if f:                                   # hind legs kick a bit
        for y in (20, 21): p[y] = p[y][1:] + [-1]
    p.append([-1]*32)
    return outline(p)

def ell(px, cx, cy, rx, ry, fn):
    for y in range(len(px)):
        for x in range(len(px[0])):
            dx, dy = (x+.5-cx)/rx, (y+.5-cy)/ry
            if dx*dx+dy*dy <= 1:
                c = fn(dx, dy, x, y)
                if c is not None: px[y][x] = c
def dome(dx, dy, x, y): return 7 if (dx+.45)**2+(dy+.45)**2 < .06 else (8 if dx+dy < -.1 else 14)
def saucer(f, body):
    p = canvas(32, 15); hi, mid, lo, lamp = body
    ell(p, 16, 6, 6.5, 5.5, dome)
    ell(p, 16, 8.5, 14.5, 4.2, lambda dx,dy,x,y: hi if dy < -.45 else (mid if dy < .25 else lo))
    for i, x in enumerate((4, 9, 14, 19, 24)):
        c = lamp if (i+f) & 1 else 7
        p[8][x+1] = p[8][x+2] = c
    ell(p, 16, 12.5, 5, 1.6, lambda *a: 10)
    return outline(p)
CRYSTAL = """
.......W........
....W..s..W.....
.....s.W.s......
..W...sWs...W...
...s...W...s....
....ssscsss.....
..s..scccs..s...
WsWsWccWccWsWsW.
..s..scccs..s...
....ssscsss.....
...s...W...s....
..W...sWs...W...
.....s.W.s......
....W..s..W.....
.......W........
"""
DIVER = """
..........mm....
........mmmm....
......RmmmGG....
...RRRRRRmmGG...
.WRRRRRRRRRggOO.
WWsKKRRRRRRgggYO
.WRRRRRRRRRggOO.
...RRRRRRmmGG...
......RmmmGG....
........mmmm....
..........mm....
"""
BUN = """
....bBBBBb......
..bBBttttBBb....
.bBttWttttWBb...
.BttBBBBBBttBb..
bBtBBtttWBttBb..
bBWBttBBttBtBb..
bBtBtWBbtBBtBb..
bBtBBttttBWtBb..
.BttBBBBBBttBb..
.bBtttWttttBb...
..bBBttttBBb....
....bBBBBb......
"""
COFFEE = """
...W...W........
..W...W...W.....
...W...W...W....
..W...W...W.....
................
RRRRRRRRRRR.....
RbbbbbbbbbRRR...
RRRRRRRRRRR..R..
RRWRRRRRWRR..R..
RRRRRRRRRRR..R..
RRWRRRRRWRRRR...
RRRWWWWWRRR.....
.RRRRRRRRR......
..RRRRRRR.......
"""
def expl(f):
    p = canvas(16, 16); r = [4, 6.5, 7.8, 7.8][f]
    for y in range(16):
        for x in range(16):
            d = math.hypot(x-7.5, y-7.5) + random.uniform(-1, 1)
            if d < r:
                q = d/r
                c = 7 if q < [.7,.4,.0,0][f] else 13 if q < [1,.7,.35,0][f] else 12 if q < [1,1,.7,.4][f] else 11
                if f == 2 and q < .3: continue
                if f == 3 and (q < .6 or random.random() < .5): continue
                p[y][x] = c
    return p
SHOT = """
.ccccccccccc....
ccWWWWWWWWWWWc..
.ccccccccccc....
"""
EBUL = """
..mm....
.mYYm...
mYWWYm..
mYWWYm..
.mYYm...
..mm....
"""
def boss():
    p = canvas(64, 40)
    ell(p, 32, 13, 14, 12, dome)
    ell(p, 34, 14, 3.5, 5, lambda *a: 10)              # someone is peeking out
    p[12][32] = p[12][35] = 13
    ell(p, 32, 21, 31, 9.5, lambda dx,dy,x,y: 8 if dy < -.6 else 9 if dy < -.05 else 15 if dy < .15 else 10)
    for x in range(5, 60, 6):
        for i in (0,1):
            for j in (0,1): p[20+j][x+i] = 13 if (x//6) & 1 else 7
    ell(p, 32, 30, 15, 5, lambda dx,dy,x,y: 10 if dy < .2 else 11)
    ell(p, 32, 34, 7, 4, lambda dx,dy,x,y: 12 if abs(dx) > .5 else 13)
    return outline(p)

NAMES = ['MOOSE0','MOOSE1','SAUCER0','SAUCER1','GUNNER0','GUNNER1','CRYSTAL','DIVER','BUN','COFFEE',
         'EXPL0','EXPL1','EXPL2','EXPL3','SHOT','EBUL','BOSS']
SPR = [moose(0), moose(1), saucer(0,(7,9,10,14)), saucer(1,(7,9,10,14)), saucer(0,(13,12,11,15)), saucer(1,(13,12,11,15)),
       outline(art(CRYSTAL,16)), outline(art(DIVER,16)), outline(art(BUN,16)), outline(art(COFFEE,16)),
       expl(0), expl(1), expl(2), expl(3), art(SHOT,16), art(EBUL,16), boss()]

# ---------------------------------------------------------------- 5x7 font, emboldened
F = {
'A':"0E11111F111111",'B':"1E11111E11111E",'C':"0E11101010110E",'D':"1E11111111111E",'E':"1F10101E10101F",
'F':"1F10101E101010",'G':"0E11101713110F",'H':"1111111F111111",'I':"0E04040404040E",'J':"0702020202120C",
'K':"11121418141211",'L':"1010101010101F",'M':"111B1515111111",'N':"11191513111111",'O':"0E11111111110E",
'P':"1E11111E101010",'Q':"0E11111115120D",'R':"1E11111E141211",'S':"0F10100E01011E",'T':"1F040404040404",
'U':"1111111111110E",'V':"11111111110A04",'W':"11111115151B11",'X':"11110A040A1111",'Y':"11110A04040404",
'Z':"1F01020408101F",'0':"0E11131519110E",'1':"040C040404040E",'2':"0E11010204081F",'3':"1F02040201110E",
'4':"02060A121F0202",'5':"1F101E0101110E",'6':"0608101E11110E",'7':"1F010204080808",'8':"0E11110E11110E",
'9':"0E11110F01020C",'.':"00000000000C0C",',':"000000000C0408",':':"000C0C000C0C00",'!':"04040404040004",
'-':"0000001F000000",'+':"0004041F040400",'/':"00010204081000",'?':"0E110102040004","'":"0C040800000000",
'(':"02040808080402",')':"08040202020408",'#':"0A1F1F1F0E0400",'=':"1F1F1F1F1F1F1F",'_':"00000000000000",
'[':"04000E111F1111",'\\':"11040A111F1111",']':"0A000E1111110E"}   # [ = Å  \ = Ä  ] = Ö  # = heart
def glyph(c):
    if c not in F: return [0]*8
    s = F[c]; r = [int(s[i:i+2],16) for i in range(0,14,2)]
    return [((v<<2)|(v<<1)) & 0xff for v in r]+[0]
FONT = [b for c in range(32,96) for b in glyph(chr(c))]

# ---------------------------------------------------------------- logo
def logo():
    W, H = 288, 34; im = Image.new('L',(W,H),0); d = ImageDraw.Draw(im)
    for n, c in enumerate("NORRSKEN"):
        s = F[c]
        for r in range(7):
            v = int(s[r*2:r*2+2],16)
            for b in range(5):
                if v >> (4-b) & 1:
                    x = 6+n*35+b*6+(6-r); y = 1+r*4
                    d.rectangle([x,y,x+6,y+3],fill=1)
    g = im.load(); p = canvas(W,H)
    grad = [7,7,7,8,8,7,14,14,8,14,14,14,14,15,14,14,15,15,14,15,15,15,15,11,15,15,11,11,15,11,11,11]
    for y in range(H):
        for x in range(W):
            if g[x,y]: p[y][x] = 7 if (y==0 or not g[x,y-1]) else grad[min(y,31)]
    q = [r[:] for r in p]
    for y in range(H):
        for x in range(W):
            if p[y][x] < 0 and y > 1 and x > 1 and p[y-2][x-2] >= 0: q[y][x] = 10
    return outline(q)
LOGO = logo()

# ---------------------------------------------------------------- landscape, 512 px wide, seamless
def far():
    W, H = 512, 48; hs = []
    for x in range(W):
        a = 2*math.pi*x/W
        t = 14+7*math.sin(a*2+1)+6*math.sin(a*3)+4*abs(math.sin(a*8+.5))+3*abs(math.sin(a*19))
        hs.append(max(3, min(42, int(t+4))))
    rows = [[1 if y >= H-hs[x] else 0 for x in range(W)] for y in range(H)]
    for x in range(W):                      # light plays on the snowy ridges
        top = H-hs[x]
        if hs[x] > 20:
            for y in range(top+2, min(H, top+2+(hs[x]-20)//2)):
                if (x+y*2) % 4 == 0 and hs[(x+1)%W] >= hs[x]: rows[y][x] = 0
    return rows
def near():
    W, H = 512, 24; rows = [[0]*W for _ in range(H)]
    g = [int(5+2*math.sin(2*math.pi*x*2/W)+1.5*math.sin(2*math.pi*x*5/W)) for x in range(W)]
    for x in range(W):
        for y in range(H-g[x], H): rows[y][x] = 1
    x = 4
    while x < W-8:
        if 200 < x < 236: x = 240; continue
        h = random.randint(8, 17); base = H-g[x]+1
        for i in range(h):
            y = base-h+i; w = (i % 5)*0.55 + i*0.28
            for dx in range(-int(w), int(w)+1):
                if 0 <= y < H: rows[y][(x+dx) % W] = 1
        x += random.choice((5, 7, 9, 12, 26, 38))
    b = H-g[218]                             # the cabin
    for y in range(b-7, b+2):
        for xx in range(208, 228): rows[y][xx] = 1
    for i in range(6):
        for xx in range(206+i*2, 230-i*2): rows[b-8-i][xx] = 1
    for y in range(b-15, b-8):
        for xx in (222, 223, 224): rows[y][xx] = 1
    for x0 in (211, 221):
        for y in range(b-5, b-2):
            for xx in range(x0, x0+4): rows[y][xx] = 0
    return rows
FAR, NEAR = far(), near()

# ---------------------------------------------------------------- aurora: 3 themes x 48 frames x 100 colours
NF, NL = 48, 100
def aurora(theme):
    A, B = [((1,15,7),(9,3,14)), ((13,3,14),(2,8,15)), ((15,6,2),(3,14,8))][theme]
    fr = []
    for f in range(NF):
        t = 2*math.pi*f/NF; ln = []
        for i in range(NL):
            y = i*2; sky = 1+y/70
            env = math.exp(-((y-58-10*math.sin(t))/34)**2)
            a = max(0, math.sin(y/13+t)*.5+math.sin(y/7.3-2*t)*.3+.45)*env
            b = max(0, math.sin(y/17-t+2)*.6+.35)*math.exp(-((y-88)/38)**2)*.8
            base = (sky*.25, sky*.6, 2+sky*1.8)
            c = [base[k]*(1-min(1,a+b)*.7)+A[k]*a+B[k]*b for k in range(3)]
            if y >= 180: c = [0, 0, 3]
            elif y > 150: q = (180-y)/30; c = [c[0]*q, c[1]*q, c[2]*q+3*(1-q)]
            dith = (.25 if i & 1 else -.25)
            ln.append(stcol(*[max(0,min(15,int(v*.68+.5+dith))) for v in c]))
        fr.append(ln)
    return fr
AUR = [aurora(k) for k in range(3)]

# ---------------------------------------------------------------- music (D minor)
N = {'C':0,'D':2,'E':4,'F':5,'G':7,'A':9,'B':11}
def note(s):                                 # 'D5','C#5','Bb4' -> index from C1
    p = N[s[0]]; s = s[1:]
    if s[0] == '#': p += 1; s = s[1:]
    elif s[0] == 'b': p -= 1; s = s[1:]
    return p+12*(int(s)-1)+1                 # 0 = hold
PER = [0]+[min(4095, round(125000/(32.7032*2**(n/12)))) for n in range(84)]
CHD = {'Dm':('D',0,3,7),'F':('F',0,4,7),'C':('C',0,4,7),'Bb':('Bb',0,4,7),'Gm':('G',0,3,7),'A':('A',0,4,7),'Am':('A',0,3,7)}
SONG = [
 ("Dm Dm F C",  "D5 . . . F5 . E5 . D5 . . . A4 . . . C5 . . . F5 . A5 . G5 . . . E5 . . ."),
 ("Bb F Gm A",  "F5 . . . D5 . F5 . A5 . . . F5 . C5 . Bb4 . D5 . G5 . F5 . E5 . . . C#5 . . ."),
 ("Dm Dm F C",  "D5 . E5 . F5 . A5 . D5 . . . A4 . D5 . C5 . . . F5 . A5 . C6 . Bb5 . A5 . G5 ."),
 ("Bb C Dm Dm", "F5 . . . D5 . F5 . E5 . . . C5 . E5 . D5 . . . . . A4 . D5 . . . . . . ."),
 ("F C Dm Bb",  "A5 . . A5 C6 . A5 . G5 . . E5 G5 . . . F5 . . D5 F5 . A5 . F5 . . . D5 . . ."),
 ("F C Gm A",   "A5 . . A5 C6 . A5 . G5 . . E5 C5 . E5 . D5 . G5 . Bb5 . A5 . A5 . G5 . E5 . C#5 ."),
 ("F C Dm Bb",  "C6 . . A5 C6 . D6 . C6 . . G5 E5 . G5 . A5 . . F5 D5 . F5 . D5 . F5 . Bb5 . . ."),
 ("Gm A Dm Dm", "Bb5 . A5 . G5 . F5 . E5 . C#5 . E5 . A5 . D5 . . . F5 . A5 . D6 . . . . . . ."),
]
LEAD, CHORD = [], []
for ch, ld in SONG:
    l = ld.split(); assert len(l) == 32, len(l)
    LEAD.append([0 if x == '.' else note(x) for x in l])
    CHORD.append([[note(CHD[c][0]+'2'), CHD[c][2], CHD[c][3]] for c in ch.split()])

# ---------------------------------------------------------------- write C
POOL = sum((len(p[0])//16+1)*12*len(p)*(8 if n == 'BOSS' else 16) for n, p in zip(NAMES, SPR))   # pre-shifted sprites
def words(px):
    o = []
    for r in px:
        for c in range(0, len(r), 16):
            s = r[c:c+16]; o.append(sum((v < 0) << (15-i) for i, v in enumerate(s)))
            for p in range(4): o.append(sum((v >= 0 and v >> p & 1) << (15-i) for i, v in enumerate(s)))
    return o
def bits(rows): return [sum(r[c+i] << (15-i) for i in range(16)) for r in rows for c in range(0, len(r), 16)]
def arr(t, n, d): return f"const {t} {n}[] = {{{','.join(map(str,d))}}};\n"
s = '#include "data.h"\n'
for n, p in zip(NAMES, SPR): s += arr('u16', 'g_'+n, words(p))
s += "const SprSrc spr_src[] = {" + ",".join(f"{{{len(p[0])//16},{len(p)},g_{n}}}" for n, p in zip(NAMES, SPR)) + "};\n"
s += arr('u16','logo_src',words(LOGO)) + arr('u8','font',FONT) + arr('u16','far_src',bits(FAR)) + arr('u16','near_src',bits(NEAR))
s += arr('u16','aurora',[v for a in AUR for f in a for v in f])
s += arr('u16','palette',[stcol(*[v*2+(v==7) for v in c]) for c in PAL])
s += arr('s16','sintab',[round(127*math.sin(2*math.pi*i/256)) for i in range(256)])
s += arr('u16','periods',PER) + arr('u8','lead',[v for l in LEAD for v in l]) + arr('u8','chords',[v for p in CHORD for c in p for v in c])
open(OUT+'/data.c','w').write(s)
h = """#ifndef DATA_H
#define DATA_H
typedef unsigned char u8; typedef signed char s8; typedef unsigned short u16; typedef short s16; typedef unsigned long u32;
typedef struct { u16 w, h; const u16 *d; } SprSrc;
extern const SprSrc spr_src[]; extern const u16 logo_src[], far_src[], near_src[], aurora[], palette[], periods[];
extern const u8 font[], lead[], chords[]; extern const s16 sintab[];
"""
h += "enum {" + ",".join('S_'+n for n in NAMES) + ",NSPR};\n"
h += f"#define AUR_FRAMES {NF}\n#define AUR_LINES {NL}\n#define NPAT {len(SONG)}\n#define POOL_SIZE {POOL}\n#define LOGO_W {len(LOGO[0])//16}\n#define LOGO_H {len(LOGO)}\n#endif\n"
open(OUT+'/data.h','w').write(h)

# ---------------------------------------------------------------- preview
im = Image.new('RGB',(330,150),(20,60,60)); x = y = 2; rh = 0
for p in SPR+[LOGO]:
    if x+len(p[0]) > 328: x = 2; y += rh+2; rh = 0
    for j, r in enumerate(p):
        for i, v in enumerate(r):
            if v >= 0: im.putpixel((x+i,y+j), tuple(c*36 for c in PAL[v]))
    x += len(p[0])+2; rh = max(rh, len(p))
im.resize((1320,600),0).save(OUT+'/preview.png')
