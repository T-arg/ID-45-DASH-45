# DASH 45 banner. pip install numpy cairocffi opencv-python; run in this folder:
# python3 make_banner.py dist=205 spin=46 yaw=60 pit=34 rol=11 foc=322 cx=157 cy=90   (writes v6.png and v6_2x.png)
import re,sys,math,numpy as np,cairocffi as C,cv2
src=open('banner_base.py').read()
# reuse logo / font / poly from the first draft
exec(src[:src.index('# ---------- the ship')].replace("sys.argv[1] if len(sys.argv)>1 else 'A'","'A'"))
G=lambda v:'%02x%02x%02x'%((int(round(v*255)),)*3)
K,WW=G(0),G(1)
CX,CY=292.,80.
# x of the foot, width, height, lean of the top, brightness (far to near)
CRY=[(252,8,16,6,1),(265,7,22,-7,1),(316,7,18,7,1),(327,9,27,-6,1),(236,16,52,-36,1),(346,18,60,46,1),(204,14,30,14,.95),(178,26,70,-52,.9),(140,18,44,24,.8),(372,12,30,-9,.8),(436,20,58,-26,.62),(492,14,34,20,.55),(545,26,62,40,.55),(588,14,34,-16,.5),(640,16,40,18,.5),(672,24,66,-34,.5)]
HH,WD=H*S,W*S
Y,X=np.mgrid[0:HH,0:WD].astype(np.float32); X=(X+.5)/S;Y=(Y+.5)/S
gray=lambda s:arr(s)[...,0].astype(np.float32)/255
alpha=lambda s:arr(s)[...,3].astype(np.float32)/255
def over(b,s):
    a=arr(s).astype(np.float32)/255;return b*(1-a[...,3])+a[...,0]
# ---------- background: burst
dx,dy=X-CX,Y-CY;r=np.hypot(dx,dy*1.15);th=np.arctan2(dy,dx)
rs=np.random.RandomState(8)
ang=np.zeros(4096,np.float32)
for i in range(150):
    a=rs.randint(4096);w=rs.choice([3,6,12,30,60]);ang[np.arange(a,a+w)%4096]+=rs.uniform(.1,.55)
ang=cv2.GaussianBlur(np.tile(ang,(1,3)).reshape(1,-1),(0,0),2)[0,4096:8192];ang/=ang.max()
ray=ang[((th/(2*np.pi)+.5)*4095).astype(int)]
bg=.95*np.exp(-(r/62)**1.25)+.34*np.exp(-(r/190)**2)
bg*=(.86+.28*ray*np.clip(r/40,0,1))+.3*np.exp(-r/25);bg+=.10*np.clip(1-(CY-Y)/70,0,1)
bg=np.clip(bg,0,1)
ROT=0.;F0=118.;RW_=1.22
fadeX=lambda x:min(1,max(.66,1-(x-400)/420))
def tone(v,x,y,mn=.36,rg=.78,sc=185):
    d=math.hypot(x-CX,(y-CY)*1.2);return min(1,max(0,v*(mn+rg*math.exp(-d/sc))*fadeX(x)))
def P3(x,y,z): return (CX+x*F0/z,CY-y*F0/z)
rcx=lambda z:.030*max(0,z-2.2)**2
s,c=new();R0=np.random.RandomState(45)
# --- sky: stars, a ringed giant and its moon
for _ in range(70):
    x,y=R0.uniform(30,690),R0.uniform(13,CY-14)
    if math.hypot(x-CX,y-CY)<70: continue
    q=R0.choice([.7,.9,1.3]);c.arc(x,y,q*.6,0,7);c.set_source_rgba(1,1,1,.8*fadeX(x));c.fill()
def globe(x,y,rad,v):
    c.arc(x,y,rad,0,7);c.set_source_rgb(v*.42,v*.42,v*.42);c.fill()
    c.save();c.arc(x,y,rad,0,7);c.clip()          # lit from the light on the horizon
    a=math.atan2(CY-y,CX-x)
    for k in range(5):
        c.arc(x+math.cos(a)*rad*(.34+.2*k),y+math.sin(a)*rad*(.34+.2*k),rad,0,7);u=v*(.52+.12*k);c.set_source_rgb(u,u,u);c.fill()
    c.restore()
