"""Illustrative native-panel design preview (not a JUCE runtime screenshot).
Uses the shipped fonts, palette, layout constants and LCD glyphs. Requires Pillow.
Usage: python Tests/render_panel_preview.py [output.png] [--compact]
"""
from pathlib import Path
import re, sys
from PIL import Image, ImageDraw, ImageFont
ROOT=Path(__file__).resolve().parents[1]
geometry=(ROOT/"Source/EditorLayout.h").read_text()
palette=dict(re.findall(r'\b(\w+)\s*=\s*0xff([\da-fA-F]{6})',(ROOT/"Source/PanelTheme.h").read_text()))
def C(n):return "#"+palette[n]
def dim(name):return int(re.search(r"\b"+name+r"=(\d+)",geometry).group(1))
W=int(sys.argv[sys.argv.index("--width")+1]) if "--width" in sys.argv else 1120
assert 1000<=W<=1800
native="--native" in sys.argv
performance="--performance" in sys.argv
assert not(native and performance)
browser="--compact" not in sys.argv and not performance
H=dim("baseHeight")+(dim("libraryHeight") if browser else 0)+(dim("performanceExtra") if performance else 0)
S=2
im=Image.new("RGB",(W*S,H*S));draw=ImageDraw.Draw(im)
def P(box):return tuple(round(x*S) for x in box)
def font(size,weight="regular"):return ImageFont.truetype(str(ROOT/"Assets/fonts"/f"panel_{weight}.ttf"),round(size*S))
def rgb(s):return tuple(bytes.fromhex(s.lstrip("#")))
def rect(box,fill,outline=None,width=1):draw.rectangle(P(box),fill,outline,width=max(1,round(width*S)))
def rounded(box,fill,outline=None,radius=3,width=1):draw.rounded_rectangle(P(box),round(radius*S),fill,outline,width=max(1,round(width*S)))
def gradient(box,top,bottom,radius=0):
    x0,y0,x1,y1=P(box); w,h=x1-x0+1,y1-y0+1
    if min(w,h)<=0:return
    g=Image.new("RGB",(w,h)); gd=ImageDraw.Draw(g);a,b=rgb(top),rgb(bottom)
    for y in range(h):
        t=y/max(1,h-1);gd.line((0,y,w-1,y),fill=tuple(round(i*(1-t)+j*t) for i,j in zip(a,b)))
    if radius:
        m=Image.new("L",(w,h));ImageDraw.Draw(m).rounded_rectangle((0,0,w-1,h-1),round(radius*S),255);im.paste(g,(x0,y0),m)
    else:im.paste(g,(x0,y0))
def txt(s,xy,size=15,fill=None,weight="regular",anchor="lm",max_width=None,scale=1.09):
    f=font(size,weight);b=f.getbbox(s)
    tw=max(1,b[2]-b[0]+4);th=max(1,b[3]-b[1]+4)
    mask=Image.new("L",(tw,th));md=ImageDraw.Draw(mask);md.text((2-b[0],2-b[1]),s,255,font=f)
    target=round(tw*(1 if weight=="digits" else scale))
    if max_width:target=min(target,round(max_width*S))
    if target!=tw:mask=mask.resize((max(1,target),th),Image.Resampling.LANCZOS)
    x,y=P(xy);x-=mask.width//2 if anchor[0]=="m" else mask.width if anchor[0]=="r" else 0
    y-=mask.height//2 if anchor[-1]=="m" else 0
    im.paste(fill or C("ink"),(x,y,x+mask.width,y+th),mask)
def blend(a,b,t):
    return "#"+"".join(f"{round(x*(1-t)+y*t):02x}" for x,y in zip(rgb(a),rgb(b)))
