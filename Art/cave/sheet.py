"""blender -b -P sheet.py -- out.png a.png b.png ...  : contact sheet, two across."""
import bpy, sys, numpy as np
a = sys.argv[sys.argv.index("--") + 1:]; I = []
import os
for f in [os.path.abspath(x) for x in a[1:]]:
    i = bpy.data.images.load(f); w, h = i.size; p = np.empty(w * h * 4, np.float32); i.pixels.foreach_get(p); I.append(p.reshape(h, w, 4))
if len(I) % 2: I.append(I[0] * 0)
R = [np.concatenate(I[k:k + 2], 1) for k in range(0, len(I), 2)][::-1]; S = np.concatenate(R, 0); o = bpy.data.images.new("o", S.shape[1], S.shape[0]); o.pixels.foreach_set(S.ravel()); o.filepath_raw = os.path.abspath(a[0]); o.file_format = "PNG"; o.save()