def rings(x,y,rad,front):
    c.save();c.translate(x,y);c.rotate(-.42)
    for a_,b_,v in((2.05,1.72,.95),(1.62,1.36,.6)):
        c.save();c.scale(1,.24);c.new_path()
        t0,t1=(0,math.pi) if front else (math.pi,2*math.pi)
        c.arc(0,0,rad*a_,t0,t1);c.arc_negative(0,0,rad*b_,t1,t0);c.close_path();c.restore();c.set_source_rgb(v,v,v);c.fill()
    c.restore()
gx_,gy_,gr=118,46,25
rings(gx_,gy_,gr,False);globe(gx_,gy_,gr,.95);rings(gx_,gy_,gr,True)
globe(367,30,8.5,.9)
# --- ground: facets, rocky and uneven
def hgt(x,z): return -1+.10*math.sin(x*2.1+z)+.08*math.sin(x*.9-z*1.7)+.05*math.sin(x*5.3+z*3.1)
zs=[.50*1.17**i for i in range(25)]
c.rectangle(0,CY,W,H);c.set_source_rgb(.5,.5,.5);c.fill()
for i in range(len(zs)-1,0,-1):
    z0,z1=zs[i-1],zs[i];st_=max(.26,z0*.24);n=int(420*z1/F0/st_)+2
    for k in range(-n,n+1):
        def V(kk,z,j):
            q=np.random.RandomState((kk*7919+j*104729+99991)%2**31);x=(kk+q.uniform(-.28,.28))*max(.26,zs[j]*.24);return (x,min(hgt(x,z),-.72 if z<3 else -.55),z)
        a_,b_,d_,e_=V(k,z0,i-1),V(k+1,z0,i-1),V(k+1,z1,i),V(k,z1,i)
        for t in((a_,b_,d_),(a_,d_,e_)):
            p=[P3(*v) for v in t];mx=sum(q[0] for q in p)/3
            if mx<-40 or mx>740: continue
            nn=np.cross(np.subtract(t[1],t[0]),np.subtract(t[2],t[0]));nn=nn/(np.linalg.norm(nn)+1e-9)*np.sign(nn[1] or 1)
            v=.50+.55*nn[2]+.35*nn[0]*np.sign(CX-mx)*1
            v=max(.10,min(1,v));g=tone(v,mx,sum(q[1] for q in p)/3)
            poly(c,p,G(g),G(g),.35)
# --- crystals
def shard(x,y,w,h,l,side):
    # a six-sided crystal: two faces and a cut tip; the face towards the light is bright
    sh=.70;dx=l*sh;bl,bm,br=(x-w/2,y),(x+.10*w*side,y+.16*w),(x+w/2,y)
    sl,sm_,sr=(bl[0]+dx,y-h*sh),(bm[0]+dx,y-h*(sh-.05)),(br[0]+dx,y-h*(sh+.02));tp=(x+l+.08*w*side,y-h)
    lit=lambda v:G(tone(v,x+l*.5,y-h*.5,.46,.72,210))
    f1,f2=(1.0,.40) if side<0 else (.40,1.0)
    lw=max(.45,min(1.3,w*.075))
    poly(c,[bl,bm,sm_,sl],lit(f1),K,lw);poly(c,[bm,br,sr,sm_],lit(f2),K,lw)
    poly(c,[sl,sm_,tp],lit(min(1,f1*1.25)),K,lw);poly(c,[sm_,sr,tp],lit(min(1,f2*1.3+.05)),K,lw)
def cluster(x,z,h,n,rs_):
    k=F0/z;px,py=P3(x,-1,z);side=1 if px<CX+rcx(z)*k*.3 else -1      # which side faces the light
    H_=h*k;w=H_*rs_.uniform(.20,.30)
    # shadow towards us, away from the light
    ax=(px-CX)/max(30,py-CY+12);c.move_to(px-w*1.3,py);c.line_to(px+w*1.3,py);ln=min(26,H_*.6);c.line_to(px+ax*ln,py+ln*.55);c.close_path();c.set_source_rgba(0,0,0,.35);c.fill()
    L_=[]
    for q in range(n):
        f=1 if q==0 else rs_.uniform(.35,.72);o=0 if q==0 else rs_.uniform(-1,1)*w*1.9
        lean=(rs_.uniform(-.62,.62) if q==0 else o/(w*1.9)*.75+rs_.uniform(-.15,.15))*H_*f
        L_.append((py+(0 if q==0 else rs_.uniform(-.1,.45)*w),px+o,w*f*rs_.uniform(.85,1.15),H_*f,lean))
    for y_,x_,w_,h_,l_ in sorted(L_): shard(x_,y_,w_,h_,l_,side)
