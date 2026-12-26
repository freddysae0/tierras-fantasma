"""The harbour of the login screen: python tools/art/gen_harbour.py

San Borondón at dusk, with the walled town, the tear in the sky and, under
the water, what the island really is. Writes client/assets/ui/menu/harbour.svg
and ship.svg; the ship and the eye move, so they are not in the first one.
"""
import math
import random
from pathlib import Path

INK = "#1b1220"
OUT = Path(__file__).resolve().parents[2] / "client" / "assets" / "ui" / "menu"
NOTE = "<!-- Drawn for Tierras Fantasma by tools/art/gen_harbour.py. -->\n"


def p(d, f="none", s=INK, w=4, x=""):
    return f'<path d="{d}" fill="{f}" stroke="{s}" stroke-width="{w}" stroke-linejoin="round" stroke-linecap="round" {x}/>'


def f(d, c, o=1, x=""):
    return f'<path d="{d}" fill="{c}" fill-opacity="{o}" {x}/>'


def clip(d, inner):
    return f'<clipPath id="rockclip"><path d="{d}"/></clipPath><g clip-path="url(#rockclip)">{inner}</g>'


random.seed(7); W,H=1920,1080; hz=700
o=[]
def g(i,stops,v=True): return f'<linearGradient id="{i}" x1="0" y1="0" x2="{0 if v else 1}" y2="{1 if v else 0}">'+"".join(f'<stop offset="{a}" stop-color="{c}" stop-opacity="{q}"/>' for a,c,q in stops)+'</linearGradient>'
defs=g("sky",[(0,"#1a1838",1),(.45,"#3d2c5c",1),(.75,"#8a4a68",1),(1,"#d98a6a",1)])+g("sea",[(0,"#8a5a70",1),(.12,"#4a4870",1),(.5,"#23345a",1),(1,"#121a34",1)])+g("fog",[(0,"#e8a98c",0),(.5,"#e8b49c",.55),(1,"#e8a98c",0)])+g("rock",[(0,"#5d4d68",1),(1,"#2b2742",1)])
defs+='<radialGradient id="tear"><stop offset="0" stop-color="#c9a2ff" stop-opacity=".75"/><stop offset=".35" stop-color="#8a5ae0" stop-opacity=".3"/><stop offset="1" stop-color="#8a5ae0" stop-opacity="0"/></radialGradient><radialGradient id="lamp"><stop offset="0" stop-color="#ffd27a" stop-opacity=".8"/><stop offset="1" stop-color="#ffb04a" stop-opacity="0"/></radialGradient><radialGradient id="mist"><stop offset="0" stop-color="#e8b49c" stop-opacity=".75"/><stop offset="1" stop-color="#e8b49c" stop-opacity="0"/></radialGradient>'
o.append(f'<rect width="{W}" height="{hz+4}" fill="url(#sky)"/>')
for i in range(110):
    x,y=random.random()*W,random.random()**1.6*420; o.append(f'<circle cx="{x:.0f}" cy="{y:.0f}" r="{random.choice([1,1,1.4,2.2])}" fill="#ffeede" fill-opacity="{random.uniform(.25,.9):.2f}"/>')
# the tear in the sky
o.append('<ellipse cx="1010" cy="250" rx="420" ry="360" fill="url(#tear)"/>')
tear=[(1000,20),(1022,80),(996,130),(1036,190),(1004,250),(1040,320),(1012,372),(1026,430)]
def ribbon(pts,w):
    L=[(x-w*math.sin(math.pi*(i+.15)/len(pts)),y) for i,(x,y) in enumerate(pts)]; R=[(x+w*math.sin(math.pi*(i+.15)/len(pts)),y+8) for i,(x,y) in enumerate(pts)]
    q=L+R[::-1]; return "M"+" L".join(f"{x:.0f} {y:.0f}" for x,y in q)+" Z"
