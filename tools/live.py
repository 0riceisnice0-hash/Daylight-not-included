"""LIVE EDITOR CLIENT (lead, 21 Dec). Push changes into the ONE open editor (tools/live_editor.ps1) on the user's screen.

  python tools/live.py ping                      is the live editor up and listening?
  python tools/live.py exec "<python>"           run Python inside the editor (prints its output)
  python tools/live.py run <script.py> [args..]  run a script file inside the editor (sys.argv = [script, args..])
  python tools/live.py shot <name> X Y Z PITCH YAW [W H FOV]   picture from a camera (metres-free: UE cm, degrees) WITHOUT moving
                                                 the user's viewport -> Saved/Live/shots/<name>.png (prints the path)
  python tools/live.py save                      save the open level (the map on disk becomes what you see)

Rules: commands are short (seconds). One at a time (Saved/.live_lock). Never close or restart the editor yourself, never move the
user's viewport camera, never open another map in it. Big terrain re-imports: ask the lead first.
"""
import json
import os
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ENGINE_PY = os.path.join(os.environ.get("USERPROFILE", ""), "Epic Games", "UE_5.9", "Engine", "Plugins", "Experimental",
                         "PythonScriptPlugin", "Content", "Python")
sys.path.insert(0, ENGINE_PY)
import remote_execution as rx  # noqa: E402  (ships with the engine)

LOCK = os.path.join(ROOT, "Saved", ".live_lock")
SHOTS = os.path.join(ROOT, "Saved", "Live", "shots")


def _alive(pid):
    try:
        import ctypes
        h = ctypes.windll.kernel32.OpenProcess(0x1000, False, int(pid))
        if not h:
            return False
        code = ctypes.c_ulong()
        ctypes.windll.kernel32.GetExitCodeProcess(h, ctypes.byref(code))
        ctypes.windll.kernel32.CloseHandle(h)
        return code.value == 259
    except Exception:
        return False


def take_lock(timeout=300):
    t0 = time.time()
    while True:
        try:
            os.mkdir(LOCK)
            with open(os.path.join(LOCK, "pid"), "w") as f:
                f.write(str(os.getpid()))
            return
        except FileExistsError:
            try:
                owner = open(os.path.join(LOCK, "pid")).read().strip()
            except OSError:
                owner = ""
            if owner and not _alive(owner):
                drop_lock(force=True)
                continue
            if time.time() - t0 > timeout:
                sys.exit("live editor busy for %d s (Saved/.live_lock held by pid %s)" % (timeout, owner))
            time.sleep(0.2)


def drop_lock(force=False):
    try:
        os.remove(os.path.join(LOCK, "pid"))
    except OSError:
        pass
    try:
        os.rmdir(LOCK)
    except OSError:
        pass


def connect(wait=10.0):
    r = rx.RemoteExecution()
    r.start()
    t0 = time.time()
    node = None
    while time.time() - t0 < wait:
        nodes = [n for n in r.remote_nodes if "DaylightNotIncluded" in (n.get("project_name", "") + n.get("project_root", ""))]
        if nodes:
            node = nodes[0]
            break
        time.sleep(0.25)
    if not node:
        r.stop()
        sys.exit("live editor not reachable: is it open? (Builds\\Open Valley live editor.bat)")
    r.open_command_connection(node["node_id"])
    return r


def run(code, label="exec"):
    take_lock()
    try:
        r = connect()
        try:
            res = r.run_command(code, unattended=True, exec_mode=rx.MODE_EXEC_FILE)
        finally:
            r.stop()
    finally:
        drop_lock()
    for line in res.get("output", []):
        print(line.get("output", "").rstrip())
    if not res.get("success"):
        print("FAILED: %s" % res.get("result"))
        sys.exit(1)
    return res


SHOT_CODE = r'''
import unreal, os
w, h, fov = %(w)d, %(h)d, %(fov)f
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
import builtins
cam = getattr(builtins, "_dni_livecam", None)
try:
    ok = cam is not None and cam.get_world() == world
except Exception:
    ok = False
if not ok:
    cam = actors.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0), True)  # transient: never saved
    cam.set_actor_label("DNI_LiveCam")
    builtins._dni_livecam = cam
c = cam.capture_component2d
rt = c.get_editor_property("texture_target")
if rt is None or rt.size_x != w or rt.size_y != h:
    rt = unreal.RenderingLibrary.create_render_target2d(world, w, h, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    c.set_editor_property("texture_target", rt)
c.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
c.set_editor_property("always_persist_rendering_state", True)   # keeps Lumen/exposure history between frames
c.set_editor_property("capture_every_frame", False)
c.set_editor_property("fov_angle", fov)
cam.set_actor_location_and_rotation(unreal.Vector(%(x)f, %(y)f, %(z)f), unreal.Rotator(0.0, %(pitch)f, %(yaw)f), False, False)
c.capture_scene()
print("aimed")
'''

EXPORT_CODE = r'''
import unreal
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
import builtins
cam = builtins._dni_livecam
c = cam.capture_component2d
unreal.RenderingLibrary.export_render_target(world, c.get_editor_property("texture_target"), r"%(dir)s", "%(name)s.png")
print("shot", r"%(dir)s/%(name)s.png")
'''


def main(argv):
    if not argv or argv[0] in ("-h", "--help"):
        print(__doc__)
        return
    cmd = argv[0]
    if cmd == "ping":
        r = rx.RemoteExecution()
        r.start()
        time.sleep(2.0)
        nodes = r.remote_nodes
        r.stop()
        print(json.dumps(nodes, indent=1) if nodes else "no live editor answering")
        sys.exit(0 if nodes else 1)
    elif cmd == "exec":
        run(argv[1])
    elif cmd == "run":
        path = os.path.abspath(argv[1])
        src = open(path, encoding="utf-8").read()
        pre = "import sys\nsys.argv = %r\n__file__ = %r\n" % ([path] + argv[2:], path)
        run(pre + src)
    elif cmd == "shot":
        name = argv[1]
        x, y, z, pitch, yaw = (float(v) for v in argv[2:7])
        w = int(argv[7]) if len(argv) > 7 else 1920
        h = int(argv[8]) if len(argv) > 8 else 1080
        fov = float(argv[9]) if len(argv) > 9 else 90.0
        os.makedirs(SHOTS, exist_ok=True)
        d = SHOTS.replace("\\", "/")
        run(SHOT_CODE % dict(x=x, y=y, z=z, pitch=pitch, yaw=yaw, w=w, h=h, fov=fov))
        grab = "import builtins\nbuiltins._dni_livecam.capture_component2d.capture_scene()"
        for _ in range(int(os.environ.get("LIVE_SHOT_FRAMES", "6"))):   # separate frames: Lumen + exposure history build up
            time.sleep(0.3)
            run(grab)
        run(EXPORT_CODE % dict(dir=d, name=name))
    elif cmd == "save":
        run("import unreal\nok = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()\nprint('saved' if ok else 'SAVE FAILED')")
    else:
        sys.exit("unknown command %s (see --help)" % cmd)


if __name__ == "__main__":
    main(sys.argv[1:])
