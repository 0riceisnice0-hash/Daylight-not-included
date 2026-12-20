"""CAVE v5 (20 Dec 2026 evening): the cave's rock and ground built from REAL scanned material (Poly Haven, CC0; sources in
Art/sourced/polyhaven/<id>/SOURCE.json). Two custom-node bodies used by Art/cave3/scan_assets.py:

  SCAN_ROCK_HLSL   walls, roof, ramp, tunnel AND the scanned rock models (Prop = 1: the model's own normal + cavities on top of the
                   same world-space rock, so a scanned cliff sunk into the shell reads as the same stone).
  SCAN_FLOOR_HLSL  the buildable floor + rubble margin. Keeps the gameplay overlays of the old floor (build grid, no-build home zone,
                   Sunspot) and the boot-print paths; the procedural crazy-paving cracks and Voronoi clods are gone.

Texture inputs are Texture2D objects: Unreal passes <Name> and <Name>Sampler. Test-compile without Unreal: python Art/cave3/scan_hlsl.py
"""
import os, sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "tools"))
from cave_surfaces import _NOISE  # noqa: E402  (value noise / fbm / voronoi helpers in struct K)

_TRI = r"""
// tri-planar helpers (macros: a custom node body is pasted into one function)
#define TRI3(T, S, P, Sc, Bw) (Texture2DSample(T, S, (P).yz * (Sc)).rgb * (Bw).x + Texture2DSample(T, S, (P).xz * (Sc) + 0.31).rgb * (Bw).y + Texture2DSample(T, S, (P).xy * (Sc) + 0.67).rgb * (Bw).z)
"""