o.append(p(ribbon(tear,26),"#6b3fc0","#1b1220",5)+f(ribbon(tear,15),"#c9a2ff")+f(ribbon(tear,6),"#fff3ff"))
for x,y,s in ((930,150,12),(1120,110,16),(1100,270,10),(940,310,14),(1150,380,9),(890,240,8)): o.append(p(f"M{x} {y-s*1.6} l{s*.7} {s*1.4} l{-s*.5} {s*1.6} l{-s*.8} {-s*1.3} Z","#a884e8",INK,3))
# clouds, in long streaks
for x,y,w,c in ((100,330,520,"#6e4468"),(1300,290,600,"#6e4468"),(300,470,700,"#b0637a"),(1150,500,760,"#b0637a"),(-60,560,560,"#dd8f7c"),(1480,590,560,"#dd8f7c")):
    o.append(f(f"M{x} {y} C{x+w*.1:.0f} {y-18} {x+w*.18:.0f} {y-10} {x+w*.26:.0f} {y-26} C{x+w*.36:.0f} {y-52} {x+w*.46:.0f} {y-34} {x+w*.52:.0f} {y-24} C{x+w*.66:.0f} {y-40} {x+w*.74:.0f} {y-14} {x+w} {y} C{x+w*.7:.0f} {y+12} {x+w*.3:.0f} {y+12} {x} {y} Z",c,.8))
# far ghost islands
o.append(f(f"M0 {hz} L0 640 L70 600 L120 622 L190 560 L240 590 L300 640 L380 662 L460 {hz} Z","#7a4a68",.65)+f(f"M1420 {hz} L1500 650 L1570 660 L1640 588 L1690 560 L1730 600 L1800 590 L1870 640 L1920 650 L1920 {hz} Z","#7a4a68",.65))
o.append(f'<rect x="0" y="{hz-110}" width="{W}" height="150" fill="url(#fog)"/>')
# sea
o.append(f'<rect y="{hz}" width="{W}" height="{H-hz}" fill="url(#sea)"/>')
# San Borondon: rock, with the walled town going up
X=690
rock=f"M{X-430} 716 L{X-400} 676 L{X-370} 668 L{X-338} 610 L{X-300} 598 L{X-262} 548 L{X-205} 520 L{X-150} 470 L{X-88} 436 L{X-40} 372 L{X-4} 330 L{X+34} 362 L{X+66} 356 L{X+104} 420 L{X+160} 450 L{X+214} 512 L{X+270} 530 L{X+318} 592 L{X+362} 612 L{X+392} 668 L{X+440} 690 L{X+470} 716 Z"
o.append(p(rock,"url(#rock)",INK,6))
def cl(s): return clip(rock,s)
s=f(f"M{X-4} 330 L{X+34} 362 L{X+66} 356 L{X+104} 420 L{X+470} 716 L{X+90} 716 L{X+130} 610 L{X+70} 540 L{X+96} 470 L{X+30} 420 Z","#1f1c36",.62)
s+=f(f"M{X-4} 330 L{X-40} 372 L{X-88} 436 L{X-60} 440 L{X-30} 410 L{X-14} 440 Z","#b98a94",.55)
# meadows on the ledges
for a,yy,ww in ((-330,606,150),(-240,548,170),(-130,470,110),(150,520,150),(260,596,130)): s+=f(f"M{X+a} {yy+14} L{X+a+18} {yy-14} L{X+a+ww} {yy-30} L{X+a+ww+20} {yy+4} L{X+a+ww*.75} {yy+16} L{X+a+ww*.6} {yy+34} L{X+a+ww*.4} {yy+14} L{X+a+ww*.22} {yy+30} Z","#4f6b52" if a<100 else "#30443f")
for d in (f"M{X-300} 640 l30 -40 l14 26",f"M{X-190} 560 l26 -34 l16 30",f"M{X+170} 580 l22 40 l24 -14",f"M{X+260} 650 l26 24",f"M{X-370} 700 l24 -26 l20 18"): s+=p(d,"none",INK,3,'stroke-opacity=".6"')
o.append(cl(s))
lit=[]
def house(x,y,w,h,roof,wall="#cbb399",wins=1):
    d=w*.34
    a=p(f"M{x} {y} V{y-h} L{x+w*.5} {y-h-w*.62} L{x+w} {y-h} V{y} Z",wall,INK,3.4)
    a+=p(f"M{x+w} {y} V{y-h} L{x+w+d} {y-h-4} V{y-4} Z","#6e5a6c",INK,3.4)
    a+=p(f"M{x-5} {y-h+5} L{x+w*.5} {y-h-w*.7} L{x+w*.5+d} {y-h-w*.7-4} L{x+w+d+5} {y-h-1} L{x+w+3} {y-h+4} L{x+w*.5} {y-h-w*.56} Z",roof,INK,3.4)
    a+=f(f"M{x+w*.5} {y-h-w*.6} L{x+w*.5+d} {y-h-w*.68} L{x+w+d+3} {y-h-1} L{x+w+3} {y-h+3} Z",INK,.25)
    for k in range(wins):
        wx=x+w*(.3 if wins>1 else .4)+k*w*.32; wy=y-h*.72
        a+=f(f"M{wx} {wy+w*.24} V{wy} q{w*.09} {-w*.12} {w*.18} 0 V{wy+w*.24} Z","#ffcf73"); lit.append((wx+w*.09,wy+w*.1,w*.9))
    return a+f(f"M{x} {y} v-6 h{w} v6Z",INK,.25)
