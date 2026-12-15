"""python apply.py <stage folder> [--apply]   Copies a drafted stage into the project. Refuses if a target changed since it was drafted."""
import filecmp, os, shutil, sys
H = os.path.dirname(os.path.abspath(__file__)); R = os.path.abspath(os.path.join(H, "..", "..", "..")); st = os.path.join(H, sys.argv[1]); bad = []
for f in sorted(os.listdir(st)):
    to = os.path.join(R, "tools" if f.endswith(".py") else os.path.join("Source", "DNI", "Optics"), f); base = os.path.join(H, "base", f)
    if os.path.exists(to) and not (os.path.exists(base) and filecmp.cmp(to, base, False)): bad.append(f)
print("changed since drafted, merge by hand:" if bad else "ready", bad or sorted(os.listdir(st)))
if "--apply" in sys.argv and not bad:
    for f in os.listdir(st): to = os.path.join(R, "tools" if f.endswith(".py") else os.path.join("Source", "DNI", "Optics"), f); shutil.copy(os.path.join(st, f), to); shutil.copy(os.path.join(st, f), os.path.join(H, "base", f))
    print("applied")
