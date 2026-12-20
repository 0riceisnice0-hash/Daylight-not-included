import os, sys; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.join(os.path.dirname(HERE), "scripts")]
exec(open(os.path.join(HERE, "check.py")).read().split("D = {a[")[0])
D = {a["name"]: data(a["name"]) for a in MAN}; ALL = Scene(list(D), D)
zf = lambda x: (1203.6 - x) * 0.57735
for x in (-93, -43, 7, 57, 107, 157, 207):
    for y in (1756, 1806, 1856, 1906):
        h = ALL.cast((x, y, zf(x) + 150), (0, 0, -1), 400); print("DBG", x, y, round(zf(x)), h and (h[0], round(float(h[2][2])), round(float(h[3][2]), 2)), flush=True)
os._exit(0)