def tower(x,y,w,h,cone=None,wall="#b9a494"):
    a=p(f"M{x} {y} L{x+3} {y-h} H{x+w-3} L{x+w} {y} Z",wall,INK,3.6)+f(f"M{x+w*.58} {y} V{y-h} H{x+w-3} L{x+w} {y} Z","#3a2f4c",.55)
    n=4; c=w/(2*n-1); top=y-h
    a+=p(f"M{x-5} {top+10} V{top-12} "+" ".join(f"h{c*1.0+1.5:.1f} v8 h{c:.1f} v-8" for _ in range(n-1))+f" H{x+w+5} V{top+10} Z",wall,INK,3.2)
    if cone: a+=p(f"M{x-3} {top-8} L{x+w/2} {top-w*1.6} L{x+w+3} {top-8} Z",cone,INK,3.4)+f(f"M{x+w*.5} {top-w*1.6} L{x+w+3} {top-8} H{x+w*.6}Z",INK,.3)+p(f"M{x+w/2} {top-w*1.6} v-20","none",INK,3)+p(f"M{x+w/2} {top-w*1.6-20} q14 -7 24 2 q-12 2 -24 8 Z","#a8343a",INK,2.4)
    for q in (.3,.62): a+=f(f"M{x+w*.36} {y-h*q} v-12 q4 -7 8 0 v12 Z","#ffcf73" if q>.5 else INK); 
    lit.append((x+w*.4,y-h*.62-8,w*1.3)); return a
R=["#8c3b40","#5b4b7e","#7c4436","#44566f"]
# keep on the top
o.append(tower(X-60,404,42,86)+tower(X+30,418,38,70,"#5b4b7e")+tower(X-24,396,58,132,"#8c3b40"))
# cathedral-like hall and houses, from the back to the front
for a in ((-116,476,40,30,0),(-60,470,34,28,2),(-8,474,40,34,1),(46,484,34,28,3),(92,500,38,30,0)): o.append(house(X+a[0],a[1],a[2],a[3],R[a[4]]))
def wall(pts,h=26):
    a=""
    for (x1,y1),(x2,y2) in zip(pts,pts[1:]):
        a+=p(f"M{x1} {y1} V{y1-h} L{x2} {y2-h} V{y2} Z","#a08d88",INK,3.4)+f(f"M{x1} {y1} V{y1-h*.45} L{x2} {y2-h*.45} V{y2} Z","#3a2f4c",.3)
        n=max(2,int(abs(x2-x1)/16))
        for i in range(n):
            q=(i+.25)/n; x=x1+(x2-x1)*q; y=y1+(y2-y1)*q-h; a+=p(f"M{x:.0f} {y:.0f} v-9 h8 v9","#a08d88",INK,2.8)
    return a
