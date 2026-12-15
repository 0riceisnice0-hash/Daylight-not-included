"""Coalesces compiles (INTEGRATOR). A fingerprint of everything a compile reads: Source/** (incl. Build.cs/Target.cs) and the .uproject,
by path, size and modified time. Used by tools/compile.bat:
  compile_fp.py check        exit 10: same as the last finished compile that succeeded; 11: same as the last one that failed; 0: changed
  compile_fp.py same         read only: exit 10 if the tree is unchanged since the last finished compile and it succeeded, else 1
  compile_fp.py save <code>  records the fingerprint taken at 'check' with the compile's exit code"""
import hashlib, json, os, sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
STATE = os.path.join(ROOT, "Saved", "compile_fp.json")


def fingerprint():
    h = hashlib.md5()
    files = [os.path.join(ROOT, "DaylightNotIncluded.uproject")]
    for base, dirs, names in os.walk(os.path.join(ROOT, "Source")):
        dirs.sort()
        files += [os.path.join(base, n) for n in sorted(names)]
    for path in files:
        try:
            st = os.stat(path)
        except OSError:
            continue
        h.update(f"{os.path.relpath(path, ROOT)}|{st.st_size}|{st.st_mtime_ns}\n".encode())
    return h.hexdigest()


def load():
    try:
        with open(STATE) as f:
            return json.load(f)
    except (OSError, ValueError):
        return {}


def main():
    state = load()
    if sys.argv[1] == "check":
        fp = fingerprint()
        state["pending"] = fp
        with open(STATE, "w") as f:
            json.dump(state, f)
        if fp == state.get("fp") and os.path.isfile(os.path.join(ROOT, "Saved", "compile_last.log")):
            return 10 if state.get("code") == 0 else 11
        return 0
    if sys.argv[1] == "same":
        return 10 if fingerprint() == state.get("fp") and state.get("code") == 0 else 1
    if sys.argv[1] == "save":
        state.update(fp=state.get("pending"), code=int(sys.argv[2]))
        with open(STATE, "w") as f:
            json.dump(state, f)
    return 0


sys.exit(main())
