import random, statistics as st
# Not Unreal: a learner with one hand mirror, one lit plant at a time, after the opening walk.
def run(rate, ripen=15, jog=450, spill=.3, think=1.0, seed=0):
    r=random.Random(seed); t=25*think                      # looking about, reading
    w=lambda d:d/jog+1.0*think
    t+=w(1100); t+=3*3*think                               # to the bed, three seeds
    t+=w(1800)+2*think+w(1800); wet=[0]*3
    for i in range(3): t+=3*think; wet[i]=t                # can to the pool and back, pours
    t+=w(700)+4*think                                      # into the light, aims
    g=[0.]*3; dry=0; first=None; ripe=[]
    for i in range(3):
        t+=2.5*think
        while g[i]<1:
            t+=.1
            for j in range(3):
                soil=t-wet[j]<.92*140
                if not soil: dry+=1
                k=rate*r.uniform(.6,1.15) if j==i else spill*rate if abs(j-i)==1 else 0
                if soil: g[j]=min(1,g[j]+.1*min(k,1)/ripen)
            if t>1500: break
        ripe.append(t); first=first or t
        if i==1:                                           # two plants: 10 tomatoes = 65 coins with the order bonus
            two=t+w(700)+10*.5+w(1650)+5*think
    return first,two,ripe[-1],dry
for name,kw in (("good aim",dict(rate=1)),("learner",dict(rate=.7,think=1.5)),("slow learner",dict(rate=.5,think=2.2)),("learner, v1 numbers",dict(rate=.7,think=1.5,ripen=36,jog=290))):
    print(f"{name:20s} first ripe %.0f s, 65 coins at lift %.0f s, third ripe %.0f s, dry ticks %d"%run(**kw))