def brand(box):
    # Read exactly the coordinates compiled into InstrumentBrand.
    shape=(ROOT/"Source/BrandGeometry.h").read_text()
    def points(name):
        body=re.search(r"\b"+name+r"\{\{(.*?)\}\};",shape,re.S).group(1)
        return [tuple(map(float,p)) for p in re.findall(r"\{([0-9.]+),([0-9.]+)\}",body)]
    constants={k:float(v) for k,v in re.findall(r"\b(glyphHeight|shear|markWidth|studioWidth|markGap)=(\d+(?:\.\d+)?)",shape)}
    ox=[float(v) for v in re.search(r"origins\{(.*?)\}",shape).group(1).split(",")]
    x,y,r,b=box;h=constants["glyphHeight"];mw=constants["markWidth"]
    z=min((r-x-constants["studioWidth"]-constants["markGap"]-4)/mw,(b-y-4)/h)
    x+=2;y=(y+b-h*z)/2
    mask=Image.new("L",im.size);md=ImageDraw.Draw(mask)
    def polygon(name,origin,outline=False,hole=False):
        coords=[(round((x+(u+origin+constants["shear"]*(h-v))*z)*S),round((y+v*z)*S)) for u,v in points(name)]
        if outline:md.line(coords+[coords[0]],fill=255,width=max(1,round(1.75*z*S)),joint="curve")
        else:md.polygon(coords,0 if hole else 255)
    polygon("letterS",ox[0],True);polygon("letterY",ox[1],True)
    polygon("letter8",ox[2]);polygon("eightTop",ox[2],hole=True);polygon("eightBottom",ox[2],hole=True);polygon("letter5",ox[3])
    silver=Image.new("RGB",im.size);sd=ImageDraw.Draw(silver)
    for yy in range(round(y*S)-2,round((y+h*z)*S)+3):
        f=max(0,min(1,(yy-y*S)/(h*z*S)))
        col=blend(C("silverTop"),C("silverMid"),f/.48) if f<=.48 else blend(C("silverMid"),C("silverBottom"),(f-.48)/.52)
        sd.line((0,yy,im.width,yy),fill=col)
    im.paste(silver,(0,0),mask)
    txt("STUDIO",(x+mw*z+constants["markGap"],y+h*z/2),16,C("silverMid"),"bold",max_width=constants["studioWidth"])
def key(box,label,active=False,lamp=False,kind=0,disabled=False):
    x,y,r,b=box
    if kind==4:
        rounded((x+1,y+1,r-1,b-1),C("tabActive" if active else "tabSurface"),C("selectionEdge" if active else "edge"),3)
        if active:rounded((x+7,b-4,r-7,b-2),C("accent"),radius=1)
        txt(label.upper(),((x+r)/2,(y+b)/2),min(16,max(12,(b-y)*.55)),C("ink" if active else "muted"),"bold","mm",r-x-10)
        return
    rounded(box,C("keyWell"),radius=3)
    top,bottom=("commandTop","commandBottom") if kind==3 and not disabled else ("activeTop","activeBottom") if active else ("modeTop","modeBottom") if kind==1 else ("actionTop","actionBottom") if kind==2 else ("keyTop","keyBottom")
    gradient((x+1.7,y+1.7,r-1.7,b-1.7),C(top),C(bottom),2)
    rounded((x+1.7,y+1.7,r-1.7,b-1.7),None,C("selectionEdge" if active else "edge"),2,.8)
    rect((x+3,b-1,r-3,b-.5),blend(C("keyWell"),C("silverMid"),.14))
    rect((x+5,y+3,r-5,y+3.4),blend(C(top),C("silverMid"),.24 if active else .15))
    if active:rounded(((x+r)/2-8,y+3.3,(x+r)/2+8,y+8),blend(C("activeTop"),C("lampOn"),.23),radius=2)
    if active or lamp:rounded(((x+r)/2-6,y+4,(x+r)/2+6,y+6.6),C("lampOn" if active else "lampOff"),radius=1)
    txt(label.upper(),((x+r)/2,(y+b)/2+(1.5 if lamp or active else 0)),min(16,max(12,(b-y)*.55)),C("muted") if disabled else C("commandInk") if kind==3 else C("ink"),"bold","mm",r-x-10)
