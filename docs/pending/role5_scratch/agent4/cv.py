import sys,re,os
names=[l.strip() for l in open(sys.argv[1]) if l.strip()]
res={}
for root in ['Engine/Private','Renderer/Private','RenderCore/Private','Core/Private','RHI/Private','Engine/Classes/Engine']:
    for d,_,fs in os.walk(root):
        for f in fs:
            if not f.endswith(('.cpp','.h')): continue
            s=open(os.path.join(d,f),encoding='utf8',errors='ignore').read()
            for m in re.finditer(r'TEXT\("([A-Za-z0-9_.]+)"\)\s*,|ConsoleVariable\s*=\s*"([^"]+)"',s):
                n=m.group(1) or m.group(2)
                if n not in names: continue
                pre=s[max(0,m.start()-160):m.start()]
                if not re.search(r'AutoConsoleVariable|RegisterConsoleVariable|ConsoleVariable',pre) : continue
                if re.search(r'(Find\w*|Get\w*)\(\s*$',pre): continue
                fl=re.search(r'ECVF_[A-Za-z_| ]+',s[m.end():m.end()+1600])
                dv=s[m.end():m.end()+50].strip().split(',')[0]
                res.setdefault(n,[]).append((f,dv[:40],fl.group(0) if fl else None))
for n in names: print(n,res.get(n))
