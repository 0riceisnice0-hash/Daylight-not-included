"""CAVE's rock and ground surfaces for the Hollow (Beta 3). tools/materials_light.py (CRAFT) imports these two HLSL bodies and wires them
into M_Hollow_Rock and M_Hollow_Floor; the pins (inputs and outputs) are the ones materials_light.py already makes. CAVE edits this file.

Test-compile without Unreal:  python tools/cave_surfaces.py   (uses the Windows SDK's fxc.exe; prints OK or the errors)

User brief (19 Dec): broad changes in colour and moisture first, detail when you get close, no tiny texture repeating across half the cave,
wet rock reads different from dry; soil has clumps and tread marks. Stylised, handmade, but built. Palette: cool blue-grey stone with
warm ochre bands; warm brown trodden earth; lamplight and the beam bring the warmth.
"""

# Helpers live in a struct: Unreal pastes a custom node's body into a function, and a struct with methods is the way to have functions there.
_NOISE = r"""
struct DNICave
{
    float H1(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
    float2 H2(float2 p) { return frac(sin(float2(dot(p, float2(127.1, 311.7)), dot(p, float2(269.5, 183.3)))) * 43758.5453); }
    float H3(float3 p) { return frac(sin(dot(p, float3(127.1, 311.7, 74.7))) * 43758.5453); }
    float VN(float2 p)
    {
        float2 i = floor(p); float2 f = frac(p); f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(H1(i), H1(i + float2(1, 0)), f.x), lerp(H1(i + float2(0, 1)), H1(i + float2(1, 1)), f.x), f.y);
    }
    float VN3(float3 p)
    {
        float3 i = floor(p); float3 f = frac(p); f = f * f * (3.0 - 2.0 * f);
        float a = lerp(lerp(H3(i), H3(i + float3(1, 0, 0)), f.x), lerp(H3(i + float3(0, 1, 0)), H3(i + float3(1, 1, 0)), f.x), f.y);
        float b = lerp(lerp(H3(i + float3(0, 0, 1)), H3(i + float3(1, 0, 1)), f.x), lerp(H3(i + float3(0, 1, 1)), H3(i + float3(1, 1, 1)), f.x), f.y);
        return lerp(a, b, f.z);
    }
    float FBM(float2 p)
    {
        float s = 0.0; float a = 0.5;
        for (int k = 0; k < 4; ++k) { s += a * VN(p); p = float2(p.x * 0.8 - p.y * 0.6, p.x * 0.6 + p.y * 0.8) * 2.03 + 17.0; a *= 0.5; }
        return s / 0.9375;
    }
    float FBM3(float3 p)
    {
        float s = 0.0; float a = 0.5;
        for (int k = 0; k < 3; ++k) { s += a * VN3(p); p = float3(p.x * 0.8 - p.y * 0.6, p.x * 0.6 + p.y * 0.8, p.z) * 2.03 + 11.0; a *= 0.5; }
        return s / 0.875;
    }
    // Cells: x distance to the nearest centre, y distance to the cell's edge (F2 - F1), z a hash for the cell.
    float3 Vor(float2 p)
    {
        float2 i = floor(p); float2 f = frac(p);
        float d1 = 8.0; float d2 = 8.0; float id = 0.0;
        for (int y = -1; y <= 1; ++y)
        {
            for (int x = -1; x <= 1; ++x)
            {
                float2 g = float2(x, y);
                float2 r = g + H2(i + g) * 0.85 + 0.075 - f;
                float d = dot(r, r);
                if (d < d1) { d2 = d1; d1 = d; id = H1(i + g + 3.7); }
                else if (d < d2) { d2 = d; }
            }
        }
        return float3(sqrt(d1), sqrt(d2) - sqrt(d1), id);
    }
    // Trodden earth height in cm: clods where the ground is loose, a soft roll everywhere.
    float Ground(float2 p, float Loose)
    {
        float3 c = Vor(p / 34.0);
        float Clod = smoothstep(0.0, 0.42, c.y) * (0.55 + 0.45 * c.z);
        return Loose * 2.6 * Clod + 1.1 * VN(p / 9.0) + 0.6 * VN(p / 3.1);
    }
};
DNICave K;
"""