def recess(box):
    x,y,r,b=box;rounded(box,C("keyWell"),radius=5)
    gradient((x+1.4,y+1.4,r-1.4,b-1.4),C("surface"),C("bg"),4)
    rounded((x+1.4,y+1.4,r-1.4,b-1.4),None,C("edge"),4,.8)
def lcd(box,lines):
    x,y,r,b=box;rounded(box,C("lcdBezel"),C("edge"),5)
    gradient((x+7,y+6,r-7,b-6),C("lcdTop"),C("lcdBottom"),2)
    rounded((x+7,y+6,r-7,b-6),None,C("lcdEdge"),2)
    raw=(ROOT/"Source/PanelLCD.h").read_text()
    glyph={m.group(1):[int(i) for i in m.group(2).split(",") if i.strip()] for m in re.finditer(r"case '([^'\\])':return \{([^{}]*)\};",raw)}
    cells=max(40,*map(len,lines));step=min(3.3,(r-x-40)/(6*cells),(b-y-22)/16)
    col=min(step,(r-x-40)/(6*cells));origin=(y+b)/2-8*step
    for row,line in enumerate(lines):
        for c in range(cells):
            ch=line[c] if c<len(line) else " "
            pattern=glyph.get(ch,[14,17,1,2,4,0,4]) or [0]*7
            for i,bits in enumerate(pattern):
                for j in range(5):
                    a=x+20+(c*6+j)*col;z=origin+(row*9+i)*step
                    bg=blend(C("lcdTop"),C("lcdBottom"),(z-y)/(b-y))
                    rect((a,z,a+.82*col,z+.82*step),C("lcdInk") if bits&(1<<(4-j)) else blend(bg,C("lcdGhost"),.065),width=0)
gradient((0,0,W-1,H-1),C("chassisTop"),C("chassisBottom"))
for n in range(4,H-4,3):
    rect((4,n,W-4,n+.25),blend(blend(C("chassisTop"),C("chassisBottom"),n/H),C("silverMid" if n%9==0 else "keyWell"),.023))
rect((1,1,W-2,H-2),None,C("keyWell"));rect((3,3,W-4,H-4),None,C("edge"))
m=dim("margin");space=dim("spacing");x=m;y=m
h=dim("headerHeight")

r=W-m
for label,w in [("MIDI diagnostics",140),("Sample tools",118),("Performance",118),("Librarian",104),("Return to hardware",138) if native else ("Performances" if performance else "Voices",96)]:
    key((r-w+2,y+4,r-2,y+h-4),label,(label=="Voices" and browser) or (label=="Performance" and performance),True,1);r-=w
rounded((r-140+5,y+8,r-5,y+h-8),C("keyWell"),radius=3)
gradient((r-140+7,y+10,r-7,y+h-10),blend(C("greenPanel"),C("surface"),.10),blend(C("greenPanel"),C("bg"),.25),2)
rounded((r-129,y+h/2-4.5,r-125,y+h/2+4.5),C("accent" if native else "ready"),radius=1)
txt("NATIVE AUDITION" if native else "HARDWARE MODE",(r-66,y+h/2),15,C("accent" if native else "ready"),"bold","mm",112)
brand((x+2,y,r-142,y+33))
txt("0.47",(x+5,y+39),10.5,C("muted"),"digits")
rect((x,y+h+2,W-m,y+h+3),blend(C("chassisTop"),C("silverMid"),.53));rect((x,y+h+3,W-m,y+h+4),C("keyWell"))
y+=h+space;h=dim("transportHeight")
txt("Audio/MIDI Settings" if native else "Connected  |  Live editing",(x+5,y+h/2),15.5,C("muted") if native else C("ready"),"bold")
z=x+(320 if W>=1240 else 282)
for j,label in enumerate(["Receive Performance" if performance else "Receive Current Voice","Send to Edit Buffer","Import SYX","Save patch SYX"]):
    w=(W-m-z)/(4-j);key((z+2,y+2,z+w-2,y+h-2),label,kind=3 if j==1 else 2 if j==0 else 0);z+=w