R1=np.random.RandomState(7);CL=[]
for _ in range(2600):
    z=.95*(26/.95)**R1.uniform();x=R1.uniform(-420,420)*z/F0
    big=R1.uniform()
    h=(R1.uniform(.16,.42) if z<2.2 else R1.uniform(.25,.8) if z<5 else R1.uniform(.8,2.2))
    if z>4.2 and big<.24: h=R1.uniform(.24,.46)*z*1.05                 # giants, tall above the horizon
    if abs(x-rcx(z))<RW_+.22+h*.30: continue
    if any(abs(x-a)*F0/z<(4+h*F0/z*.34) and abs(math.log(z/b))<.10 for a,b,_h,_n in CL): continue
    CL.append((x,z,h,R1.randint(2,6)))
    if len(CL)>=300: break
CL+=[(-1.72*1.0,2.6,.95,5),(1.95,3.3,1.5,5),(-2.9,4.6,2.5,5),(2.9,5.2,2.35,5),(-5.0,6.2,3.4,4),(5.6,7.0,3.1,5),(3.5,2.9,1.25,6),(4.6,3.0,1.2,6),(2.55,2.05,.62,6),(7.9,3.6,1.9,5),(9.4,3.7,1.75,5),(10.6,3.3,1.5,5),(5.9,2.5,.75,6),(6.9,2.3,.62,5),(-2.25,1.9,.52,6),(8.3,5.6,2.9,4),(13.2,6.4,3.2,4)]
print('clusters',len(CL))
road_done=[]
rz_=[.55*1.20**i for i in range(19)]
def road(i):
    z0,z1=rz_[i],rz_[i+1];a_,b_=rcx(z0),rcx(z1);yy=-.93
    q=[P3(a_-RW_,yy,z0),P3(a_+RW_,yy,z0),P3(b_+RW_,yy,z1),P3(b_-RW_,yy,z1)]
    my=(q[0][1]+q[2][1])/2;g=lambda v:G(min(1,tone(v,(q[0][0]+q[1][0])/2,my,.42,.58,190)))
    for sd in(-1,1): poly(c,[P3(a_+sd*(RW_+.13),yy,z0),P3(b_+sd*(RW_+.13),yy,z1),P3(b_+sd*(RW_+.13),-1.1,z1),P3(a_+sd*(RW_+.13),-1.1,z0)],G(.05))
    poly(c,q,g(.74 if i%2 else .66),K,min(1.6,.4+.8/z0))
    for sd in(-1,1): poly(c,[P3(a_+sd*RW_,yy,z0),P3(a_+sd*(RW_+.13),yy+.06,z0),P3(b_+sd*(RW_+.13),yy+.06,z1),P3(b_+sd*RW_,yy,z1)],g(1.2),K,min(1.2,.3+.6/z0))
    for u in(-.33,.33):
        c.move_to(*P3(a_+u*RW_,yy,z0));c.line_to(*P3(b_+u*RW_,yy,z1));c.set_source_rgb(0,0,0);c.set_line_width(min(1,.3+.5/z0));c.stroke()
CL.sort(key=lambda q:-q[1]);k_=len(rz_)-2;RC=np.random.RandomState(3)
for q in CL:
    while k_>=0 and rz_[k_]>q[1]: road(k_);k_-=1
    cluster(*q,RC)
while k_>=0: road(k_);k_-=1
bg=over(bg,s)
core=np.exp(-(r/20)**2)+.55*np.exp(-(np.abs(dy)/2.2))*np.exp(-np.abs(dx)/120)
bg=np.clip(bg+core,0,1)
# ---------- ship
Fc=[]
def face(p,k): Fc.append((np.array(p,float),k))
def loft(secs,k,mir=False,cap=True,capk=None):
    for sg in((1,-1) if mir else (1,)):
        ss=[[(x*sg,y,z) for x,y,z in q] for q in secs]
        for a,b in zip(ss,ss[1:]):
            for i in range(len(a)): j=(i+1)%len(a);face([a[i],a[j],b[j],b[i]],k)
        if cap: face(ss[0],capk or k);face(ss[-1],'jet')