# The buildable floor and the rubble margin. Inputs: WorldPos, Normal, DirtZ, Paint, GridOn, GridRadius, GridCentre, HomeMin, HomeMax,
# SunspotCentre, SunspotRadii. Outputs: return (base colour), Roughness, Occlusion, Emissive, WorldNormal.
HOLLOW_FLOOR_HLSL = _NOISE + r"""
float2 P = WorldPos.xy;
float3 N = normalize(Normal);
// How big one pixel is on the ground: small detail fades before it can shimmer.
float Px = max(length(ddx(P)), length(ddy(P)));
float Near = 1.0 - smoothstep(1.2, 5.0, Px);
float Mid = 1.0 - smoothstep(4.0, 16.0, Px);

// ---- broad first: dry dusty ground, dark damp earth and patches of bare grey stone drift over 10 to 40 metres.
float2 Wp = P + 260.0 * (float2(K.VN(P / 1900.0), K.VN(P / 1900.0 + 7.3)) - 0.5);
float Macro = K.FBM(Wp / 2600.0);
float Moist = smoothstep(0.35, 0.75, K.FBM(Wp / 1500.0 + 3.1));
float Stony = smoothstep(0.58, 0.78, K.FBM(Wp / 900.0 + 9.4));
float3 Dry = float3(0.300, 0.222, 0.150);
float3 Dark = float3(0.150, 0.104, 0.072);
float3 Grey = float3(0.205, 0.198, 0.190);
float3 C = lerp(Dry, Dark, saturate(Macro * 1.6 - 0.35));
C = lerp(C, C * float3(0.80, 0.86, 0.90), Moist * 0.6);
C = lerp(C, Grey * (0.85 + 0.3 * Macro), Stony * 0.65);

// ---- paths people walk: ramp foot to the hut door, to the chute and the spring, out to the farm. Packed, paler, boot prints.
float2 Ends[8] = { float2(1200, 1780), float2(2500, 1750), float2(2200, 1750), float2(2250, 1250), float2(2200, 1750), float2(2420, 2250), float2(1200, 1780), float2(-1400, 1000) };
float Path = 1e5;
float Print = 0.0;
for (int I = 0; I < 8; I += 2)
{
    float2 Along = Ends[I + 1] - Ends[I];
    float2 From = P - Ends[I];
    float L = length(Along);
    float2 Dir = Along / L;
    float S = clamp(dot(From, Dir), 0.0, L);
    float2 Side = float2(-Dir.y, Dir.x);
    float Lat = dot(From, Side) + 18.0 * (K.VN(float2(S / 240.0, I)) - 0.5);
    float D = length(From - Dir * S);
    Path = min(Path, D + 30.0 * (K.VN(P / 300.0) - 0.5));
    // Boot prints: left, right, left, 34 cm apart, a little jitter; not every step leaves a clear print.
    float Step = floor(S / 34.0);
    float Foot = fmod(Step, 2.0) * 2.0 - 1.0;
    float Keep = step(0.35, K.H1(float2(Step, I)));
    float2 Loc = float2(S - (Step + 0.5) * 34.0, Lat - Foot * 11.0 - 6.0 * (K.H1(float2(Step, I + 9)) - 0.5));
    float Toe = 1.0 - smoothstep(0.75, 1.0, length(Loc / float2(13.0, 5.0)));
    Print = max(Print, Toe * Keep * step(D, 55.0));
}
float Worn = 1.0 - smoothstep(55.0, 170.0, Path);
float Loose = saturate(1.0 - Worn * 1.3) * (1.0 - Stony * 0.7) * smoothstep(0.25, 0.6, K.FBM(P / 700.0 + 5.0) + 0.2);
C = lerp(C, C * float3(1.16, 1.10, 1.02) + 0.012, Worn * 0.75);

// ---- close up: clods and crumbs where the ground is loose, a rolling crust where it is packed.
float Hc = K.Ground(P, Loose);
float Hx = K.Ground(P + float2(2.0, 0.0), Loose);
float Hy = K.Ground(P + float2(0.0, 2.0), Loose);
float3 Vc = K.Vor(P / 34.0);
float Crevice = (1.0 - smoothstep(0.02, 0.14, Vc.y)) * Loose;
C *= lerp(1.0, 0.62, Crevice * Near);
C *= 0.88 + 0.24 * saturate(Hc / 3.5) * Mid;
// Cracks in the dry packed crust (wide cells, wobbly edges).
float2 Wc = P / 160.0 + 0.6 * (float2(K.VN(P / 55.0), K.VN(P / 55.0 + 4.0)) - 0.5);
float3 Cr = K.Vor(Wc);
float Crack = (1.0 - smoothstep(0.012, 0.035, Cr.y)) * (1.0 - Loose) * (1.0 - Moist) * (1.0 - Worn * 0.5) * smoothstep(0.45, 0.7, K.VN(P / 420.0 + 2.0));
C = lerp(C, C * 0.45, Crack * Mid);
// A few stones, grey, more where it is stony.
float3 St = K.Vor(P / 23.0);
float Stone = (1.0 - smoothstep(0.16, 0.26, St.x)) * step(0.86 - 0.25 * Stony, St.z);
C = lerp(C, Grey * (0.75 + 0.6 * K.H1(float2(St.z, 3.0))), Stone * Mid);
// Boot prints: pressed, darker and smoother.
C = lerp(C, C * 0.72, Print * Mid * 0.85);
C *= 0.92 + 0.16 * dot(DirtZ.rgb, float3(0.3, 0.59, 0.11));

// ---- the rubble margin (WORLD's vertex colours): R dark = damp hollow, B = moss, A = bare broken rock.
float Edge = min(min(P.x + 6600.0, 3300.0 - P.x), min(P.y + 3400.0, 2450.0 - P.y));
float RockFace = smoothstep(0.25, 0.7, Paint.a);
float3 RockC = lerp(float3(0.200, 0.210, 0.225), float3(0.125, 0.133, 0.150), K.FBM(P / 220.0 + 1.0)) * (0.85 + 0.3 * K.VN(P / 30.0));
C = lerp(C, RockC, RockFace);
float MarginMoss = smoothstep(0.15, 0.7, Paint.b) * smoothstep(0.2, 0.75, N.z) * (1.0 - RockFace * 0.5);
float3 MossC = lerp(float3(0.055, 0.120, 0.050), float3(0.120, 0.200, 0.070), K.FBM(P / 90.0));
C = lerp(C, MossC, MarginMoss * 0.85);
float Wet = saturate((1.0 - smoothstep(0.35, 0.9, Paint.r)) * (1.0 - MarginMoss) + Moist * 0.55 + (1.0 - smoothstep(0.0, 600.0, Edge)) * 0.35);
C = lerp(C, C * float3(0.62, 0.70, 0.74), Wet * 0.55);
C *= lerp(0.72, 1.0, smoothstep(0.0, 700.0, Edge));

// ---- the Sunspot: bleached stone with a worn ring (an ellipse, the beam lands slanted).
float2 Rel = (P - SunspotCentre.xy) / SunspotRadii.xy;
float R = length(Rel);
float Bleach = 1.0 - smoothstep(0.55, 1.0, R);
float Ring = exp(-pow((R - 1.12) / 0.10, 2.0));
C = lerp(C, float3(0.56, 0.50, 0.39), Bleach * 0.8);
C = lerp(C, C * 0.66, Ring * 0.7);

// ---- grid on demand (BUILDER's overlay) and the red no-build home zone.
float2 Cell = frac(P / 100.0);
float2 ToLine = min(Cell, 1.0 - Cell) * 100.0;
float NearCursor = 1.0 - smoothstep(GridRadius * 0.45, GridRadius, length(P - GridCentre.xy));
float Line = 1.0 - smoothstep(0.6, 1.8, min(ToLine.x, ToLine.y));
Emissive = float3(0.95, 0.88, 0.70) * (GridOn * NearCursor * Line * 0.55);
float2 InHome = step(HomeMin.xy, P) * step(P, HomeMax.xy);
C = lerp(C, float3(0.36, 0.10, 0.08), InHome.x * InHome.y * GridOn * 0.45);

Roughness = lerp(0.92, 0.40, Wet * 0.8);
Roughness = lerp(Roughness, 0.62, Print * Mid * 0.6);
Roughness = lerp(Roughness, 0.78, Bleach);
Roughness = lerp(Roughness, 0.97, MarginMoss);
Occlusion = lerp(0.55, 1.0, Paint.r) * lerp(1.0, 0.7, Crevice * Near);

// Bumps from the ground height (up close only), on top of the mesh normal (the margin is sculpted).
float2 G = float2(Hx - Hc, Hy - Hc) / 2.0 * Mid * (1.0 - RockFace);
WorldNormal = normalize(N + float3(-G.x, -G.y, 0.0) * 0.9 * saturate(N.z));
return saturate(C);
"""

