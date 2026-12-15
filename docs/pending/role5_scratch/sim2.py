import math
def norm(v): l=math.sqrt(sum(x*x for x in v));return [x/l for x in v]
def dot(a,b): return sum(x*y for x,y in zip(a,b))
def sub(a,b): return [x-y for x,y in zip(a,b)]
def cross(a,b): return [a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
def basis(n): 
    u=norm(cross([0,0,1],n)); return u,cross(n,u)
C=[1400,-1300,2600];L=[300,-300,0];S=norm(sub(L,C))
def sun(n,R,k):
    u,v=basis(S)
    return [[C[j]+R*((i+.5)/n)**(1/k)*(math.cos(i*2.39996323)*u[j]+math.sin(i*2.39996323)*v[j]) for j in range(3)] for i in range(n)]
def mirror(rays,c,tgt,hw,hh,shape,keep):
    o=norm(sub(tgt,c)); n=norm(sub(o,S)); u,v=basis(n); out=[]
    for p in rays:
        t=dot(sub(c,p),n)/dot(S,n); q=[p[j]+S[j]*t for j in range(3)]; d=sub(q,c); a,b=dot(d,u),dot(d,v)
        if (abs(a)<hw and abs(b)<hh) if shape=='r' else (a/hw)**2+(b/hh)**2<1: out.append(q)
    return out,o,keep/len(rays)
def plants(rays,d,w,h,half):
    r=[0]*6
    for o in rays:
        best=1e9;bi=None
        for p in range(6):
            y=-250+(p-2.5)*55;lo=(1000-half,y-half,45);hi=(1000+half,y+half,45+h);a,b=0,1e9
            for k in range(3):
                x,z=(lo[k]-o[k])/d[k],(hi[k]-o[k])/d[k];a=max(a,min(x,z));b=min(b,max(x,z))
            if a<b and a<best:best,bi=a,p
        if bi is not None:r[bi]+=w
    return r
print('inc elev',math.degrees(math.asin(-S[2])))
for k in (2,1.4,1.2,1.0):
  R=sun(256,60,k)
  for nm,hw,hh,sh,keep,z in(('hand',26,32,'e',.75,130),('hand+',28,36,'e',.75,130),('mount',64,72,'e',.88,150),('mount110x130',58,66,'r',.88,150)):
    c=[L[0]-S[0]/S[2]*z*1,L[1]-S[1]/S[2]*z,z]
    c=[L[j]+S[j]/S[2]*z for j in range(3)]
    for p in (2,):
      y=-250+(p-2.5)*55; res=[]
      for h,half in((22,17),(60,17),(95,22)):
        out,o,w=mirror(R,c,[1000,y,45+h/2],hw,hh,sh,keep)
        res.append((round(len(out)*w,2),[round(x,2) for x in plants(out,o,w,h,half)]))
      print(k,nm,res)