SCAN_ROCK_HLSL = _NOISE + _TRI + r"""
float3 Wp = WorldPos;
float3 N0 = normalize(Normal);
float3 N = normalize(lerp(N0, normalize(PropN), Prop));
float3 B = pow(abs(N), 4.0); B /= (B.x + B.y + B.z);
float Px = length(fwidth(Wp));
float Near = 1.0 - smoothstep(2.0, 9.0, Px);

// ---- scanned stone, two scales and a second scan (layered cliff) drifting in over 20-40 m: nothing visibly repeats.
float3 W2 = Wp + 300.0 * (float3(K.VN3(Wp / 1700.0), K.VN3(Wp / 1700.0 + 5.1), K.VN3(Wp / 1700.0 + 9.7)) - 0.5);
float3 A1 = TRI3(RockD, RockDSampler, W2, 1.0 / 420.0, B);
float3 A2 = TRI3(RockD, RockDSampler, W2.yzx, 1.0 / 1450.0, B);
float3 L1 = TRI3(LayerD, LayerDSampler, W2, 1.0 / 760.0, B);
float Mix = smoothstep(0.42, 0.62, K.FBM3(Wp / 2400.0 + 2.3));
float3 Scan = lerp(A1, L1, Mix * 0.75);
float Lum = dot(Scan, float3(0.3, 0.59, 0.11));
float LumM = dot(A2, float3(0.3, 0.59, 0.11));
Lum *= 0.70 + 0.60 * LumM;                                     // macro light and dark from the big sample

// ---- palette: cool blue-grey stone; warm ochre only in bands where the scan's own colour is allowed through.
float Wob = K.FBM3(Wp / 1800.0) - 0.5;
float H = Wp.z + 520.0 * Wob + Wp.x * 0.03;
float Band = sin(H * 0.0105) * 0.6 + sin(H * 0.0041 + 1.3) * 0.4;
float Warm = smoothstep(0.45, 0.9, Band) * smoothstep(0.4, 0.7, K.FBM3(Wp / 2200.0 + 4.0));
float3 Cool = Lum * float3(0.80, 0.90, 1.04);
float3 Own = Scan * float3(0.95, 0.88, 0.80);
float3 C = lerp(Cool, Own, 0.18 + Warm * 0.55) * Bright;
float Broad = K.FBM3(Wp / 3000.0 + 1.7);
C *= lerp(1.10, 0.72, smoothstep(0.3, 0.75, Broad));           // whole walls lighter or darker

// a scanned model keeps its own cavities (darker cracks) on top of the shared stone
float PropLum = dot(PropD, float3(0.3, 0.59, 0.11));
C *= lerp(1.0, saturate(0.45 + 1.4 * PropLum), Prop * 0.85);

// ---- moisture: seeps in vertical streaks, damp near the floor, WORLD's painted damp (Paint.b). Wet = darker, glossy.
float Streak = K.FBM3(float3(Wp.x / 240.0, Wp.y / 240.0, Wp.z / 2400.0) + 6.0);
float Seep = smoothstep(0.56, 0.76, Streak) * (1.0 - smoothstep(0.65, 0.95, abs(N.z)));
float Low = 1.0 - smoothstep(30.0, 260.0, Wp.z - FloorZ);
// the spring: water runs down the rock face behind the pool (2450, 2440), a wet tongue widening to the floor
float SpringD = length((Wp.xy - float2(2450.0, 2440.0)) / float2(1.0 + Wp.z / 400.0, 1.0));
float SpringWet = (1.0 - smoothstep(50.0, 190.0, SpringD + 60.0 * (K.FBM3(Wp / 60.0) - 0.5))) * (1.0 - smoothstep(60.0, 360.0, Wp.z));
float Wet = saturate(Paint.b * 0.9 * (1.0 - Prop) + Seep * 0.95 + Low * 0.55 + SpringWet * 1.5);
// calcite: pale crust on down-facing rock where water dried
float Crust = smoothstep(0.55, 0.9, K.FBM3(Wp / 380.0 + 8.0)) * smoothstep(0.25, 0.8, -N.z) * (1.0 - Wet);
C = lerp(C, float3(0.42, 0.42, 0.40) * Bright, Crust * 0.35);

// ---- floors inside the rock meshes (ramp and tunnel): scanned trail ground where WORLD painted earth.
float GroundMask = smoothstep(0.35, 0.65, Paint.g) * smoothstep(0.6, 0.85, N.z) * (1.0 - Prop);
float2 Gp = Wp.xy + 120.0 * (float2(K.VN(Wp.xy / 600.0), K.VN(Wp.xy / 600.0 + 3.3)) - 0.5);
float3 Gd = lerp(Texture2DSample(TrailD, TrailDSampler, Gp / 240.0).rgb, Texture2DSample(TrailD, TrailDSampler, Gp.yx / 390.0 + 0.5).rgb, smoothstep(0.35, 0.65, K.FBM(Wp.xy / 800.0)));
float3 Earth = Gd * float3(0.78, 0.76, 0.74) * (0.85 + 0.3 * K.FBM(Wp.xy / 1400.0));
C = lerp(C, Earth, GroundMask);

// baked occlusion from WORLD's sculpt (Paint.r) and the scan's own AO
float3 Arm1 = TRI3(RockA, RockASampler, W2, 1.0 / 420.0, B);
C *= lerp(lerp(0.45, 1.0, Paint.r), 1.0, Prop * 0.7) * lerp(1.0, Arm1.r, 0.6);
Wet *= (1.0 - GroundMask * 0.5);
C = lerp(C, C * C * 1.6 + C * 0.25, Wet * 0.85);
Roughness = lerp(saturate(Arm1.g * 0.35 + 0.6), 0.18, Wet);
Roughness = lerp(Roughness, 0.92, GroundMask);
Occlusion = lerp(Paint.r, 1.0, Prop) * lerp(1.0, Arm1.r, 0.5);

// ---- normals: scanned stone normal tri-planar (whiteout), detail scale up close, on top of the mesh (or the model's own) normal.
float3 TX = Texture2DSample(RockN, RockNSampler, W2.yz / 420.0).rgb * 2.0 - 1.0;
float3 TY = Texture2DSample(RockN, RockNSampler, W2.xz / 420.0 + 0.31).rgb * 2.0 - 1.0;
float3 TZ = Texture2DSample(RockN, RockNSampler, W2.xy / 420.0 + 0.67).rgb * 2.0 - 1.0;
float3 DX = Texture2DSample(RockN, RockNSampler, Wp.yz / 95.0).rgb * 2.0 - 1.0;
float3 DY = Texture2DSample(RockN, RockNSampler, Wp.xz / 95.0).rgb * 2.0 - 1.0;
float3 DZ = Texture2DSample(RockN, RockNSampler, Wp.xy / 95.0).rgb * 2.0 - 1.0;
float S = lerp(1.0, 0.45, Prop) * (1.0 - GroundMask * 0.6);
TX.xy = TX.xy * S + DX.xy * 0.5 * Near; TY.xy = TY.xy * S + DY.xy * 0.5 * Near; TZ.xy = TZ.xy * S + DZ.xy * 0.5 * Near;
TX = float3(TX.xy + N.yz, abs(TX.z) * N.x);
TY = float3(TY.xy + N.xz, abs(TY.z) * N.y);
TZ = float3(TZ.xy + N.xy, abs(TZ.z) * N.z);
float3 Nr = normalize(TX.zxy * B.x + TY.xzy * B.y + TZ.xyz * B.z);
float3 Ng = Texture2DSample(TrailN, TrailNSampler, Gp / 240.0).rgb * 2.0 - 1.0;
float3 Nground = normalize(N + float3(Ng.x, -Ng.y, 0.0) * 0.8);
WorldNormal = normalize(lerp(Nr, Nground, GroundMask));
return saturate(C);
"""

