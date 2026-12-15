import io,contextlib
with contextlib.redirect_stdout(io.StringIO()): exec(open('sim2.py').read())
R=sun(256,60,1.2)
def rate(I,full,p,mn=.012): return 0 if I<=mn else min(1,I/full)**p
Y=-250+(2-2.5)*55
def light(off,up,stand,h,half):
    z=135; c=[L[j]+S[j]/S[2]*z for j in range(3)]; c[1]+=stand
    out,o,w=mirror(R,c,[1000,Y+off,45+h0/2+up],27.4,35.4,'e',.75)
    a=plants(out,o,w,h,half); return a[2],sum(a),max(a)
for nm,h0 in (("seedling",22),("half grown",60)):
  for stand in (0,35):
    print(nm,"mirror",stand,"cm off the shaft's middle")
    for rec in ((h0,17,.13,.7,"now"),(max(h0,40),24,.13,.7,"bigger box"),(max(h0,40),24,.07,.5,"bigger box + easier curve")):
      row=[]
      for off,up in ((0,0),(10,0),(20,0),(30,0),(40,0),(0,15),(0,30),(0,45),(0,-15),(0,-30),(20,20)):
        I,tot,best=light(off,up,stand,rec[0],rec[1]); row.append(f"{I:.3f}/{rate(I,rec[2],rec[3]):.2f}")
      print("  %-26s"%rec[4]," ".join(row))
print("offsets: 0, side 10 20 30 40, up 15 30 45, down 15 30, both 20")
