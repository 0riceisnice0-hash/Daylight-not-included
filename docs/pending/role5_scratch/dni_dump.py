import struct,sys
class R:
    def __init__(s,b): s.b=b; s.p=0
    def u(s,f):
        v=struct.unpack_from('<'+f,s.b,s.p); s.p+=struct.calcsize('<'+f); return v
    def blob(s):
        n,=s.u('i'); v=s.b[s.p:s.p+n]; s.p+=n; return v
    def st(s):
        n,=s.u('i')
        if n==0: return ''
        if n<0: v=s.b[s.p:s.p-2*n].decode('utf-16le'); s.p+=-2*n
        else: v=s.b[s.p:s.p+n].decode('latin1'); s.p+=n
        return v.rstrip('\0')
for f in sys.argv[1:]:
    r=R(open(f,'rb').read()); r.u('IiI'); b=R(r.blob()); t,play,money=b.u('qdi'); s=R(b.blob())
    v,n=s.u('ii'); print('==',f,'played',round(play),'money',money,'state',len(s.b),'records',n)
    for _ in range(n):
        i,c=s.st(),s.st(); tr=s.u('10d'); d=s.blob()
        print('  %-28s %-34s %4d bytes %s'%(i or '(built)',c.split('.')[-1],len(d),[round(x) for x in tr[4:7]]), d[:400] if 'Inv' in i else '')
