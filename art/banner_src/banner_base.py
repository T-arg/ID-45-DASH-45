import numpy as np, cairocffi as C, cv2, sys, math
W,H,S=700,192,4
DK,D2,MD,LT,WH='584d4d','817979','aba5a5','d5cfce','fefffc'
rgb=lambda h:tuple(int(h[i:i+2],16)/255 for i in(0,2,4))
var=sys.argv[1] if len(sys.argv)>1 else 'A'
# ---------- cairo helpers
def new():
    s=C.ImageSurface(C.FORMAT_ARGB32,W*S,H*S);c=C.Context(s);c.scale(S,S);return s,c
def arr(s): return np.frombuffer(s.get_data(),np.uint8).reshape(H*S,W*S,4).copy()
def poly(c,p,col=None,lc=None,lw=1,close=True):
    c.move_to(*p[0]);[c.line_to(*q) for q in p[1:]]
    if close:c.close_path()
    if col: c.set_source_rgb(*rgb(col)); (c.fill_preserve if lc else c.fill)()
    if lc: c.set_source_rgb(*rgb(lc));c.set_line_width(lw);c.stroke()
# ---------- logo, traced from tools/logo.png (row 14 = the dash)
def logo(c,ox,oy,s,fg,bg,x0,x1):
    T=lambda x,r:(ox+(x+(14-r)/3)*s, oy+(r-14.5)*s)
    P=lambda pts:[T(*p) for p in pts]
    g=[]
    D=23; g.append([[(D,7),(D+6.6,7),(D+9,10),(D+9,19),(D+6.6,22),(D,22)],[(D+3,10),(D+6,10),(D+6,19),(D+3,19)]])
    A=35; g.append([[(A,7),(A+9,7),(A+9,22),(A+6,22),(A+6,10),(A+3,10),(A+3,22),(A,22)]])
    for X in(47,95):
        g.append([[(X,7),(X+9,7),(X+9,10),(X+3,10),(X+3,14),(X,14)]])
        g.append([[(X+6,15),(X+9,15),(X+9,22),(X,22),(X,19),(X+6,19)]])
    for X in(59,65): g.append([[(X,7),(X+3,7),(X+3,22),(X,22)]])
    g.append([[(83,7),(86,7),(86,14),(83,14)]]); g.append([[(89,1),(92,1),(92,31),(89,31)]])
    def path():
        for q in g:
            for sub in q:
                p=P(sub);c.move_to(*p[0]);[c.line_to(*a) for a in p[1:]];c.close_path()
    c.set_fill_rule(C.FILL_RULE_EVEN_ODD)
    hull=[P([(21.8,6),(69.2,6),(69.2,23),(21.8,23)]),P([(81.8,6),(105.2,6),(105.2,14),(81.8,14)]),P([(87.8,14),(105.2,14),(105.2,23),(87.8,23)])]
    for h in hull: poly(c,h,bg)
    path();c.set_source_rgb(*rgb(bg));c.set_line_width(2*s);c.set_line_join(C.LINE_JOIN_MITER);c.stroke()
    path();c.set_source_rgb(*rgb(fg));c.fill()
    # the dash
    poly(c,[(x0,oy-1.5*s),(x1,oy-1.5*s),(x1,oy+1.5*s),(x0,oy+1.5*s)],bg)
    seg=[(23,26),(29,32),(35,38),(39.1,40.1),(41,44),(47,50),(51,52),(53,56),(59,62),(63,64),(65,68),(71,80),(83,86),(87,88),(89,92),(95,98),(99,100),(101,104)]
    for a,b in seg: poly(c,P([(a,14),(b,14),(b,15),(a,15)]),fg)
    a=P([(20,14),(20,15)]);poly(c,[(x0,oy-.5*s),a[0],a[1],(x0,oy+.5*s)],fg)
    a=P([(107,14),(107,15)]);poly(c,[a[0],(x1,oy-.5*s),(x1,oy+.5*s),a[1]],fg)
