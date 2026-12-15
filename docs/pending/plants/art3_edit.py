"""Beta 3 art on top of art_edit.py: planter, sprinkler, its loop. usage: python art3_edit.py <Art folder>"""
import sys, os
A = sys.argv[1]
def ed(f, subs):
    p = os.path.join(A, "tools", f); raw = open(p, encoding="utf8", newline="").read(); nl = "\r\n" if "\r\n" in raw else "\n"; s = raw.replace("\r\n", "\n")
    for a, b in subs: assert s.count(a) == 1, (f, s.count(a), a[:70]); s = s.replace(a, b)
    open(p, "w", encoding="utf8", newline=nl).write(s)
ed("tools.py", [("\n\n_up = common.update_manifest", '''

@asset("SM_Planter", "floor centre, long side Y, soil top z=45, plants at y = -60, 0, 60", "box", .35)
def f(m):
    for z in (13.5, 35):
        for s in (-1, 1): wb(m, (44.5 * s, 0, z), (5, 188, 20.6)); wb(m, (0, 94.5 * s, z), (84, 5, 20.6))
    for s in (-1, 1): wb(m, (43.4 * s, 0, 47.4), (9, 190, 3.4)); wb(m, (0, 92.5 * s, 47.4), (77.8, 9, 3.4))
    for sx in (-1, 1):
        for sy in (-1, 1):
            c = np.array([sx, sy, 1.]); mbx(m, c * [39, 97.3, 25], (15, 1.2, 42)); mbx(m, c * [47.3, 90, 25], (1.2, 15, 42)); pb(m, c * [43, 92, 49.8], (10.4, 10, 2.4), ORANGE); pb(m, c * [42.4, 91.6, 1.2], (11, 11, 2.4), CHAR)
            for z in (10, 40): bolt(m, c * [38, 97.8, z], (0, sy, 0), 1.8); bolt(m, c * [47.8, 88, z], (sx, 0, 0), 1.8)
    for s in (-1, 1):
        pb(m, (47.4 * s, 0, 24.5), (1.2, 10, 41.5), TEAL)
        for z in (8, 41): bolt(m, (47.9 * s, 0, z), (s, 0, 0), 1.7)
    pb(m, (-47.6, -44, 35), (.9, 30, 12), CREAM); text(m, "BED", (-48.0, -44, 35), 6, tf((0, 1, 0)), P, NAVY, .25)
    nx, ny = 11, 27; xs, ys = np.linspace(-41.5, 41.5, nx), np.linspace(-91.5, 91.5, ny); V = []; r = np.random.default_rng(4)
    for y in ys:
        for x in xs:
            k = min(1, (41.5 - abs(x)) / 11); d = min(abs(y - q) for q in (-60, 0, 60)); near = math.exp(-(x * x + d * d) / 160)
            V.append([x, y, 43 + 2 * math.exp(-(x / 20) ** 2) + (1 - near) * (r.normal(0, .5) + .5 * math.sin(y / 7)) * k - 1.5 * (1 - k)])
    F = [[j * nx + i, (j + 1) * nx + i, (j + 1) * nx + i + 1, j * nx + i + 1] for j in range(ny - 1) for i in range(nx - 1)]
    m.add(V, F, "M_Soil", [[(V[i][0] / 80, V[i][1] / 80) for i in f] for f in F], True)


@asset("SM_Sprinkler_Base", "floor centre, the head turns at z=92, pipe sockets at z=7 on all four sides", "box", .3)
def f(m):
    lathe(m, [(0, 0), (17, 0), (17, 1.2), (15.5, 2.2), (7, 2.6), (6, 3)], P, 24, uv=("cell", TEAL))
    for k in range(4): a = math.radians(90 * k + 45); bolt(m, (13 * math.cos(a), 13 * math.sin(a), 2.2), (0, 0, 1), 1.5, 1)
    lathe(m, [(6, 2), (8.4, 3), (8.4, 21), (6.5, 23), (3.2, 24)], P, 20, uv=("cell", ORANGE))
    for d in ((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0)):
        d = np.array(d, float); z = np.array([0, 0, 7.]); mt(m, [z + d * 7, z + d * 13], 3.1, 14); pt(m, [z + d * 11.4, z + d * 14], 4.3, CHAR, 14)
    mt(m, [(0, 0, 23), (0, 0, 86)], 2.3, 14)
    for z in (44, 66): pt(m, [(0, 0, z), (0, 0, z + 2.6)], 3.1, ORANGE, 14)
    lathe(m, [(2.4, 84), (4.6, 85), (4.6, 89.4), (2.4, 90.4), (0, 90.4)], P, 18, uv=("cell", CHAR))


@asset("SM_Sprinkler_Head", "pivot on the turning axis, three nozzles, the first along +X", "none", .3)
def f(m):
    lathe(m, [(0, -2), (3.6, -1.8), (4.2, 0), (3.6, 2.6), (1.6, 4), (0, 4.2)], P, 20, uv=("cell", TEAL))
    for k in range(3):
        a = math.radians(120 * k); d = np.array([math.cos(a), math.sin(a), 0]); u = np.array([0, 0, 1.])
        pt(m, [d * 3, d * 8 + u * .3, d * 11.5 + u * 1.4], [1.5, 1.35, 1.2], YELLOW, 12); pt(m, [d * 11 + u * 1.2, d * 13.6 + u * 2.6], [1.9, 2.1], CHAR, 12)


_up = common.update_manifest''')])
ed("sounds.py", [('save("S_Mirror_Grab"', '''L = 1.6; n = int(SR * L); x = np.fft.rfft(R.standard_normal(n)); f = np.fft.rfftfreq(n, 1 / SR); t = T(L)   # whole periods only, so it loops without a seam
x = np.fft.irfft(x / (1 + (900 / np.maximum(f, 1)) ** 4) / (1 + (f / 5200) ** 4), n); x *= .72 + .28 * np.sin(2 * np.pi * t * 3 / L) ** 2
save("S_Sprinkler_Loop", x, .3, True)
save("S_Mirror_Grab"'''), ("def save(name, y, peak):\n    k = int(SR * .02); y[-k:] *= np.linspace(1, 0, k); y =", "def save(name, y, peak, loop=False):\n    if not loop: k = int(SR * .02); y[-k:] *= np.linspace(1, 0, k)\n    y =")])
ed("materials_tools.py", [('        wave.set_editor_property("attenuation_settings", near)', '        wave.set_editor_property("looping", name.endswith("_Loop"))\n        wave.set_editor_property("attenuation_settings", near)')])
