import struct,itertools
f=lambda x: struct.unpack('f',struct.pack('f',x))[0]
def run(h,p,paras):
    p=f(p);size=f(h*p);views=[];base=0.
    for n in paras:
        real=0.
        for _ in range(n):
            views.append((len(views),f(base+real),_==0)); real=f(real+size)
        over=f(size-h); base=f(base+f(f(real-over)+over))
    return [(i,y,f(views[i-1][1]+size)) for i,y,first in views if i and not first and y!=f(views[i-1][1]+size)]
# paragraph line counts; a blank model sits between paragraphs
for h in (35,45): 
  for ps in ((1,1,3,1,1),(2,1,3,1,2),(2,1,2,1,1),(3,1,4,1,2)): print(h,ps,run(h,1.12,ps)[:2])
bad=0;n=0
for h in range(15,200):
  for a,b,c in itertools.product(range(1,9),repeat=3):
    n+=1; bad+=bool(run(h,1.125,(a,1,b,1,c)))
print("1.125 failures",bad,"of",n)
