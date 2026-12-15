import sys
from io_scene_fbx import parse_fbx
root,ver=parse_fbx.parse(sys.argv[-1])
for e in root.elems:
    if e.id==b'GlobalSettings':
        for p in e.elems[-1].elems: 
            if p.id==b'P' and p.props[0] in (b'UnitScaleFactor',b'UpAxis',b'FrontAxis',b'CoordAxis',b'TimeMode',b'CustomFrameRate'): print(p.props)
    if e.id==b'Objects':
        from collections import Counter
        print(Counter(x.id for x in e.elems))
        n=0
        for x in e.elems:
            if x.id==b'Model':
                n+=1
                if n<6 or b'Socket_R' in x.props[1]: print(x.props[1:], [p.props for q in x.elems if q.id==b'Properties70' for p in q.elems if b'Lcl' in p.props[0]])
        print([x.props[1] for x in e.elems if x.id==b'AnimationStack'][:3])