# Hall walls and roof, ramp, tunnel. Inputs: WorldPos, Normal, Paint (vertex RGBA: R AO, G earth, B damp/moss, A worn edge),
# RockX/Y/Z (T_Cavern_M tri-planar, 9 m), NormX/Y/Z (T_Cavern_N), DirtZ (T_Earth_BC, 5.6 m). Outputs: return, Roughness, Occlusion, WorldNormal.
HOLLOW_ROCK_HLSL = _NOISE + r"""
float3 Wp = WorldPos;
float3 N = normalize(Normal);
float3 B = pow(abs(N), 5.0);
B /= B.x + B.y + B.z;
float Px = length(fwidth(Wp));
float Mid = 1.0 - smoothstep(4.0, 18.0, Px);

// ---- broad colour first: cool blue-grey stone, slate in the shade, warm ochre bands that come and go. Fields span 10 to 40 m.
float Tone = dot(B, float3(RockX.g, RockY.g, RockZ.g)) * 2.0 - 1.0;
float Wob = K.FBM3(Wp / 1800.0) - 0.5;
float H = Wp.z + 520.0 * Wob + Wp.x * 0.025 + Tone * 14.0;
float3 Stone = float3(0.215, 0.225, 0.240);
float3 Slate = float3(0.115, 0.125, 0.142);
float3 Ochre = float3(0.330, 0.245, 0.160);
float3 Umber = float3(0.185, 0.140, 0.105);
float Broad = K.FBM3(Wp / 2600.0 + 1.7);
float3 C = lerp(Stone, Slate, smoothstep(0.35, 0.75, Broad));
float Band = sin(H * 0.0105) * 0.6 + sin(H * 0.0043 + 1.3) * 0.4;
float Warm = smoothstep(0.35, 0.85, Band) * smoothstep(0.35, 0.65, K.FBM3(Wp / 2200.0 + 4.0));
C = lerp(C, lerp(Umber, Ochre, saturate(Band)), Warm * 0.75);
// Thin pale seams in some strata, broken up.
float Seam = 1.0 - smoothstep(0.0, 0.05, abs(frac(H / 430.0) - 0.5) - 0.44);
C = lerp(C, float3(0.40, 0.38, 0.35), Seam * smoothstep(0.55, 0.8, K.FBM3(Wp / 600.0 + 2.0)) * 0.6 * Mid);
// The rock texture's own light and dark, kept modest: no small pattern shouting across the cave.
float Tex = dot(B, float3(RockX.r, RockY.r, RockZ.r));
C *= 0.80 + 0.40 * lerp(0.5, Tex, Mid);

// ---- moisture: seeps that run down the walls in vertical streaks, damp near the floor and where WORLD painted it (Paint.b).
float Streak = K.FBM3(float3(Wp.x / 260.0, Wp.y / 260.0, Wp.z / 2200.0) + 6.0);
float Seep = smoothstep(0.55, 0.78, Streak) * (1.0 - smoothstep(0.6, 0.95, abs(N.z)));
float Low = 1.0 - smoothstep(60.0, 700.0, Wp.z);
float Damp = saturate(Paint.b * 1.1 + Seep * 0.9 + Low * 0.25);
// Moss only where damp AND facing up a little (ledges, the wall foot, tops of rocks).
float Patch = K.FBM3(Wp / 280.0 + 3.0);
float Moss = smoothstep(0.45, 0.75, Paint.b * 0.9 + Patch * 0.45 + Low * 0.2) * smoothstep(0.05, 0.6, N.z);
C = lerp(C, lerp(float3(0.050, 0.110, 0.045), float3(0.115, 0.195, 0.070), Patch), Moss * 0.85);
// Calcite crust: pale where water dries on down-facing rock.
float Crust = smoothstep(0.5, 0.9, K.FBM3(Wp / 350.0 + 8.0)) * smoothstep(0.2, 0.8, -N.z) * (1.0 - Damp * 0.5);
C = lerp(C, float3(0.50, 0.48, 0.44), Crust * 0.45);

// ---- floors in the rock mesh (ramp, tunnel floor): trodden earth where WORLD painted earth (G), stone elsewhere.
float3 Earth = lerp(dot(DirtZ.rgb, float3(0.3, 0.59, 0.11)).xxx, DirtZ.rgb, 0.5) * float3(0.95, 0.82, 0.68) * 0.85;
Earth *= 0.85 + 0.3 * K.FBM(Wp.xy / 140.0);
float Ground = smoothstep(0.35, 0.65, Paint.g + Tone * 0.15) * smoothstep(0.55, 0.85, N.z);
C = lerp(C, Earth, Ground);
C *= 1.0 + 0.35 * smoothstep(0.3, 0.9, Paint.a) * (1.0 - Moss);

// Baked occlusion from WORLD's sculpt (Paint.r): deep bays and the wall foot go dark.
C *= lerp(0.40, 1.0, Paint.r);
// Wet rock: darker, a touch richer, glossy. Dry rock: matte and a little paler.
float Wet = Damp * (1.0 - Moss * 0.7) * (1.0 - Ground * 0.6);
C = lerp(C * 1.06, C * C * 1.9 + C * 0.18, Wet);
Roughness = lerp(0.90 - Tone * 0.04, 0.22, Wet);
Roughness = lerp(Roughness, 0.96, Moss);
Roughness = lerp(Roughness, 0.93, Ground);
Occlusion = Paint.r;

// ---- normals: the 9 m tri-planar rock normal for big forms, plus a procedural chip bump up close.
float3 TX = NormX * 2.0 - 1.0;
float3 TY = NormY * 2.0 - 1.0;
float3 TZ = NormZ * 2.0 - 1.0;
float Bump = lerp(0.24, 0.10, max(Ground, Wet * 0.5));
TX.xy *= Bump; TY.xy *= Bump; TZ.xy *= Bump;
TX = float3(TX.xy + N.yz, abs(TX.z) * N.x);
TY = float3(TY.xy + N.xz, abs(TY.z) * N.y);
TZ = float3(TZ.xy + N.xy, abs(TZ.z) * N.z);
float3 Nr = normalize(TX.zxy * B.x + TY.xzy * B.y + TZ.xyz * B.z);
float h0 = K.FBM3(Wp / 45.0);
float hx = K.FBM3((Wp + float3(3, 0, 0)) / 45.0);
float hy = K.FBM3((Wp + float3(0, 3, 0)) / 45.0);
float hz = K.FBM3((Wp + float3(0, 0, 3)) / 45.0);
float3 Gr = float3(hx - h0, hy - h0, hz - h0) / 3.0;
Gr -= N * dot(Gr, N);
WorldNormal = normalize(Nr - Gr * 26.0 * Mid * (1.0 - Ground * 0.6));
return saturate(C);
"""