o.append(wall([(X-190,530),(X-60,512),(X+80,520),(X+190,548)]))
o.append(tower(X-206,536,32,52)+tower(X+176,556,32,50))
for a in ((-262,604,46,34,2,2),(-196,592,40,34,1,1),(-140,584,48,40,0,2),(-74,576,40,34,3,1),(-20,580,46,38,2,2),(44,586,40,34,0,1),(98,598,48,36,1,2),(162,606,40,30,2,1)): o.append(house(X+a[0],a[1],a[2],a[3],R[a[4]],wins=a[5]))
o.append(wall([(X-310,660),(X-150,646),(X+20,644),(X+190,656),(X+300,678)],32)+tower(X-328,668,40,70,"#44566f")+tower(X+286,686,40,66,"#7c4436"))
# gate and pier
o.append(p(f"M{X-34} 660 V612 q34 -34 68 0 V660 Z","#8a7672",INK,4)+f(f"M{X-20} 660 V622 q20 -22 40 0 V660 Z",INK)+p(f"M{X-10} 660 V624 M{X} 660 V618 M{X+10} 660 V624 M{X-18} 636 H{X+18}","none","#8a5a3a",3))
for a in ((-120,690,44,28,0),(-62,694,38,26,1),(60,696,42,28,2),(118,702,36,24,3)): o.append(house(X+a[0],a[1],a[2],a[3],R[a[4]]))
o.append(p(f"M{X-150} 704 H{X+190} V716 H{X-150} Z","#5a4038",INK,3.6))
for k in range(9): o.append(p(f"M{X-140+k*40} 716 v24","none",INK,7)+p(f"M{X-140+k*40} 716 v22","none","#5a4038",3))
# pines
for x,y,s in ((X-356,664,1.),(X-330,650,.8),(X-286,592,.9),(X-306,604,.7),(X+232,560,.8),(X+330,650,1),(X+356,664,.8),(X-150,470,.6),(X+122,470,.6),(X+146,482,.5)):
    o.append(p(f"M{x} {y} v-10","none",INK,5)); 
    for k in range(3): 
        w=(22-5*k)*s; yy=y-8-k*15*s; o.append(p(f"M{x-w} {yy} Q{x-w*.3} {yy-10*s} {x} {yy-26*s} Q{x+w*.3} {yy-10*s} {x+w} {yy} Q{x} {yy-6*s} {x-w} {yy} Z","#2f4a45",INK,3))
for x,y,r in lit: o.append(f'<circle cx="{x:.0f}" cy="{y:.0f}" r="{r:.0f}" fill="url(#lamp)" opacity=".55"/>')
# mist at the foot
o.append(f'<ellipse cx="{X-240}" cy="712" rx="340" ry="24" fill="url(#mist)"/><ellipse cx="{X+300}" cy="716" rx="370" ry="22" fill="url(#mist)"/>')
# the shape under the water: the back, and one eye half open
wh=f"M{X-600} 800 C{X-460} 748 {X-200} 740 {X+60} 744 C{X+330} 748 {X+500} 790 {X+560} 860 C{X+520} 950 {X+300} 985 {X+40} 975 C{X-260} 965 {X-420} 900 {X-560} 872 C{X-640} 900 {X-690} 930 {X-740} 990 C{X-742} 920 {X-730} 880 {X-690} 846 C{X-730} 820 {X-750} 780 {X-750} 740 C{X-700} 780 {X-650} 800 {X-600} 800 Z"
for grow, q in ((26, .10), (16, .14), (7, .2)):
    o.append(p(wh, "#0b1026", "#0b1026", grow, f'fill-opacity="{q}" stroke-opacity="{q}"'))
for k in range(6): o.append(p(f"M{X+180+k*24} {915+k*5} C{X+260+k*20} {940-k*2} {X+330+k*14} {935-k*8} {X+400+k*8} {908-k*9}","none","#2c3b66",3,'stroke-opacity=".7"'))
# reflections and ripples
for k in range(150):
    y=hz+14+random.random()**1.5*(H-hz-20); q=(y-hz)/(H-hz); w=14+q*110*random.random()+10; x=random.random()*W
    near=abs(x-X)<330 and y<800; c="#ffc77a" if near and random.random()<.55 else ("#b48cff" if abs(x-1015)<110 else "#d99a8a")
    o.append(p(f"M{x-w:.0f} {y:.0f} Q{x-w*.4:.0f} {y-3-q*4:.0f} {x:.0f} {y:.0f} T{x+w:.0f} {y:.0f}","none",c,1.6+q*2.4,f'stroke-opacity="{(.5 if near else .3)*(1-q*.45):.2f}"'))