# ---------- the game's own 3x5 font
FC=" !-./0123456789:<>ABCDEFGHIJKLMNOPQRSTUVWXYZ"
FB=[0,0,0,0,23,0,4,4,4,0,16,0,16,12,3,31,17,31,18,31,16,29,21,23,21,21,31,7,4,31,23,21,29,31,21,29,1,1,31,31,21,31,23,21,31,0,10,0,4,10,17,17,10,4,30,5,30,31,21,10,14,17,17,31,17,14,31,21,17,31,5,1,14,21,29,31,4,31,17,31,17,24,16,15,31,10,17,31,16,16,31,2,31,31,6,31,14,17,14,31,5,7,14,21,30,31,5,31,23,21,29,1,31,1,31,16,31,3,28,7,31,12,31,25,6,25,1,30,3,25,23,17]
def text(c,x,y,t,k,col,right=False):
    if right:x-=(len(t)*4-1)*k
    c.set_source_rgb(*rgb(col))
    for ch in t:
        i=FC.index(ch)*3
        for a in range(3):
            for b in range(5):
                if FB[i+a]>>b&1:c.rectangle(x+a*k,y+b*k,k,k)
        x+=4*k
    c.fill()
# ---------- the ship: FORK in detail
F=[] # (pts Nx3, kind)
def face(p,k): F.append((np.array(p,float),k))
def loft(secs,k,cap=True,mir=False):
    for sg in((1,-1) if mir else (1,)):
        ss=[[(x*sg,y,z) for x,y,z in s] for s in secs]
        for a,b in zip(ss,ss[1:]):
            n=len(a)
            for i in range(n): face([a[i],a[(i+1)%n],b[(i+1)%n],b[i]],k)
        if cap: face(ss[0],k);face(ss[-1],k)
hx=lambda cx,w,wt,wb,yt,ym,yb,z:[(cx-wt,yt,z),(cx+wt,yt,z),(cx+w,ym,z),(cx+wb,yb,z),(cx-wb,yb,z),(cx-w,ym,z)]
loft([hx(0,1.2,.6,.8,-2.6,-3.4,-4.4,104),hx(0,8,3.5,5,4,-1,-5,52),hx(0,14,7,9,11,1,-6,6),hx(0,17,9,11,13,2,-6,-42),hx(0,12,8,8,9,2,-4,-62)],'hull')
loft([hx(0,1,.6,1,5.2,4.4,3.6,47),hx(0,5.2,2.6,5.5,14.5,9.5,7,16),hx(0,6,3,6.5,17.5,12,9,-6),hx(0,4,2,5,14.5,12,10,-34)],'glass')
for g in(1,-1):
    # wing plate
    t=[(12*g,2,34),(43*g,-4,8),(43*g,-4,-50),(14*g,3,-52)]
    b=[(x,y-3.5,z) for x,y,z in t]
    face(t,'wing');face(b,'wing')
    for i in range(4): face([t[i],t[(i+1)%4],b[(i+1)%4],b[i]],'wing')
    # fin
    fi=[(47*g,3,-10),(50*g,3,-62),(66*g,42,-80),(64*g,42,-60)]
    fo=[(x+2.6*g,y,z) for x,y,z in fi]
    face(fi,'fin');face(fo,'fin')
    for i in range(4): face([fi[i],fi[(i+1)%4],fo[(i+1)%4],fo[i]],'fin')
def sp(cx,w,h,z,y=-3): return hx(cx,w,w*.5,w*.6,y+h,y,y-h*.8,z)
loft([sp(40,.8,.8,78,-6),sp(44,5.5,5,34,-4.5),sp(47,8,7.5,-14),sp(48,8,7.5,-52),sp(48,5.5,5,-66)],'pod',mir=True)
# decal texture (seen from above: u=x, v=z)
def number():
    s=C.ImageSurface(C.FORMAT_A8,1200,2000);c=C.Context(s);c.scale(10,10)  # x -60..60, z 104..-96
    c.translate(60,104);c.scale(1,-1)
    return s,c
