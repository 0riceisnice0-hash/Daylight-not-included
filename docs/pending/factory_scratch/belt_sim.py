import math
FULL,SP,STOP=45.,21.,9.; side=50*math.pi/2
def out(l): return 0 if l<.1 else .25+.75*min(1,(l-.1)/.2)
class W:
    def __init__(s,f,n,cap=10**9,fps=60):
        s.L=[100 if x==0 else side for x in f]; s.b=[[] for _ in f]; s.v=[0.]*len(f); s.t=s.wait=s.sm=s.clock=s.T=0.
        s.hop=n; s.got=0; s.cap=cap; s.dt=1/fps; s.first=s.last=None
    def room(s,i): return min([s.L[i]]+[s.L[i]-x for x in s.b[i] if x<s.L[i]+SP])
    def step(s,light):
        dt=s.dt; s.T+=dt; s.sm+=(light-s.sm)*(1-math.exp(-dt/.25)); s.clock+=dt
        if s.clock>.1: s.clock=0; s.t=FULL*out(s.sm)
        for i in reversed(range(len(s.b))):
            m=FULL/.8*dt; s.v[i]+=max(-m,min(m,s.t-s.v[i])); mv=s.v[i]*dt; b=s.b[i]; k=0
            while mv>0 and k<len(b):
                end=i+1==len(s.b)
                lim=b[k-1]+SP if k else (SP-s.room(i+1) if not end else (-1e9 if s.got<s.cap else STOP))
                b[k]=max(b[k]-mv,min(b[k],lim))
                if k or b[k]>0: k+=1; continue
                x=b.pop(0)
                if end: s.got+=1; s.first=s.first or s.T; s.last=s.T
                else: s.b[i+1]=sorted(s.b[i+1]+[s.L[i+1]+x])
        s.wait=max(0,s.wait-dt)
        if s.hop and s.wait<=0 and s.v[0]>=4 and s.room(0)>=SP: s.hop-=1; s.wait=1.1; s.b[0].append(s.L[0])
        for b in s.b:
            for a,c in zip(b,b[1:]): assert c-a>=SP-1e-6
    def total(s): return s.hop+s.got+sum(map(len,s.b))
crate=[0,-1,1,0,0]; lift=crate+[0]
for nm,f in (("crate",crate),("lift",lift)):
    w=W(f,10)
    while w.got<10: w.step(.75)
    print(nm,"from rest",round(w.first,1),round(w.last,1))
    w=W(f,0)
    for _ in range(180): w.step(.75)
    t=w.T; w.hop=10
    for _ in range(480): w.step(.75)
    t1=w.T; h=w.hop; r=sum(map(len,w.b))
    while any(w.v): w.step(0)
    print("  running: at 8 s riding",r,"hopper",h,"got",w.got,"; stopped after",round(w.T-t1,2),"riding",sum(map(len,w.b)),"hopper",w.hop)
    t2=w.T
    while w.got<10: w.step(.75)
    print("  all in",round(w.T-t2,1),"after light")
    w=W(f,0)
    for _ in range(180): w.step(.75)
    t=w.T; w.hop=10
    while w.got<10: w.step(.75)
    print("  running, undisturbed",round(w.first-t,1),round(w.last-t,1))
w=W(crate,0,cap=50); fed=0
for _ in range(60*300):
    a=min(40-w.hop,90-fed); w.hop+=a; fed+=a; w.step(.75); assert w.total()==fed
print("90:",w.got,sum(map(len,w.b)),w.hop)