# Inputs as the old floor (WorldPos, Normal, Paint, GridOn, GridRadius, GridCentre, HomeMin, HomeMax, SunspotCentre, SunspotRadii) plus
# scanned GroundD/N/A (rock_ground), TrailD/N (rocky_trail), RockD (rock_face_03). Outputs: return, Roughness, Occlusion, Emissive, WorldNormal.
SCAN_FLOOR_HLSL = _NOISE + r"""
float2 P = WorldPos.xy;
float3 N = normalize(Normal);
float Px = max(length(ddx(P)), length(ddy(P)));
float Mid = 1.0 - smoothstep(4.0, 16.0, Px);

// ---- scanned ground, two scales at different angles, blended by a slow noise: the 2.6 m sample never lines up with itself.
float2 Wq = P + 160.0 * (float2(K.VN(P / 700.0), K.VN(P / 700.0 + 7.3)) - 0.5);
float2 Ua = Wq / 260.0;
float2 Ub = float2(Wq.x * 0.8 - Wq.y * 0.6, Wq.x * 0.6 + Wq.y * 0.8) / 370.0 + 0.41;
float Mx = smoothstep(0.35, 0.65, K.FBM(P / 900.0 + 1.3));
float3 G = lerp(Texture2DSample(GroundD, GroundDSampler, Ua).rgb, Texture2DSample(GroundD, GroundDSampler, Ub).rgb, Mx);
float3 GA = lerp(Texture2DSample(GroundA, GroundASampler, Ua).rgb, Texture2DSample(GroundA, GroundASampler, Ub).rgb, Mx);
float3 GN = lerp(Texture2DSample(GroundN, GroundNSampler, Ua).rgb, Texture2DSample(GroundN, GroundNSampler, Ub).rgb, Mx) * 2.0 - 1.0;

// ---- broad first: damp dark earth, paler dry dust, a cool grey cast; fields 10-40 m.
float2 Wp = P + 260.0 * (float2(K.VN(P / 1900.0), K.VN(P / 1900.0 + 7.3)) - 0.5);
float Macro = K.FBM(Wp / 2600.0);
float Moist = smoothstep(0.38, 0.75, K.FBM(Wp / 1500.0 + 3.1));
float3 C = G * float3(0.82, 0.80, 0.80) * (0.78 + 0.45 * Macro);
C = lerp(C, C * float3(0.95, 0.85, 0.74), smoothstep(0.5, 0.8, K.FBM(Wp / 1100.0 + 6.0)) * 0.6);   // warmer earthy drifts

// ---- paths people walk: ramp foot to the hut door, to the chute and the spring, out to the farm. Packed trail ground, boot prints.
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
    Path = min(Path, D + 40.0 * (K.VN(P / 300.0) - 0.5));
    float Step = floor(S / 34.0);
    float Foot = fmod(Step, 2.0) * 2.0 - 1.0;
    float Keep = step(0.35, K.H1(float2(Step, I)));
    float2 Loc = float2(S - (Step + 0.5) * 34.0, Lat - Foot * 11.0 - 6.0 * (K.H1(float2(Step, I + 9)) - 0.5));
    float Toe = 1.0 - smoothstep(0.75, 1.0, length(Loc / float2(13.0, 5.0)));
    Print = max(Print, Toe * Keep * step(D, 55.0));
}
float Worn = 1.0 - smoothstep(50.0, 190.0, Path + 40.0 * (K.FBM(P / 120.0) - 0.5));
float3 T = Texture2DSample(TrailD, TrailDSampler, Wq / 220.0).rgb;
float3 TN = Texture2DSample(TrailN, TrailNSampler, Wq / 220.0).rgb * 2.0 - 1.0;
C = lerp(C, T * float3(0.80, 0.77, 0.73) * (0.85 + 0.3 * Macro), Worn * 0.85);
C = lerp(C, C * 0.72, Print * Mid * 0.8);

// ---- the rubble margin (WORLD's vertex colours): R dark = damp hollow, A = bare broken rock -> scanned stone.
float Edge = min(min(P.x + 6600.0, 3300.0 - P.x), min(P.y + 3400.0, 2450.0 - P.y));
float RockFace = smoothstep(0.25, 0.7, Paint.a);
float3 Rk = Texture2DSample(RockD, RockDSampler, Wq / 420.0).rgb;
float3 RockC = dot(Rk, float3(0.3, 0.59, 0.11)) * float3(0.80, 0.90, 1.04) * 0.85;
C = lerp(C, RockC, RockFace);
float Wet = saturate((1.0 - smoothstep(0.35, 0.9, Paint.r)) + Moist * 0.45 + (1.0 - smoothstep(0.0, 600.0, Edge)) * 0.35);
Wet *= 1.0 - Worn * 0.6;
C = lerp(C, C * C * 1.5 + C * 0.3, Wet * 0.7);
C *= lerp(0.72, 1.0, smoothstep(0.0, 700.0, Edge));

// ---- puddles: water that has collected in the low spots WORLD painted as damp hollows (Paint.r dark) and at the foot of the
// margin where the sculpt meets the flat floor; one sure pool in the style-gate slice's dip by the ramp foot (x ~570, y ~1610).
float Lowz = 1.0 - smoothstep(0.5, 6.0, WorldPos.z);
float Hollow = (1.0 - smoothstep(0.25, 0.6, Paint.r)) + (1.0 - smoothstep(250.0, 700.0, Edge)) * 0.6;
float Shape = K.FBM(P / 260.0 + 11.0) + 0.25 * K.VN(P / 40.0);
float SliceDip = 1.0 - smoothstep(60.0, 170.0, length((P - float2(570.0, 1615.0)) / float2(1.3, 0.8)));
float SpringDip = 1.0 - smoothstep(70.0, 125.0, length((P - float2(2450.0, 2300.0)) / float2(1.15, 0.85)) + 25.0 * (K.VN(P / 35.0) - 0.5));
SliceDip = max(SliceDip, SpringDip);
float PoolF = saturate(Hollow * Lowz) * smoothstep(0.62, 0.66, Shape) + SliceDip * Lowz * smoothstep(0.2, 0.5, Shape + 0.2) + SpringDip;
float Rim = saturate(saturate(Hollow * Lowz) * smoothstep(0.52, 0.62, Shape) + SliceDip * 0.6) * (1.0 - saturate(PoolF));
float Pool = saturate(PoolF) * (1.0 - Worn);
C = lerp(C, C * 0.62, Rim * 0.8);
C = lerp(C, C * 0.30 + float3(0.004, 0.006, 0.009), Pool);

// ---- the Sunspot: bleached stone with a worn ring (an ellipse, the beam lands slanted).
float2 Rel = (P - SunspotCentre.xy) / SunspotRadii.xy;
float R = length(Rel);
float Bleach = 1.0 - smoothstep(0.55, 1.0, R);
float Ring = exp(-pow((R - 1.12) / 0.10, 2.0));
C = lerp(C, C * 1.5 + float3(0.10, 0.09, 0.07), Bleach * 0.7);
C = lerp(C, C * 0.66, Ring * 0.6);

// ---- grid on demand (BUILDER's overlay) and the red no-build home zone.
float2 Cell = frac(P / 100.0);
float2 ToLine = min(Cell, 1.0 - Cell) * 100.0;
float NearCursor = 1.0 - smoothstep(GridRadius * 0.45, GridRadius, length(P - GridCentre.xy));
float Line = 1.0 - smoothstep(0.6, 1.8, min(ToLine.x, ToLine.y));
Emissive = float3(0.95, 0.88, 0.70) * (GridOn * NearCursor * Line * 0.55);
float2 InHome = step(HomeMin.xy, P) * step(P, HomeMax.xy);
C = lerp(C, float3(0.36, 0.10, 0.08), InHome.x * InHome.y * GridOn * 0.45);

Roughness = lerp(saturate(GA.g * 0.5 + 0.5), 0.30, Wet * 0.8);
Roughness = lerp(Roughness, 0.70, Print * Mid * 0.6);
Roughness = lerp(Roughness, 0.80, Bleach);
Roughness = lerp(Roughness, 0.45, Rim * 0.7);
Roughness = lerp(Roughness, 0.03, Pool);
Occlusion = lerp(0.55, 1.0, Paint.r) * lerp(1.0, GA.r, 0.7);

float3 Nt = lerp(GN, TN, Worn * 0.85);
float Bs = Mid * (1.0 - RockFace * 0.5) * lerp(1.0, 0.5, Print);
WorldNormal = normalize(N + float3(Nt.x, -Nt.y, 0.0) * 1.0 * Bs * saturate(N.z) * (1.0 - Pool));
return saturate(C);
"""