yaw,pit,rol,dist,foc,cx,cy=[float(v) for v in (sys.argv[2].split(',') if len(sys.argv)>2 else '-52,24,-16,190,250,178,84'.split(','))]
def R(a,ax):
    a=math.radians(a);c,s=math.cos(a),math.sin(a)
    return np.array({'x':[[1,0,0],[0,c,-s],[0,s,c]],'y':[[c,0,s],[0,1,0],[-s,0,c]],'z':[[c,-s,0],[s,c,0],[0,0,1]]}[ax])
# view space: x right, y up, z towards the viewer
M=R(pit,'x')@R(yaw,'y')@R(rol,'z')
def ship():
    hh,ww=H*S,W*S
    zb=np.full((hh,ww),-1e9);idb=np.zeros((hh,ww),np.int32);col=np.zeros((hh,ww,3))
    Lg=np.array([.25,.9,.35]);Lg/=np.linalg.norm(Lg)
    tones=[rgb(x)[::-1] for x in(DK,D2,MD,LT,WH)]
    for n,(p,k) in enumerate(F,1):
        v=p@M.T; ctr=v.mean(0)
        N=np.cross(v[2]-v[0],v[3%len(v)]-v[1] if len(v)>3 else v[1]-v[0]);l=np.linalg.norm(N)
        if l<1e-6: continue
        N/=l
        if N@(np.array([0,0,dist])-ctr)<0:N=-N
        q=v[:,:2]*(foc/(dist-v[:,2]))[:,None]*[1,-1]+[cx,cy]; w=1/(dist-v[:,2])
        for i in range(1,len(p)-1):
            t=[0,i,i+1];a,b,c=q[t]*S
            x0,y0=np.floor(np.min([a,b,c],0)).astype(int);x1,y1=np.ceil(np.max([a,b,c],0)).astype(int)
            x0,y0=max(x0,0),max(y0,0);x1,y1=min(x1,ww-1),min(y1,hh-1)
            de=(b[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(b[1]-a[1])
            if x1<x0 or y1<y0 or abs(de)<1e-9: continue
            Y,X=np.mgrid[y0:y1+1,x0:x1+1]+.5
            l1=((X-a[0])*(c[1]-a[1])-(c[0]-a[0])*(Y-a[1]))/de;l2=((b[0]-a[0])*(Y-a[1])-(X-a[0])*(b[1]-a[1]))/de;l0=1-l1-l2
            e=-1e-4;W_=l0*w[0]+l1*w[i]+l2*w[i+1]
            m=(l0>=e)&(l1>=e)&(l2>=e)&(W_>zb[y0:y1+1,x0:x1+1])
            if not m.any(): continue
            O=(l0[...,None]*w[0]*p[0]+l1[...,None]*w[i]*p[i]+l2[...,None]*w[i+1]*p[i+1])/W_[...,None]
            x,y,z=abs(O[...,0]),O[...,1],O[...,2]
            sh=N@Lg
            T=4 if sh>.62 else 3 if sh>.38 else 2 if sh>.08 else 1
            t_=np.full(x.shape,T)
            up=p.shape[0]>3 and sh>-.2
            if k=='glass':
                t_[:]=0; t_[(np.abs(z-10-x*1.5)<3.4)|(np.abs(z-1-x*1.5)<1.2)]=min(T,3)
            if k=='hull':
                t_[(z<76)&(z>70)]=0; t_[(z<67)&(z>65)]=0
                t_[(z<-34)&(np.mod(z+x*1.2,9)<4.5)]=np.minimum(t_[(z<-34)&(np.mod(z+x*1.2,9)<4.5)],1)
            if k=='pod':
                t_[(z<40)&(z>14)]=0
                t_[(z<-20)&(z>-21.4)]=0; t_[z<-54]=1
            if k=='fin':
                t_[(y>30)]=0; t_[(y>25)&(y<27.5)]=0
            if k=='wing':
                t_[(z+x*.84<36)&(z+x*.84>31)]=0
                t_[(x>18)&(x<40)&(z<-36)&(z>-44)]=np.where(np.mod(x[(x>18)&(x<40)&(z<-36)&(z>-44)]-z[(x>18)&(x<40)&(z<-36)&(z>-44)],6)<3,0,T)
            sub=(slice(y0,y1+1),slice(x0,x1+1))
            zb[sub][m]=W_[m];idb[sub][m]=n;col[sub][m]=np.array(tones)[t_[m]]
    # black lines between the planes, like the game
    e=np.zeros((hh,ww),np.uint8)
    e[:,1:]|=(idb[:,1:]!=idb[:,:-1]);e[1:]|=(idb[1:]!=idb[:-1])
    k=cv2.getStructuringElement(cv2.MORPH_ELLIPSE,(3,3));e=cv2.dilate(e,k)
    mask=(idb>0).astype(np.uint8)
    k2=cv2.getStructuringElement(cv2.MORPH_ELLIPSE,(13,13));out=cv2.dilate(mask,k2)
    col[(e>0)]=tones[0];rgbim=np.where(mask[...,None]>0,col,np.array(tones[0]))
    return rgbim,(out|mask).astype(float)
def proj(p):
    v=np.array(p,float)@M.T;f=foc/(dist-v[2]);return (cx+v[0]*f,cy-v[1]*f)
# ---------- scene
light=var=='B'
PB,INK,TR=(WH,DK,MD) if light else (DK,WH,MD)
MARG=DK if light else WH
sf,c=new()
c.set_source_rgb(*rgb(MARG));c.paint()
L,Tp,Rr,B=30,13,W-13,H-13
panel=[(L,Tp),(Rr,Tp),(Rr,B-12),(Rr-12,B),(L,B)]
c.save();poly(c,panel,PB);poly(c,panel,None);c.move_to(*panel[0]);[c.line_to(*q) for q in panel[1:]];c.close_path();c.clip()
ls=3.85;lx,ly=676-105*ls,93; hz=ly
# stars
rs=np.random.RandomState(11)
for i in range(46):
    x,y=rs.uniform(L,Rr),rs.uniform(Tp+3,hz-14);q=rs.choice([1,1,1.5,2]);c.set_source_rgb(*rgb(INK if q>1 else D2 if not light else MD));c.rectangle(round(x),round(y),q,q);c.fill()
# ringed planet
px,py,pr=316,50,25
def ring(front):
    c.save();c.translate(px,py);c.rotate(-.32)
    for r0,r1,cl in((46,39,INK),(36,33.5,MD)):
        c.save();c.scale(1,.24)
        a,b=(0,math.pi) if front else (math.pi,2*math.pi)
        c.new_path();c.arc(0,0,r0,a,b);c.arc_negative(0,0,r1,b,a);c.close_path();c.restore();c.set_source_rgb(*rgb(PB));c.set_line_width(2.4);c.stroke_preserve();c.set_source_rgb(*rgb(cl));c.fill()
    c.restore()
ring(False)
c.new_path();c.arc(px,py,pr,0,7);c.set_source_rgb(*rgb(INK if not light else MD));c.fill()
c.save();c.arc(px,py,pr,0,7);c.clip();c.arc(px-9,py-8,pr*1.02,0,7);c.rectangle(px+60,py-60,-120,120);c.set_fill_rule(C.FILL_RULE_EVEN_ODD);c.set_source_rgb(*rgb(MD if not light else D2));c.fill();c.restore()
ring(True)
# city on the dash
rs=np.random.RandomState(5);x=L+2
while x<Rr:
    w=rs.randint(9,24);h=rs.randint(6,30) if x<430 else rs.randint(5,16)
    c.rectangle(x+.5,hz-h+.5,w,h);c.set_source_rgb(*rgb(PB));c.fill_preserve();c.set_source_rgb(*rgb(INK if not light else D2));c.set_line_width(1);c.stroke()
    if rs.rand()<.3: c.rectangle(x+w//2,hz-h-6,1,6);c.fill()
    x+=w+rs.randint(2,14)
c.rectangle(L,hz,W,H);c.set_source_rgb(*rgb(PB));c.fill()
# road: from the horizon, sweeping to the front left
def rd(t): # t 0 far .. 1 near: centre x,y, half vector
    z=1/(1+14*(1-t)); 
    y=hz+4+ (150)*z**1.0*1.02-9
    xx=372+110*math.sin((1-t)*2.6)*(1-t)*.9-300*z**.92
    hw=5+190*z
    return xx,y,hw,z
ts=[0]+[1-((1-i/17)**1.0) for i in range(1,18)]
zz=np.geomspace(.066,1.05,15)
def rz(z):
    t=1-(1/z-1)/14
    return xx(z),hz+2+128*(z-.06),4+165*z
def xx(z): return 402-52*math.exp(-((math.log(z)+1.9)**2)/.55)*-1-330*z**.8
sec=[rz(z) for z in zz]
tilt=.10
def pts(s,k): x,y,h=s;return (x+k*h,y-k*h*tilt)
for a,b in zip(sec,sec[1:]):
    poly(c,[pts(a,-1),pts(a,1),pts(b,1),pts(b,-1)],TR,DK,1.1)
    for k in(-1,1):
        o=k*1.13;poly(c,[pts(a,k),pts(a,o),pts(b,o),pts(b,k)],WH,DK,1)
for k in(-.33,.33):
    c.move_to(*pts(sec[0],k));[c.line_to(*pts(s,k)) for s in sec[1:]];c.set_source_rgb(*rgb(DK));c.set_line_width(1);c.stroke()
# arches (half hexagon, as in the game)
for i in (2,5,8):
    s=sec[i];g=lambda k,u:(pts(s,k)[0]+u*s[2]*tilt*.8,pts(s,k)[1]-u*s[2])
    p=[g(-1.2,0),g(-1.25,.55),g(-.7,1.15),g(.7,1.15),g(1.25,.55),g(1.2,0)]
    for cl,lw in((PB,4.5),(INK,1.2+i*.22)):
        c.move_to(*p[0]);[c.line_to(*q) for q in p[1:]];c.set_source_rgb(*rgb(cl));c.set_line_width(lw);c.stroke()
# engine streaks
for g in(48,-48,0):
    for o,le,wd in((0,150,5),(5,95,2.2),(-5,70,2.2)):
        a,b,e=proj((g-wd,o,-64)),proj((g+wd,o,-64)),proj((g,o+2,-64-le*2.2))
        poly(c,[a,b,e],INK)
logo(c,lx,ly,ls,INK,PB,L-2,Rr+2)
# small print
tx=lx+(23-3)*ls
text(c,tx+8,Tp+12,"TEAM A.R.G. ANTI-GRAVITY LEAGUE",2,INK)
text(c,tx-4,ly+45,"8 TRACKS / 4 PODS / 3 LAPS",2,INK)
# barcode + marks
bx=Rr-60;rs=np.random.RandomState(45);x=0
while x<46:
    w=rs.choice([1,1,2,3]);c.rectangle(bx+x,ly+45,w,18);x+=w+rs.choice([1,1,2])
c.set_source_rgb(*rgb(INK));c.fill();text(c,bx+1,ly+66,"ID-45",1,INK)
c.restore()
base=arr(sf)[...,:3]/255.
im,al=ship()
al=al[...,None];o=base*(1-al)+im*al
o=cv2.resize(o,(W*2,H*2),interpolation=cv2.INTER_AREA)
cv2.imwrite(f'dash_{var}_2x.png',np.clip(o*255+.5,0,255).astype(np.uint8))
cv2.imwrite(f'dash_{var}.png',np.clip(cv2.resize(o,(W,H),interpolation=cv2.INTER_AREA)*255+.5,0,255).astype(np.uint8))
