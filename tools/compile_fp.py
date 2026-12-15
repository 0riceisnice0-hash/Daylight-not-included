"""Coalesces compiles (INTEGRATOR). A fingerprint of everything a compile reads: Source/** (incl. Build.cs/Target.cs) and the .uproject,
by path, size and modified time. Used by tools/compile.bat:
  compile_fp.py check        exit 10: same as the last finished compile that succeeded; 11: same as the last one that failed; 0: changed
  compile_fp.py same         read only: exit 10 if the tree is unchanged since the last finished compile and it succeeded, else 1
  compile_fp.py save <code>  records the fingerprint taken at 'check' with the compile's exit code"""
import hashlib, json, os, subprocess, sys, time

# Folding (INTEGRATOR): a plain tools/compile_locked.sh caller whose shell started before the last finished compile STARTED had its
# sources on disk for that compile, so that result answers it too (no second compile). Never for green_build (held-back files) or
# land.sh (copies files in after taking the lock): only compiles made with all owners' files count, and only compile_locked.sh folds.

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


def caller():
    """(start epoch, command line) of the nearest ancestor shell running compile_locked.sh, or None."""
    try:
        out = subprocess.run(["wmic", "process", "get", "ProcessId,ParentProcessId,CreationDate,CommandLine", "/format:list"],
                             capture_output=True, text=True, timeout=20).stdout
    except Exception:
        return None
    procs, cur = {}, {}
    for line in out.splitlines() + ["CommandLine="]:
        line = line.strip()
        if not line:
            continue
        k, _, v = line.partition("=")
        if k == "CommandLine" and "ProcessId" in cur:      # each record starts with CommandLine (blank lines also split keys)
            procs[cur["ProcessId"]] = cur
            cur = {}
        cur[k] = v
    pid = str(os.getppid())
    for _ in range(8):
        p = procs.get(pid)
        if not p:
            return None
        if "compile_locked.sh" in p.get("CommandLine", ""):
            d = p.get("CreationDate", "")[:14]
            try:
                return time.mktime(time.strptime(d, "%Y%m%d%H%M%S")), p["CommandLine"]
            except ValueError:
                return None
        pid = p.get("ParentProcessId")
    return None


def main():
    state = load()
    if sys.argv[1] == "check":
        last = state.get("last") or {}
        c = caller()
        state["plain"] = bool(c) and not os.environ.get("DNI_LOCK_HELD")
        if last.get("foldable") and os.path.isfile(os.path.join(ROOT, "Saved", "compile_last.log")):
            if c and last.get("started", 0) >= c[0]:
                print(f"Folded: a compile that started {time.strftime('%H:%M:%S', time.localtime(last['started']))}, after this request was made,"
                      f" already built these sources; its result follows.")
                return 10 if last.get("code") == 0 else 11
        fp = fingerprint()
        state["started"] = time.time()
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
        state["last"] = {"started": state.get("started", 0), "code": int(sys.argv[2]), "foldable": bool(state.get("plain"))}
        with open(STATE, "w") as f:
            json.dump(state, f)
    return 0


sys.exit(main())