ROCK_PINS_F = ("WorldPos", "Normal", "Paint", "Prop", "PropN", "PropD", "Bright", "FloorZ")
ROCK_TEX = ("RockD", "RockN", "RockA", "LayerD", "TrailD", "TrailN")
FLOOR_PINS_F = ("WorldPos", "Normal", "Paint", "GridOn", "GridRadius", "GridCentre", "HomeMin", "HomeMax", "SunspotCentre", "SunspotRadii")
FLOOR_TEX = ("GroundD", "GroundN", "GroundA", "TrailD", "TrailN", "RockD")


def _test():
    import subprocess, tempfile, glob
    fxc = sorted(glob.glob(r"C:\Program Files (x86)\Windows Kits\10\bin\*\x64\fxc.exe"))
    if not fxc:
        print("no fxc.exe: skipped"); return True
    tex = lambda names: ", ".join(f"Texture2D {n}, SamplerState {n}Sampler" for n in names)
    head = "#define Texture2DSample(T, S, UV) T.Sample(S, UV)\n"
    rock = (f"float3 CustomRock(float3 WorldPos, float3 Normal, float4 Paint, float Prop, float3 PropN, float3 PropD, float Bright, float FloorZ, {tex(ROCK_TEX)},"
            " inout float Roughness, inout float Occlusion, inout float3 WorldNormal)\n{\n" + SCAN_ROCK_HLSL + "\n}\n")
    floor = (f"float3 CustomFloor(float3 WorldPos, float3 Normal, float4 Paint, float GridOn, float GridRadius, float3 GridCentre, float3 HomeMin,"
             f" float3 HomeMax, float3 SunspotCentre, float3 SunspotRadii, {tex(FLOOR_TEX)}, inout float Roughness, inout float Occlusion,"
             " inout float3 Emissive, inout float3 WorldNormal)\n{\n" + SCAN_FLOOR_HLSL + "\n}\n")
    decl = "".join(f"Texture2D g{n}; SamplerState g{n}S;\n" for n in sorted(set(ROCK_TEX + FLOOR_TEX)))
    call = lambda names: ", ".join(f"g{n}, g{n}S" for n in names)
    main = ("float4 main(float3 P : TEXCOORD0, float3 N : TEXCOORD1, float4 C : COLOR0) : SV_Target\n{\n float r = 0, o = 0; float3 e = 0, w = 0;\n"
            f" float3 a = CustomRock(P, N, C, C.a, N, C.rgb, 1.0, 0.0, {call(ROCK_TEX)}, r, o, w);\n"
            f" float3 b = CustomFloor(P, N, C, 1, 900, P, P, P, P, float3(90, 45, 1), {call(FLOOR_TEX)}, r, o, e, w);\n return float4(a + b + e + w, r + o);\n}}\n")
    f = tempfile.NamedTemporaryFile("w", suffix=".hlsl", delete=False); f.write(head + decl + rock + floor + main); f.close()
    r = subprocess.run([fxc[-1], "/nologo", "/T", "ps_5_0", "/E", "main", "/Fo", os.devnull, f.name], capture_output=True, text=True)
    os.unlink(f.name)
    msg = (r.stdout + r.stderr).strip()
    print("scan rock+floor", "OK" if r.returncode == 0 else "FAILED", ("\n" + msg[:3000]) if msg else "")
    return r.returncode == 0


if __name__ == "__main__":
    raise SystemExit(0 if _test() else 1)
