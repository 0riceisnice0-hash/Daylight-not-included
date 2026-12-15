import numpy as np, math
P=np.array([-150,-180,150.]);O=np.array([600,-380,560.]);S=(P-O)/np.linalg.norm(P-O)
def nrm(y,p):
    y,p=map(math.radians,(y,p));return np.array([math.cos(p)*math.cos(y),math.cos(p)*math.sin(y),math.sin(p)])
def refl(y,p):
    n=nrm(y,p);return S-2*S.dot(n)*n
def aim(T):
    d=(T-P)/np.linalg.norm(T-P);n=d-S;n/=np.linalg.norm(n);return math.degrees(math.atan2(n[1],n[0])),math.degrees(math.asin(n[2]))
# sun rays
t=np.cross(S,[0,0,1.]);t/=np.linalg.norm(t);u=np.cross(t,S);N=128
pts=[34*math.sqrt((i+.5)/N)*np.array([math.cos(i*2.399963229728653),math.sin(i*2.399963229728653)]) for i in range(N)]
plants=[np.array([250,80+(i-2.5)*55,45.]) for i in range(6)]
def rate(I):
    if I<=.02:return 0
    x=min(1,(I-.02)/.2);return x*(2-x)
def solve(y,p,h=22,w=17):
    n=nrm(y,p);c=P+n*3.1;hits=[0]*6;hit=0;d=refl(y,p);ends=[]
    for a in pts:
        o=O+t*a[0]+u*a[1];k=(c-o).dot(n)/S.dot(n);q=o+S*k
        l=q-P;yy,pp=math.radians(y),math.radians(p)
        R=np.array([-math.sin(yy),math.cos(yy),0]);U=np.cross(n,R)
        if abs(l.dot(R))>51 or abs(l.dot(U))>41: continue
        hit+=1;best=None
        for i,b in enumerate(plants):
            lo=b-[w,w,0];hi=b+[w,w,h]
            with np.errstate(all='ignore'):
                a1=(lo-q)/d;a2=(hi-q)/d
            tn=np.minimum(a1,a2).max();tf=np.maximum(a1,a2).min()
            if tn<=tf and tn>0 and (best is None or tn<best[0]):best=(tn,i)
        if best:hits[best[1]]+=1
    return hit/N,[round(x/N*.85,3) for x in hits]
print('sun',S,'start dir',refl(-8,14.5),solve(-8,14.5))
for h,w in((22,17),(95,22)):
  for i,b in enumerate(plants):
    a=aim(b+[0,0,h/2]);f,I=solve(*a,h,w);print(h,i,'aim %.1f %.1f'%a,'glass',f,I,[round(rate(x),2) for x in I])
d=refl(-8,14.5);k=(640-P[0])/d[0];print('start lands at x=640',P+d*k)