if performance:
    y+=h+space;h=dim("voiceHeight")
    lcd((x+1,y+1,W-m-1,y+h-1),["PERFORMANCE EDIT   Example","Combination / 4 active layers"])
    y+=h+space
    recess((m+3,y+2,W-m-3,H-m-2))
    a=m+3+dim("performanceInset");b=W-a
    t=y+2+dim("performanceInset");end=H-m-2-dim("performanceInset")
    commonTop=end-32-110;tableBottom=commonTop-4
    labelW=dim("performanceLabelWidth")
    fields=["Internal bank","Voice slot","Layer enabled","Volume","Fine tune","Transpose","Pan","FX send","Key low","Key high","Velocity low","Velocity high"]
    # Example values solely for design illustration; not a factory dump.
    vals=[[1,"A1","On",104,0,0,-16,80,0,127,1,127],[1,"B2","On",82,-3,0,16,96,0,127,1,127],[2,"D3","On",64,3,12,0,64,0,127,1,127],[2,"A4","On",60,0,-12,0,50,0,127,1,127]]
    def lane_edge(i):return a+labelW+(b-a-labelW)*i//4
    def slide(box,value,low=0,high=127,ratio=None,disabled=False):
        x0,y0,x1,y1=box;cy=(y0+y1)/2
        txtW=48;left=x0+7;right=x1-txtW-11
        rounded((left,cy-3,right,cy+3),C("faderWell"),C("edge"),3)
        f=(float(value)-low)/(high-low) if ratio is None else ratio
        pos=left+(right-left)*f
        zero=left+(right-left)*(-low/(high-low)) if low<0<high else left
        if low<0<high:rect((zero-.5,cy-6,zero+.5,cy+6),C("muted"))
        if abs(pos-zero)>0.1:rounded((min(pos,zero),cy-2,max(pos,zero),cy+2),blend(C("faderWell"),C("accent"),.33) if disabled else C("accent"),radius=2)
        gradient((pos-6,cy-9,pos+6,cy+9),blend(C("bg"),C("capTop"),.33) if disabled else C("capTop"),blend(C("bg"),C("capBottom"),.33) if disabled else C("capBottom"),2)
        rect((pos-.5,cy-5,pos+.5,cy+5),C("ink"))
        rect((x1-txtW,y0+2,x1,y1-2),C("digitsBg"),C("edge"));txt(str(value),(x1-txtW/2,cy),14,C("digitsInk"),"digits","mm")
    key((a+2,t+2,a+labelW-2,t+28),"FX parameters")
    for l in range(4):
        left,right=lane_edge(l),lane_edge(l+1)
        recess((left+2,t,right-2,tableBottom))
        rounded((left+4,t+2,right-4,t+28),C("activeTop"),radius=3)
        rounded((left+13,t+12,left+19,t+18),C("ready"),radius=3)
        txt("LAYER "+"ABCD"[l],((left+right)/2,t+15),16,C("accent"),"bold","mm")
    available=tableBottom-t-30
    for k,label in enumerate(fields):
        yy=t+30+available*k//12;yy1=t+30+available*(k+1)//12
        txt(label,(a+4,(yy+yy1)/2),15,C("ink"),"bold",max_width=labelW-8)
        if k:rect((a+3,yy-1,b-4,yy-.5),blend(C("surface"),C("edge"),.55 if k in (3,6,8) else .16))
        for l in range(4):
            value=vals[l][k];box=(lane_edge(l)+7,yy+2,lane_edge(l+1)-7,yy1-2)
            if k==0:slide(box,value,1,4)
            elif k==1:slide(box,value,ratio=(ord(value[0])-65)*8/62+(int(value[1])-1)/62)
            elif k==2:slide(box,value,ratio=1)
            elif k in (4,5,6):limit={4:7,5:63,6:31}[k];slide(box,value,-limit,limit)
            else:slide(box,value)
    recess((a,commonTop+2,b,end-34))
    common=["Total level","FX routing *","FX 1: Tunnel","FX 2: Pitch Change 3","FX 1 level A","FX 1 level B","FX 2 level A","FX 2 level B","FX mix","FX balance"]
    for k,name in enumerate(common):
        xx=a+5+(b-a-10)*(k%5)//5;rr=a+5+(b-a-10)*(k%5+1)//5
        yy=commonTop+4+(k//5)*52
        txt(name,(xx+4,yy+10),14,max_width=rr-xx-8);slide((xx+3,yy+20,rr-3,yy+48),[112,2,10,22,80,64,75,50,65,50][k],high=127 if k==0 else 2 if k==1 else 90 if k in (2,3) else 100,disabled=k in (2,3))
    txt("Live editing | FX routing requires Send",(a+3,end-16),13,C("muted"),max_width=b-a-385)
    key((b-378,end-30,b-212,end-2),"Verify hardware format",disabled=True)
    key((b-208,end-30,b-2,end-2),"Add to Performances bank")
else:
    y+=h+space;h=dim("tabsHeight");z=x
    for j,label in enumerate(["Filter","Amp EG","Pitch EG","LFO","Modulation","Assignable","Voice / FX","Effects","FX mod","Filter levels","Release lvl"]):
        w=(W-m-z)/(11-j);key((z+2,y+2,z+w-2,y+h-2),label,j==0,True,4);z+=w
    y+=h+space;h=dim("voiceHeight")
    lcd((x+1,y+1,W-m-1,y+h-1),["VOICE EDIT   SP SawSt","Filter | Synth pad / AnlgSaw2"])
    y+=h+space;ch=dim("cardHeight");w=(W-2*m)//8;left=(W-8*w)/2;inset=dim("cardInset")
    recess((left+1,y+1,left+w*8-1,y+ch-1))
    names=["Filter cutoff","Resonance","Filter rate 1","Filter rate 2","Filter rate 3","Filter rate 4","Filter release 1","Filter release 2"]
    values=[106,0,63,11,11,10,0,0]
    for j,(name,value) in enumerate(zip(names,values)):
        a=left+j*w+inset;r=left+(j+1)*w-inset;c=(a+r)/2
        strip=(a-3,y+inset-1,r+3,y+ch-3)
        gradient(strip,C("channelSelected" if j==0 else "surface"),blend(C("channelSelected" if j==0 else "bg"),C("keyWell"),.08),4)
        rounded(strip,None,C("selectionEdge") if j==0 else blend(C("surface"),C("edge"),.32),4,.8)
        if j==0:rounded((a+5,y+inset-1,r-5,y+inset+1),C("lampOn"),radius=1)
        top=y+inset
        txt(name,(c,top+dim("cardLabel")/2),15,C("muted"),"bold","mm",r-a-2)
        top+=dim("cardLabel");key((a+13,top+1,r-13,top+dim("cardSelect")-1),f"F{j+1}",j==0,True);top+=dim("cardSelect")
        bottom=y+ch-inset-dim("cardLegend");readout=bottom-23
        trackTop=top+8;trackBot=readout-6
        rounded((c-4.5,trackTop,c+4.5,trackBot),C("faderWell"),C("edge"),3)
        cy=max(trackTop+10,min(trackTop+10+(trackBot-trackTop-20)*(1-value/127),trackBot-10))
        rounded((c-1.5,cy,c+1.5,trackBot-10),blend(C("faderWell"),C("ready"),.43),radius=1.5)
        for k in range(9):
            t=trackTop+10+(trackBot-trackTop-20)*k/8;n=10 if k%4==0 else 5
            color=blend(C("surface"),C("scale"),.72 if k%4==0 else .4)
            rect((c-17-n,t,c-17,t+.8),color);rect((c+17,t,c+17+n,t+.8),color)
        rounded((c-23,cy-7.7,c+23,cy+12.3),C("keyWell"),radius=3)
        gradient((c-23,cy-10,c+23,cy+10),C("capTop"),C("capBottom"),3)
        rounded((c-23,cy-10,c+23,cy+10),None,C("capRim"),3)
        rect((c-19,cy-8,c+19,cy-7),C("silverTop"))
        rounded((c-19,cy-2.2,c+19,cy+2.2),C("keyWell"),radius=1.4)
        rect((c-17,cy-.7,c+17,cy+.7),C("ink"))
        rect((c-31,readout,c+31,bottom-1),C("digitsBg"),C("edge"));txt(str(value),(c,readout+11),14,C("digitsInk"),"digits","mm")
        txt(f"CS {j+1}",(c,bottom+dim("cardLegend")/2),12,C("accent" if j==0 else "muted"),"bold","mm")
    y+=ch+space;h=dim("toolsHeight")
    key((m+2,y+1,m+156,y+h-1),"Restore selected")
    key((W-m-124,y+1,W-m-2,y+h-1),"Waveforms")
    key((W-m-262,y+1,W-m-128,y+h-1),"Show EG graph")
    y+=h+space
    if browser:
        top=y+2;bottom=min(H-m,y+dim("libraryHeight")-2);recess((m+3,top,W-m-3,bottom))
        xx=m+14;rr=W-m-14
        def combo(box,s):
            rect(box,C("bg"),C("edge"));txt(s,(box[0]+8,(box[1]+box[3])/2),15,max_width=box[2]-box[0]-26)
            cx=box[2]-12;cy=(box[1]+box[3])/2;draw.line(P((cx-4,cy-2,cx,cy+2,cx+4,cy-2)),fill=C("accent"),width=3)
        t=top+10
        combo((xx,t,xx+158,t+30),"All voices");combo((xx+162,t,xx+316,t+30),"All categories")
        rect((xx+320,t,rr-194,t+30),C("bg"),C("edge"));txt("Search names, categories, waveforms or A1-H8",(xx+329,t+15),15,C("muted"))
        combo((rr-190,t,rr-112,t+30),"Ch 1");key((rr-108,t,rr,t+30),"My library")
        t+=36;r=rr-2
        columns=[xx+8,xx+int((r-xx)*.20),xx+int((r-xx)*.40),xx+int((r-xx)*.65)]
        rect((xx,t,r,t+21),C("bg"))
        for col,n in zip(columns,["LOCATION","PATCH","CATEGORY","WAVEFORM"]):txt(n,(col,t+10),13,C("muted"),"bold")
        t+=22
        rows=[("Voice 1 A1","SP Makro","Synth pad","P128 Pad 2"),("Voice 1 A2","SP Movie","Synth pad","P126 Pad 1"),("Voice 1 A3","SP SawSt","Synth pad","P221 AnlgSaw2"),("Voice 1 A4","SP Poly","Synth pad","P126 Pad 1"),("Voice 1 A5","SP Sweet","Synth pad","P128 Pad 2"),("Voice 1 A6","SP Phaze","Synth pad","P129 Pad 3"),("Voice 1 A7","SP Abyss","Synth pad","P129 Pad 3")]
        for i,row in enumerate(rows):
            if t+29>bottom-64:break
            rect((xx,t,r,t+29),C("selected" if i==2 else "alternate" if i%2 else "bg"))
            if i==2:rect((xx,t,xx+3,t+29),C("lampOn"))
            for j,(col,n) in enumerate(zip(columns,row)):
                txt(n,(col,t+14.5),12 if j==0 else 16.5 if j==1 else 15,C("accent") if j==2 else C("ink") if j==1 else C("muted"),"digits" if j==0 else "bold" if j==1 else "regular")
            t+=29
        txt("SP SawSt | Synth pad | P221 AnlgSaw2",(xx+3,bottom-39),15,C("ink"),"bold",max_width=rr-xx-320)
        txt("Received actual voice: SP SawSt | Live editing",(xx+3,bottom-14),13.5,C("muted"))
        key((rr-304,bottom-55,rr-209,bottom-26),"< Previous");key((rr-205,bottom-55,rr-112,bottom-26),"Next >");key((rr-108,bottom-55,rr,bottom-26),"Load patch")
out=Path(sys.argv[1]) if len(sys.argv)>1 and not sys.argv[1].startswith("--") else ROOT/"Evidence/v047/panel-preview.png"
im.save(out);print(out)