def oc(cx,z,yb,yt,w,bt=.55,bb=.6,ym=.45,sl=0):
    h=yt-yb;m=yb+h*ym
    return [(cx-w*bt,yt,z),(cx+w*bt,yt,z-sl),(cx+w,m+h*.18,z-sl),(cx+w,m-h*.12,z-sl),(cx+w*bb,yb,z-sl),(cx-w*bb,yb,z),(cx-w,m-h*.12,z),(cx-w,m+h*.18,z)]

from raw import Mo
KF=1.9
E_=lambda z:32.3*(83.6-z)/159.6            # half width of the dart at z
ry=lambda z:-3.8+(83.6-z)*.1364            # height of the ridge
no,rl,rr,tp,tl,tr,ml,mr=Mo[3][0]*KF
dn=np.array([0,-6.5,3])
face([no,rl,tp],'side');face([no,rr,tp],'side');face([tp,rl,rr],'rear')
nb=no+[0,-1.6,-4]
for e in(rl,rr): face([no,e,e+dn,nb],'chin')
face([nb,rl+dn,rr+dn],'under');face([rl,rr,rr+dn,rl+dn],'rear')
for g,r_,t_,m_ in((-1,rl,tl,ml),(1,rr,tr,mr)):
    o=np.array([2.6*g,-1.,0])
    face([r_,t_,m_],'fin');face([r_+o,t_+o*.6,m_+o],'fin')
    face([r_,t_,t_+o*.6,r_+o],'edge');face([t_,m_,m_+o,t_+o*.6],'edge')
def can(z,w,h,d=4): y=ry(z);return oc(0,z,y-d,y+h,w,.42,1,.5)
loft([can(34,.8,.4),can(20,3.4,4.2),can(2,5,6.6),can(-20,4.6,5.2),can(-30,4.2,4)],'glass')
loft([can(-29,5.6,3.4,6),can(-36,6.4,6,7),can(-62,6,4.4,7),can(-80,4.6,2,6)],'spine',capk='intake')
HERO=Fc
SMALL=[[(np.array([v[i] for i in f],float),'s%d'%n) for f in F] for n,(v,F) in enumerate(Mo)]
NV=[]
for f in Mo[4][1]:
    fin=5 in f or 6 in f
    p=np.array([Mo[4][0][i] for i in f],float)
    NV.append((p,'s6' if fin else 's5'))
    if fin:
        o=np.array([1.8 if p[:,0].mean()>0 else -1.8,-.6,0]);NV.append((p+o,'s6'))
        for i in range(3): NV.append((np.array([p[i],p[(i+1)%3],p[(i+1)%3]+o,p[i]+o]),'edge'))
SMALL[4]=NV;_g=Fc;Fc=SMALL[4]
rn=lambda z:6-(z-4)*.15 if z>4 else 6+(4-z)*.2
def c5(z,w,h,d=3): return oc(0,z,rn(z)-d,rn(z)+h,w,.42,1,.5)
loft([c5(24,.7,.3),c5(14,2.6,2.3),c5(3,4,4),c5(-10,3.4,2.6)],'glass')
loft([c5(-10,4.4,2),c5(-18,5,3.4),c5(-34,3.4,1.2)],'spine',capk='intake')
for g in(1,-1): loft([oc(15*g,-14,0,6,3),oc(15.6*g,-26,1,8.5,3.6),oc(16*g,-46,1,6,2.8)],'spine',capk='intake')
Fc=_g
SMALL[3]=[(p/KF,{'side':'s3','fin':'s4','chin':'edge'}.get(k,k)) for p,k in HERO]
_f=Fc;Fc=SMALL[0]
rt=lambda z:2+(44-z)*.186
def c0(z,w,h,d=3): return oc(0,z,rt(z)-d,rt(z)+h,w,.42,1,.5)
loft([c0(22,.8,.3),c0(12,2.6,2.4),c0(0,3.6,3.6),c0(-12,3,2.4)],'glass');loft([c0(-12,3.8,2),c0(-20,4.2,3.4),c0(-38,3.2,1.6)],'spine',capk='intake')
Fc=SMALL[1]
loft([oc(0,2,4,6,1.6,.5,1),oc(0,-8,6,12.5,4,.45,1),oc(0,-18,8,15.5,4.4,.45,1),oc(0,-27,5,11.5,3.2,.5,1)],'glass')
for g in(1,-1): loft([oc(8*g,-8,2,7.5,2.6),oc(7.6*g,-18,3,9.5,3),oc(6.4*g,-34,1,6,2)],'spine',capk='intake')
Fc=_f
# decals: texture in 10 px per unit
def tex(w,h,fn):
    s=C.ImageSurface(C.FORMAT_ARGB32,int(w*10),int(h*10));c=C.Context(s);c.scale(10,10);fn(c)
    return np.frombuffer(s.get_data(),np.uint8).reshape(s.get_height(),s.get_width(),4)[...,3].astype(np.float32)/255
