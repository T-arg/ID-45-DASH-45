import re,numpy as np,cv2,math
t=open(__import__('os').path.join(__import__('os').path.dirname(__import__('os').path.abspath(__file__)),'../../DASH50_AB/tools/models.h')).read()
Mo=[]
for i in range(5):
    v=np.array(eval('['+re.search(r'mdl%d_v\[\] = {(.*?)}'%i,t)[1]+']'),float).reshape(-1,3)-[55,20,56]
    f=eval('['+re.search(r'mdl%d_f\[\] = {(.*?)}'%i,t)[1]+']');F=[];k=0
    while k<len(f): n=f[k]&15;F.append(f[k+1:k+1+n]);k+=n+1
    Mo.append((v,F))
if __name__=='__main__':
    def R(a,ax):
        a=math.radians(a);c,s=math.cos(a),math.sin(a)
        return np.array({'x':[[1,0,0],[0,c,-s],[0,s,c]],'y':[[c,0,s],[0,1,0],[-s,0,c]],'z':[[c,-s,0],[s,c,0],[0,0,1]]}[ax])
    im=np.full((900,1600,3),90,np.uint8)
    for row,(y,p,r) in enumerate([(-50,30,-17),(-38,22,-12),(-140,28,12)]):
      M=R(p,'x')@R(y,'y')@R(r,'z')
      for i,(v,F) in enumerate(Mo):
        q=v*1.5@M.T;s=(q[:,:2]*(520/(205-q[:,2]))[:,None]*[1,-1]+[200+400*i,150+300*row])
        for f in sorted(F,key=lambda f:q[f,2].mean()):
            n=np.cross(q[f[1]]-q[f[0]],q[f[2]]-q[f[0]]);n/=np.linalg.norm(n)
            c=int(110+130*abs(n@[-.25,.9,.3]));P=s[f].astype(np.int32)
            cv2.fillPoly(im,[P],(c,c,c),cv2.LINE_AA);cv2.polylines(im,[P],True,(0,0,0),2,cv2.LINE_AA)
    cv2.imwrite('raw.png',im)