def _test():
    """Compiles both bodies with fxc the way Unreal pastes them (a function whose arguments are the pins)."""
    import os, subprocess, tempfile, glob
    fxc = sorted(glob.glob(r"C:\Program Files (x86)\Windows Kits\10\bin\*\x64\fxc.exe"))
    if not fxc:
        print("no fxc.exe: skipped"); return True
    rock = ("float3 CustomRock(float3 WorldPos, float3 Normal, float4 Paint, float3 RockX, float3 RockY, float3 RockZ, float3 NormX, float3 NormY,"
            " float3 NormZ, float3 DirtZ, inout float Roughness, inout float Occlusion, inout float3 WorldNormal)\n{\n" + HOLLOW_ROCK_HLSL + "\n}\n")
    floor = ("float3 CustomFloor(float3 WorldPos, float3 Normal, float3 DirtZ, float4 Paint, float GridOn, float GridRadius, float3 GridCentre,"
             " float3 HomeMin, float3 HomeMax, float3 SunspotCentre, float3 SunspotRadii, inout float Roughness, inout float Occlusion,"
             " inout float3 Emissive, inout float3 WorldNormal)\n{\n" + HOLLOW_FLOOR_HLSL + "\n}\n")
    main = ("float4 main(float3 P : TEXCOORD0, float3 N : TEXCOORD1, float4 C : COLOR0) : SV_Target\n{\n float r = 0, o = 0; float3 e = 0, w = 0;\n"
            " float3 a = CustomRock(P, N, C, C.rgb, C.gbr, C.brg, N, N, N, C.rgb, r, o, w);\n"
            " float3 b = CustomFloor(P, N, C.rgb, C, 1, 900, P, P, P, P, float3(90, 45, 1), r, o, e, w);\n return float4(a + b + e + w, r + o);\n}\n")
    f = tempfile.NamedTemporaryFile("w", suffix=".hlsl", delete=False); f.write(rock + floor + main); f.close()
    r = subprocess.run([fxc[-1], "/nologo", "/T", "ps_5_0", "/E", "main", "/Fo", os.devnull, f.name], capture_output=True, text=True)
    os.unlink(f.name)
    msg = (r.stdout + r.stderr).strip()
    print("rock+floor", "OK" if r.returncode == 0 else "FAILED", ("\n" + msg[:3000]) if msg else "")
    return r.returncode == 0


if __name__ == "__main__":
    raise SystemExit(0 if _test() else 1)