def big45(c):
    q=11/15.;p=lambda x,r:((x+(14-r)/3-82)*q+1,(r-7)*q+1)
    for g in([(83,7),(86,7),(86,13),(89,13),(89,7),(92,7),(92,22),(89,22),(89,16),(83,16)],[(95,7),(104,7),(104,10),(98,10),(98,13),(104,13),(104,22),(95,22),(95,19),(101,19),(101,16),(95,16)]):
        c.move_to(*p(*g[0]));[c.line_to(*p(*a)) for a in g[1:]];c.close_path()
    c.fill()
T45=tex(20,13,big45)
def words(t,sz):
    def f(c):
        c.select_font_face('Liberation Sans',C.FONT_SLANT_ITALIC,C.FONT_WEIGHT_BOLD);c.set_font_size(sz);c.move_to(.6,sz*.8);c.show_text(t)
    return f
Tteam=tex(50,9,words('TEAM a.r.g.',8.6))
def samp(t,u,v):
    a=(u*10).astype(int);b=(v*10).astype(int);ok=(a>=0)&(b>=0)&(a<t.shape[1])&(b<t.shape[0])
    return np.where(ok,t[np.clip(b,0,t.shape[0]-1),np.clip(a,0,t.shape[1]-1)],0)
A=dict(yaw=-50,pit=30,rol=-17,dist=205,foc=262,cx=172,cy=84)
for a in sys.argv[1:]:
    if '=' in a: k,v=a.split('=');A[k]=float(v)
def R(a,ax):
    a=math.radians(a);c,s=math.cos(a),math.sin(a)
    return np.array({'x':[[1,0,0],[0,c,-s],[0,s,c]],'y':[[c,0,s],[0,1,0],[-s,0,c]],'z':[[c,-s,0],[s,c,0],[0,0,1]]}[ax])
M=R(A.get('spin',0),'z')@R(A['pit'],'x')@R(A['yaw'],'y')@R(A['rol'],'z')
dist,foc,cx,cy=A['dist'],A['foc'],A['cx'],A['cy']
def proj(p):
    v=np.array(p,float)@M.T;f=foc/(dist-v[2]);return (cx+v[0]*f,cy-v[1]*f)