# a carrack that comes to port
bx,by=200,330
sh=p(f"M{bx-150} {by-46} L{bx-138} {by-86} H{bx-84} L{bx-78} {by-44} C{bx-20} {by-30} {bx+50} {by-34} {bx+92} {by-56} L{bx+100} {by-92} H{bx+166} L{bx+178} {by-74} L{bx+146} {by-52} C{bx+136} {by-14} {bx+112} {by+16} {bx+84} {by+26} H{bx-104} C{bx-132} {by+10} {bx-146} {by-18} {bx-150} {by-46} Z","#5e3d33",INK,5)
sh+=f(f"M{bx-146} {by-24} C{bx-40} {by} {bx+60} {by-2} {bx+142} {by-36} L{bx+128} {by-6} C{bx+60} {by+14} {bx-60} {by+14} {bx-138} {by-2}Z",INK,.3)
sh+=p(f"M{bx-146} {by-30} C{bx-60} {by-10} {bx+60} {by-14} {bx+144} {by-46}","none","#c8a04e",4)
for k in range(4): sh+=p(f"M{bx-70+k*36} {by-26} v-11 h11 v11 Z","#ffcf73",INK,2.6)
sh+=p(f"M{bx-118} {by-66} v-9 h9 v9Z M{bx-100} {by-66} v-9 h9 v9Z","#ffcf73",INK,2.6)
for mx,top in ((-6,300),(-104,190),(92,200)): sh+=p(f"M{bx+mx} {by-40} V{by-top}","none",INK,11)+p(f"M{bx+mx} {by-40} V{by-top}","none","#6e4a3a",5)
sh+=p(f"M{bx+160} {by-84} L{bx+232} {by-128}","none",INK,9)+p(f"M{bx+160} {by-84} L{bx+232} {by-128}","none","#6e4a3a",4)
sh+=p(f"M{bx-84} {by-262} C{bx-30} {by-250} {bx+30} {by-250} {bx+72} {by-262} C{bx+106} {by-190} {bx+100} {by-120} {bx+84} {by-78} C{bx+36} {by-98} {bx-40} {by-98} {bx-92} {by-76} C{bx-62} {by-140} {bx-62} {by-200} {bx-84} {by-262} Z","#d8c3a4",INK,5)
sh+=f(f"M{bx+72} {by-262} C{bx+106} {by-190} {bx+100} {by-120} {bx+84} {by-78} C{bx+64} {by-86} {bx+40} {by-92} {bx+20} {by-94} C{bx+50} {by-150} {bx+50} {by-210} {bx+30} {by-253} Z","#6e4a68",.5)
sh+=p(f"M{bx-2} {by-216} l24 30 l-24 34 l-24 -34 Z","#8c3b40",INK,3.4)+p(f"M{bx-2} {by-204} v40 M{bx-14} {by-186} h24","none","#d8c3a4",4)
sh+=p(f"M{bx-146} {by-168} L{bx-70} {by-176} C{bx-50} {by-140} {bx-54} {by-112} {bx-62} {by-94} C{bx-92} {by-104} {bx-122} {by-104} {bx-148} {by-94} C{bx-130} {by-120} {bx-130} {by-146} {bx-146} {by-168} Z","#b59c8a",INK,4)
sh+=p(f"M{bx+96} {by-190} L{bx+216} {by-122} L{bx+104} {by-100} Z","#c4ac94",INK,4)
for a,b in (((-6,-300),(-140,-86)),((-6,-300),(160,-92)),((-104,-190),(-146,-86))): sh+=p(f"M{bx+a[0]} {by+a[1]} L{bx+b[0]} {by+b[1]}","none",INK,2)
sh+=p(f"M{bx-6} {by-300} q34 -14 56 4 q-26 0 -56 16 Z","#a8343a",INK,3)
ship = sh
# gulls
for x,y,s in ((1240,470,1),(1290,440,.7),(420,420,.8),(1180,410,.6)): o.append(p(f"M{x-22*s} {y-6*s} Q{x-9*s} {y-15*s} {x} {y} Q{x+9*s} {y-15*s} {x+22*s} {y-8*s}","none",INK,3.4))
OUT.mkdir(parents=True, exist_ok=True)
OUT.joinpath("harbour.svg").write_text(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}">{NOTE}<defs>{defs}</defs>{"".join(o)}</svg>\n', encoding="utf-8", newline="\n")
OUT.joinpath("ship.svg").write_text(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 460 380" width="460" height="380">{NOTE}{ship}</svg>\n', encoding="utf-8", newline="\n")
