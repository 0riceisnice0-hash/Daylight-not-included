import sys,os
sys.argv=[sys.argv[0]]
H=os.path.dirname(os.path.abspath(__file__)); p=os.path.join(H,"art3","Art","tools","preview.py"); s=open(p,encoding="utf8").read()
i=s.index("# yaw 180"); j=s.index("bpy.ops.mesh.primitive_plane_add"); k=s.index("for n, at, to, f in")
s=s[:i]+'put("SM_Planter",(0,0,0)); put("SM_Sprinkler_Base",(0,160,0)); put("SM_Sprinkler_Head",(0,160,92),20)\n'+s[j:k]+'at,to,f=(-330,-60,170),(0,55,35),40\n'+s[s.index("    d = Vector",k):].replace("    ","",1).replace("\n    ","\n").replace('f"tools_{n}.png"','"b3_look.png"').replace("OUT,",repr(H)+",")
exec(compile(s.replace("__file__",repr(p)),p,"exec"))