NEAR=1 if proj((46,0,0))[1]>proj((-46,0,0))[1] else -1
def ship(Fc,M,off,foc,cx,cy,ow=9,ln=.35):
    off=np.array(off,float)
    zb=np.full((HH,WD),-1e9);idb=np.zeros((HH,WD),np.int32);col=np.zeros((HH,WD),np.float32);oz=np.zeros((HH,WD),np.float32)
    nl=lambda a:np.array(a,float)/np.linalg.norm(a)
    Lk=nl([-.25,.9,.45]);Lr=nl([.9,.35,-.35])
    for n,(p,k) in enumerate(Fc,1):
        v=p@M.T+off;ctr=v.mean(0);N=np.cross(v[2]-v[0],v[3]-v[1] if len(v)>3 else v[1]-v[0]);l=np.linalg.norm(N)
        if l<1e-9: continue
        N/=l
        if N@(-ctr)<0:N=-N
        No=N@M/np.linalg.norm(N@M)      # normal in ship space
        w=-1/v[:,2];q=v[:,:2]*(foc*w)[:,None]*[1,-1]+[cx,cy]
        for i in range(1,len(p)-1):
            t=[0,i,i+1];a,b,c=q[t]*S
            x0,y0=np.floor(np.min([a,b,c],0)).astype(int);x1,y1=np.ceil(np.max([a,b,c],0)).astype(int)
            x0,y0=max(x0,0),max(y0,0);x1,y1=min(x1,WD-1),min(y1,HH-1)
            de=(b[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(b[1]-a[1])
            if x1<x0 or y1<y0 or abs(de)<1e-9: continue
            yy,xx=np.mgrid[y0:y1+1,x0:x1+1]+.5
            l1=((xx-a[0])*(c[1]-a[1])-(c[0]-a[0])*(yy-a[1]))/de;l2=((b[0]-a[0])*(yy-a[1])-(xx-a[0])*(b[1]-a[1]))/de;l0=1-l1-l2
            W_=l0*w[0]+l1*w[i]+l2*w[i+1];e=-1e-4;sub=(slice(y0,y1+1),slice(x0,x1+1))
            m=(l0>=e)&(l1>=e)&(l2>=e)&(W_>zb[sub])
            if not m.any(): continue
            O=(l0[...,None]*w[0]*p[0]+l1[...,None]*w[i]*p[i]+l2[...,None]*w[i+1]*p[i+1])/W_[...,None]
            sx,y,z=O[...,0],O[...,1],O[...,2];x=abs(sx)
            Vv=-(O@M.T+off);Vv/=np.linalg.norm(Vv,axis=-1,keepdims=True)
            hv=Vv+Lk;hv/=np.linalg.norm(hv,axis=-1,keepdims=True)
            dif=max(0,N@Lk);rim=max(0,N@Lr)
            spec=np.clip(hv@N,0,1)**38
            fres=(1-np.clip(Vv@N,0,1))**3
            al=np.full(x.shape,.92);gl=.35
            top=No[1]>.75
            line=np.zeros(x.shape,bool)
            if k=='side':
                e=E_(z);d=e-x
                al[(z>42)&(z<54)]=.1;al[(z>57)&(z<59.5)]=.1
                m1=(d>1.5)&(d<7.6)&(z<44);al[m1]=.36;near=sx*NEAR>0
                al=np.where(m1&(samp(Tteam,(np.where('spin' in A,z+5,30-z))*1.35,np.where(near,6.9-d,d-2.2)*1.5)>.5),1.1,al)
                al=np.where((z<8)&(samp(T45,(np.where('spin' in A,z+47,-20-z))*.76,np.where(near,x-6.6,21.4-x)*.88)>.5),.05,al)
                al[(d>9)&(z<18)&(z>-14)&(np.mod(z-x*.9,8)<3.6)&(x>5.5)]=.12
                al[(z<-58)&(z>-70)&(np.mod(z,3.4)<1.7)&(x>8)&(d>9.5)]=.08
                line|=(abs(z-36)<.3)|(abs(z+17)<.3)|(abs(z+54)<.3)|(abs(d-8.4)<.22)|(d<1.2)
            if k=='spine': al[(np.mod(z,6)<2.6)&(z<-44)]=.15
            if k in('rear','chin'): al[:]=.3
            if k=='fin':
                al[(y>29)]=.08;al[(y>25)&(y<27)]=.08;al[(z<-70)&(y<25)]=.4
                line|=abs(y-16)<.3
            small=k[0]=='s' and k[1:].isdigit()
            if small:
                al[:]=1.15;gl=.3;dk=.08;gr=.5
                if k in('s0','s3'):
                    d=(22*(44-z)/74 if k=='s0' else 17*(44-z)/84)-x
                    al[(d<3.2)&(z<18)]=gr
                    al[(z>18)&(z<25)]=dk
                    al[(z<-21)&(z>-26)&(d>3.2)]=dk
                    line|=(abs(z+8)<.4)|((abs(d-3.4)<.4)&(z<18))
                    if k=='s0' and N@M@[0,0,1]<-.4: al[:]=.3
                if k=='s4': al[y>14]=dk
                if k=='s5':
                    d=30*(44-z)/88-x
                    al[:]=.2
                    al[d<4.2]=1.2;al[(d>5.4)&(d<7)]=1.2
                    al[z>25]=1.2;al[(z<22)&(z>19)]=1.2
                    al[(z<-26)&(z>-31)&(d>7)]=1.2
                if k=='s6': al[:]=.2;al[y>14]=1.15;al[(y>9.5)&(y<11.5)]=1.15
                if k=='s1':
                    al[(x>10.2)&(z<16)]=gr
                    al[(z>16)&(z<23)]=dk
                    al[(z<-33)&(z>-38)]=dk
                    line|=(abs(z-3)<.4)|((abs(x-10)<.4)&(z<16))
                if k=='s2':
                    top_=24*(44-z)/86
                    al[(z>14)&(z<21)]=dk
                    al[(y<top_*.3)&(z<14)]=gr
                    al[(z<6)&(z>-11)&(y>top_*.48)&(y<top_*.8)]=.03
                    al[(z<-32)]=dk;al[(z<-24)&(z>-28)]=dk
                    line|=(abs(z+17)<.4)|((abs(y-top_*.33)<.4)&(z<14))
            if k in('edge','under'): al[:]=.32
            if k=='fin':
                al[(y>31)]=.1;al[(y>26)&(y<28.5)]=.1
                line|=abs(y-14)<.35
            if k=='glass': al[:]=.05;gl=1.
            if k=='intake': al[:]=.02;gl=.0;
            if k=='jet': al[:]=1.
            amb=.42+.12*np.clip(y/20,-1,1)
            val=al*(amb+.74*dif+.42*rim)+gl*spec*.8+fres*(.18+.5*rim)*(gl>0)
            if small: val=np.where(al>1,np.maximum(val,.74),val)
            if k=='glass': val+=.75*((abs(z-4-x*1.6)<2.6)|(abs(z+5-x*1.6)<1))*(.4+dif)
            if k=='jet': val[:]=1
            val[line]*=.25
            zb[sub][m]=W_[m];idb[sub][m]=n;col[sub][m]=val[m];oz[sub][m]=z[m]
    e=np.zeros((HH,WD),np.uint8);e[:,1:]|=idb[:,1:]!=idb[:,:-1];e[1:]|=idb[1:]!=idb[:-1]
    mask=(idb>0).astype(np.uint8)
    hi=cv2.dilate(e,np.ones((2,2),np.uint8));col=np.where((hi>0)&(mask>0),col*ln,col)
    el=lambda n:cv2.getStructuringElement(cv2.MORPH_ELLIPSE,(n,n))
    out=cv2.dilate(mask,el(ow));col=np.where(mask>0,col,0)
    return np.clip(col,0,1).astype(np.float32),out.astype(np.float32),oz,mask
sc,sa,oz,sm=ship(HERO,M,(0,0,-dist),foc,cx,cy)
# the four pods of the game, on the road
ca,sa_=math.cos(-ROT),math.sin(-ROT);Rz=np.array([[ca,-sa_,0],[sa_,ca,0],[0,0,1]])
PODS=[(0,342,99,23,10),(1,304,97,22,-10),(3,334,132,28,6),(2,237,136,37,-14),(4,279,134,36,-6)]
for n,gx,gy,wd,yw in PODS:
    pc,pa,_,_=ship(SMALL[n],Rz@R(27,'x')@R(yw,'y'),(0,0,-420),420*wd/44,gx,gy,5,.3)
    s,c=new();w=wd*.3
    c.move_to(gx-w,gy);c.line_to(gx+w,gy);c.line_to(gx+(CX-gx)*.6,gy+(CY-gy)*.6);c.close_path();c.set_source_rgba(1,1,1,.55);c.fill()
    bg=over(bg,s);bg=bg*(1-pa)+pc*pa
# frame: the ship flies over it
s,c=new();Lx,Tp,Rr,B=26,12,W-12,H-12
fr=[(Lx+14,Tp),(Rr,Tp),(Rr,B),(Lx,B),(Lx,Tp+14)]
poly(c,fr,WW);pm=alpha(s)
# motion blur of the tail towards the light
vx,vy=proj((0,0,-4000));print('vanish',vx,vy)
def zoom(im,n,a):
    acc=np.zeros_like(im);
    for i in range(n):
        f=1-a*i/n;Mx=np.float32([[f,0,(1-f)*KX*S],[0,f,(1-f)*KY*S]]);acc+=cv2.warpAffine(im,Mx,(WD,HH))*(1-i/n)
    return acc/sum(1-i/n for i in range(n))
n_,t_=np.array(proj((0,0,84))),np.array(proj((0,8,-84)))
KX,KY=CX,CY
if 'spin' in A: KX,KY=t_+(t_-n_)*A.get('tr',.9)      # the trail streams out behind the ship
bl_c=zoom(sc*sa,48,.6);bl_a=zoom(sa,48,.6)
zf=np.clip((-30-oz)/60,0,.6)*sm           # tail part gets blurred
zf=cv2.GaussianBlur(zf,(0,0),6)*sa
out=bg*(1-bl_a*.75)+bl_c*.75*1.15
# jets
s,c=new()
for g in(12,-12):
    for w,l,a in((10,190,.35),(6,150,.6),(2.6,110,1)):
        o=8
        p,q=proj((g-w,o,-78)),proj((g+w,o,-78));t=l/200
        m=((p[0]+q[0])/2,(p[1]+q[1])/2);e=(m[0]+(KX-m[0])*t,m[1]+(KY-m[1])*t)
        poly(c,[p,q,e]);c.set_source_rgba(1,1,1,a);c.move_to(*p);c.line_to(*q);c.line_to(*e);c.close_path();c.fill()
out=over(out,s);out=np.clip(out,0,1)
# ---------- title and print
s,c=new()
c.save();c.move_to(*fr[0]);[c.line_to(*q) for q in fr[1:]];c.close_path();c.clip()
ls=3.7;lx,ly=672-105*ls,CY
sh=C.ImageSurface(C.FORMAT_ARGB32,WD,HH)
logo(c,lx,ly,ls,WW,K,lx+14*ls,Rr+2)
poly(c,[(CX,ly-.2),(lx+14.2*ls,ly-.5*ls),(lx+14.2*ls,ly+.5*ls),(CX,ly+.2)],WW)
c.restore()
s2,c2=new()
c2.save();c2.move_to(*fr[0]);[c2.line_to(*q) for q in fr[1:]];c2.close_path();c2.clip()
x0=264
by=B-27
poly(c2,[(x0+9,by),(Rr,by),(Rr,B),(x0,B)],WW)
def marks(c,x,y):
    n=0
    for nm in("TETRA","DIAMOND","TWIN","FORK","NOVA"):
        c.save();c.translate(x,y)
        if n==0: poly(c,[(0,15),(8,0),(16,15),(8,10.5)],K)
        if n==1: poly(c,[(8,-1),(16,7.5),(8,16),(0,7.5)],K);poly(c,[(8,3.5),(12,7.5),(8,11.5),(4,7.5)],WW)
        if n==2: poly(c,[(4,0),(8,0),(4,15),(0,15)],K);poly(c,[(12,0),(16,0),(12,15),(8,15)],K)
        if n==3:
            poly(c,[(0,0),(3.6,0),(3.6,8),(6.2,10),(6.2,0),(9.8,0),(9.8,10),(12.4,8),(12.4,0),(16,0),(16,10),(9.8,15),(6.2,15),(0,10)],K)
        if n==4: poly(c,[(8,-2),(10.4,5.2),(18,7.5),(10.4,9.8),(8,17),(5.6,9.8),(-2,7.5),(5.6,5.2)],K)
        c.restore();text(c,x+20,y+3,nm,2,K);x+=20+len(nm)*8+11;n+=1
marks(c2,x0+17,by+6)
bx=Rr-44;x=0;rb=np.random.RandomState(45)
while x<32:
    w=rb.choice([1,1,2,3]);c2.rectangle(bx+x,by+5,w,17);x+=w+rb.choice([1,1,2])
c2.set_source_rgb(0,0,0);c2.fill()
def tx(c,x,y,t,k,right=False):
    for ox in(-k,0,k):
        for oy in(-k,0,k): text(c,x+ox,y+oy,t,k,K,right)
    text(c,x,y,t,k,WW,right)
tx(c2,lx+107*ls,Tp+4,"A BRAND NEW FUTURISTIC POD RACER",2,True)
tx(c2,lx+20*ls+14,ly+8.5*ls+6,"16 TRACKS / 5 PODS / 1 CHAMPION",2)
c2.restore()
lay=alpha(s)
glow=cv2.GaussianBlur(cv2.resize(cv2.dilate(lay,np.ones((9,9))),(WD//4,HH//4),interpolation=cv2.INTER_AREA),(0,0),5)
out*=1-.62*np.clip(cv2.resize(glow,(WD,HH))*1.3,0,1)
out=over(out,s);out=over(out,s2)
out=1-(1-out)*pm                                   # white margin
o_s=sc*(1-zf)+zf*np.clip(bl_c*1.25+bg*.15,0,1)
out=out*(1-sa)+o_s*sa
# duotone: only the house colours and what lies between them
st=[0,.52,1];lut=[[int(h[i:i+2],16) for h in(DK,MD,WH)] for i in(4,2,0)]
def save(sz,f):
    g=cv2.resize(np.clip(out,0,1),sz,interpolation=cv2.INTER_AREA)
    b=sz[0]//700;g[:b]=0;g[-b:]=0;g[:,:b]=0;g[:,-b:]=0      # the 1 pixel border
    cv2.imwrite(f,np.stack([np.interp(g,st,l) for l in lut],-1).round().astype(np.uint8))
save((1400,384),'v6_2x.png');save((700,192),'v6.png')
