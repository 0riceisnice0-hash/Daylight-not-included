"""Builds the beam, dust, glow and mirror materials in /Game/Materials/Light, and the cavern's rock, water and glow-worms.

Run inside the Unreal editor (Output Log, Python):  py "<project>/tools/materials_light.py"
Headless:  UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script="<project>/tools/materials_light.py"
Safe to run again: existing materials are rebuilt in place.

Parameter names are read by Source/DNI/Optics/DNIBeamVisuals.cpp. Change both together.
"""

import os
import struct
import tempfile
import zlib

FOLDER = "/Game/Materials/Light"

# Slot name -> material, for the importer. These replace its plain surface material.
ROCK_SLOTS = {
    "M_Cavern": "/Game/Materials/Cave/M_Cavern",
    "M_Water": "/Game/Materials/Light/M_DNI_Water",          # CRAFT Beta 3: still water that moves (was the old cave river)
    "M_DNI_WaterFall": "/Game/Materials/Light/M_DNI_WaterFall",
    "M_Glow": "/Game/Materials/Cave/M_Glow",
    # Beta 2, the Hollow. Name a mesh slot like this in Blender and the importer uses the material.
    "M_Hollow_Rock": "/Game/Materials/Hollow/M_Hollow_Rock",
    "M_Hollow_Floor": "/Game/Materials/Hollow/M_Hollow_Floor",
    "M_Hollow_Crystal": "/Game/Materials/Hollow/M_Hollow_Crystal",
    "M_Hollow_Glowcap": "/Game/Materials/Hollow/M_Hollow_Glowcap",
    "M_Hollow_Lantern": "/Game/Materials/Hollow/M_Hollow_Lantern",
    "M_HomeSky": "/Game/Materials/Hollow/M_HomeSky",
    "M_Hollow_Puddle": "/Game/Materials/Hollow/M_Hollow_Puddle",
}

# Both shaders share the solver's 64x64 section map: R = where light starts along the beam (cm),
# G = where it stops, B = visible strength (about 1 in an ordinary beam, up to 2 in its core).

SHAFT_HLSL = r"""
// Back faces only, so the shaft is drawn once and still works with the camera inside it.
if (Side > 0) return 0;

float3 ToPixel = WorldPos - CamPos;
float PixelDist = max(length(ToPixel), 0.01);
float3 Dir = ToPixel / PixelDist;
float SceneDist = SceneZ * PixelDist / max(PixelZ, 0.01);

// Beam space: x along the beam, yz across it.
float3 Rel = CamPos - BeamOrigin.xyz;
float3 O = float3(dot(Rel, BeamAxis.xyz), dot(Rel, BeamU.xyz), dot(Rel, BeamV.xyz));
float3 D = float3(dot(Dir, BeamAxis.xyz), dot(Dir, BeamU.xyz), dot(Dir, BeamV.xyz));

float Radius = BeamHalfWidth * max(1.0, 1.0 + BeamSpread * BeamLength);
float DX = abs(D.x) < 1e-4 ? (D.x < 0 ? -1e-4 : 1e-4) : D.x;
float A0 = -O.x / DX;
float A1 = (BeamLength - O.x) / DX;
float T0 = max(0.0, min(A0, A1));
float T1 = min(SceneDist, max(A0, A1));

float QA = dot(D.yz, D.yz);
float QB = dot(O.yz, D.yz);
float QC = dot(O.yz, O.yz) - Radius * Radius;
if (QA > 1e-6)
{
    float Disc = QB * QB - QA * QC;
    if (Disc <= 0) return 0;
    float Root = sqrt(Disc);
    T0 = max(T0, (-QB - Root) / QA);
    T1 = min(T1, (-QB + Root) / QA);
}
else if (QC > 0) return 0;
if (T1 <= T0) return 0;

int Count = (int)clamp(Steps, 6.0, 32.0);
float StepSize = (T1 - T0) / Count;
float Jitter = InterleavedGradientNoise(Parameters.SvPosition.xy, (float)(View.StateFrameIndex % 8));

float Sum = 0, Hot = 0;
for (int Index = 0; Index < Count; ++Index)
{
    float T = T0 + (Index + Jitter) * StepSize;
    float3 P = O + D * T;
    float2 UV = P.yz / (BeamHalfWidth * (1.0 + BeamSpread * P.x)) * 0.5 + 0.5;
    float3 Map = BeamMap.SampleLevel(BeamMapSampler, saturate(UV), 0).rgb;

    float Lit = Map.b * smoothstep(Map.r - 2.0, Map.r + 1.0, P.x) * (1.0 - smoothstep(Map.g - 2.0, Map.g + 3.0, P.x));
    Lit *= smoothstep(0.0, max(FadeIn, 1.0), P.x + 1.0);
    // No fogged-up screen when you walk through the light.
    Lit *= smoothstep(5.0, max(NearFade, 10.0), T);
    // Thins with distance from the eye, so a long view up the slope fades instead of piling up.
    Lit *= exp(-T / lerp(7000.0, 14000.0, Sharpness));

    // The sun shaft thins towards the rim and melts into the air. A reflected beam keeps its edge.
    Lit *= lerp(lerp(0.04, 1.0, Sharpness), 1.0, 1.0 - smoothstep(0.0, 0.85, length(UV * 2.0 - 1.0)));

    // Slow curls of dust, fixed in the cave rather than to the beam.
    float3 W = (CamPos + Dir * T) * 0.024 + float3(0.045, -0.03, 0.02) * Clock;
    W += 0.8 * sin(W.yzx * 1.3 + Clock * 0.07);
    float Big = sin(W.x + sin(W.y * 1.7)) * sin(W.z * 1.3 + sin(W.x * 0.9));
    W = W.zxy * 2.6 + 0.6 * sin(W * 3.1);
    float Small = sin(W.x + sin(W.y * 1.4)) * sin(W.z + W.y * 0.6);
    // Broad thick and thin stretches along the shaft, so it never reads as a solid pole.
    float Drift = sin(P.x * 0.0105 - Clock * 0.11 + 1.4 * sin(P.x * 0.0037 + Clock * 0.05) + P.y * 0.02);
    Lit *= max(0.0, 1.0 + 0.60 * Big + 0.35 * Small + 0.35 * Drift);

    Sum += Lit * StepSize;
    // The hot middle: smoother than the dust round it, so it glows instead of looking dirty.
    float Across = length(UV * 2.0 - 1.0);
    Hot += Lit * StepSize * exp(-Across * Across * 14.0);
}

// Dust throws light forward: the beam is brightest when you look towards where it comes from.
float Phase = 0.72 + 0.22 * pow(saturate(-D.x), 3.0);
// Looking along a beam you are aiming, the dust would pile up in front of the spot it lands on.
Phase *= lerp(1.0, 0.45, smoothstep(0.45, 0.99, D.x));
// Levels off, so looking straight up the beam is bright but never a white-out.
// A soft shaft, never a solid tube: the haze saturates well below white however long the view along it is, and the hot core is a glow in it, not a bar.
// The sun shaft (low Sharpness) stays soft. Reflected and aimed beams (high Sharpness) are full presence: they must read in a dark hall.
float Cap = lerp(0.82, 1.0, Sharpness);
float Soft = Cap * (1.0 - exp(-Sum / (BeamHalfWidth * lerp(4.4, 1.9, Sharpness))));
float Bright = lerp(0.5, 0.95, Sharpness) * (1.0 - exp(-Hot / (BeamHalfWidth * lerp(0.8, 0.5, Sharpness))));
// Gain: the hall is dim, so a golden shaft must be the brightest thing in it. Saturate the gold, then let the core run hot.
float3 Gold = BeamColour.rgb * float3(1.0, 0.82, 0.55);
return 3.2 * Brightness * Phase * (Gold * Soft + CoreColour.rgb * (Core * Bright * Bright));
"""

LIGHT_HLSL = r"""
// Trims a spot light to exactly what the solver says is lit, at any distance, with or without shadow maps.
float3 Rel = WorldPos - BeamOrigin.xyz;
float S = dot(Rel, BeamAxis.xyz);
float2 UV = float2(dot(Rel, BeamU.xyz), dot(Rel, BeamV.xyz)) / (BeamHalfWidth * max(0.05, 1.0 + BeamSpread * S));
if (any(abs(UV) > 1.0)) return 0;
float3 Map = BeamMap.SampleLevel(BeamMapSampler, UV * 0.5 + 0.5, 0).rgb;
// Some slack past the stop, so a plant is lit all through and not only as far as its hitbox.
float Lit = Map.b * step(Map.r - 6.0, S) * (1.0 - smoothstep(Map.g + 18.0, Map.g + 60.0, S));
if (Caustic > 0)
{
    // Thin bright lines that cross and drift, the way bent metal or water throws light. Centimetres across the beam.
    float2 Q = float2(dot(Rel, BeamU.xyz), dot(Rel, BeamV.xyz)) * 0.16;
    float T = Clock * 0.22;
    Q += 0.9 * sin(Q.yx * 0.9 + float2(T, -T * 0.8)) + 0.5 * sin(Q.yx * 2.1 + float2(-T * 1.3, T));
    float Net = pow(1.0 - abs(sin(Q.x + 0.6 * sin(Q.y))), 3.0) + pow(1.0 - abs(sin(Q.y * 1.1 + 0.6 * sin(Q.x * 0.9 + 1.0))), 3.0);
    Lit *= 1.0 + Caustic * 0.32 * (Net - 0.55);
}
// Light functions stop at 1. The light is set twice as strong, so the core can be brighter than the rim.
return saturate(Lit * 0.5).xxx;
"""

# Colour of the cavern. No texture lookups here: they stay graph nodes, so Nanite gets proper derivatives.
CAVERN_HLSL = r"""
float3 W = WorldPos;
float3 N = normalize(Normal);
float3 B = pow(abs(N), 5.0);
B /= B.x + B.y + B.z;

// Broad, slow warps, so no layer is level, even or the same thickness twice.
float WarpA = sin(W.x * 0.0021 + 1.3 * sin(W.y * 0.0013)) + sin(W.y * 0.0026 + 1.1 * sin(W.x * 0.0011) + 2.0);
float WarpB = sin(W.x * 0.0093 + W.y * 0.0041) * sin(W.y * 0.0082 - W.z * 0.003);
float Tone = dot(B, float3(RockX.g, RockY.g, RockZ.g)) * 2.0 - 1.0;
float H = W.z + WarpA * 95.0 + WarpB * 26.0 + W.x * 0.045 + Tone * 24.0;

float3 Slate = float3(0.118, 0.152, 0.205);
float3 Pale = float3(0.225, 0.268, 0.308);
float3 Plum = float3(0.190, 0.108, 0.190);
float3 Clay = float3(0.320, 0.160, 0.105);
float3 Ochre = float3(0.430, 0.255, 0.095);

float L1 = sin(H * 0.0113) + 0.7 * sin(H * 0.0047 + 1.7);
float L2 = sin(H * 0.0079 + 2.4) + 0.6 * sin(H * 0.0191 + 0.6);
float3 C = lerp(Slate, Plum, smoothstep(0.15, 0.55, L1));
C = lerp(C, Pale, smoothstep(0.55, 0.95, L2) * 0.85);
C = lerp(C, Clay, smoothstep(1.15, 1.45, L1 - L2 * 0.4) * 0.7);
// A thin seam of ochre now and then, swelling and pinching out.
float Seam = abs(frac(H / 610.0 + 0.23) - 0.5) * 610.0;
float Thick = 11.0 + 13.0 * sin(W.x * 0.0031 + W.y * 0.0044 + 1.0) + 7.0 * sin(W.y * 0.0103 - W.x * 0.006);
C = lerp(C, Ochre, (1.0 - smoothstep(Thick * 0.75, max(Thick, 1.0), Seam)) * step(1.0, Thick) * 0.85);

// Seen from above a layer is just a blob of colour: floors stay plain grey stone.
C = lerp(C, float3(0.160, 0.158, 0.165), smoothstep(0.75, 0.95, N.z) * 0.9);

C *= 1.0 + Tone * 0.6;

// Dust settles on ledges, earth lies where people walk.
float Edge = Paint.a;
C = lerp(C, float3(0.235, 0.215, 0.205) * (1.0 + Tone * 0.5), smoothstep(0.55, 0.95, N.z) * 0.45 * (1.0 - Paint.g));
float3 Earth = lerp(dot(DirtZ.rgb, float3(0.3, 0.59, 0.11)).xxx, DirtZ.rgb, 0.62) * 0.95;
// Worn paths between the start, pool, bed, lift and water stay earth. Away from them the stone comes through. Same lines as Art/cave/field.py.
float2 Ends[10] = { float2(-900, 250), float2(300, -300), float2(300, -300), float2(830, -250), float2(300, -300), float2(-500, -720),
    float2(-900, 250), float2(-310, 880), float2(300, -300), float2(1830, 300) };
float Path = 1e5;
for (int I = 0; I < 10; I += 2)
{
    float2 Along = Ends[I + 1] - Ends[I], From = W.xy - Ends[I];
    Path = min(Path, length(From - Along * saturate(dot(From, Along) / dot(Along, Along))));
}
float Patch = sin(W.x * 0.0071 + 1.7 * sin(W.y * 0.0049)) * sin(W.y * 0.0083 + 1.4 * sin(W.x * 0.0057 + 1.0)) + 0.4 * sin(W.x * 0.023 + W.y * 0.011) * sin(W.y * 0.027 - W.x * 0.008);
float Worn = 1.0 - smoothstep(45.0, 130.0, Path + Patch * 30.0);
float Ground = smoothstep(0.32, 0.62, Paint.g * lerp(0.55 + 0.6 * smoothstep(-0.75, -0.1, Patch), 1.0, Worn) + Tone * 0.22);
Earth *= lerp(1.0, 1.28, Worn * 0.8);
C = lerp(C, Earth, Ground);

// Worn, lighter arrises: the hand-sculpted read.
C *= 1.0 + 0.55 * smoothstep(0.35, 0.9, Edge) * (1.0 - Ground);
C *= lerp(0.30, 1.0, Paint.r);

// Damp hollows in the floor.
float Damp = smoothstep(0.75, 1.15, Patch * -1.0 + Tone * 0.25 + 0.25) * smoothstep(0.85, 0.97, N.z) * (1.0 - Worn);
float Wet = saturate(Paint.b * 1.25 + Tone * 0.25 * Paint.b);
Wet *= smoothstep(0.25, 0.6, Paint.b + 0.25 * sin(W.x * 0.021 + W.y * 0.026) * sin(W.y * 0.017 + W.z * 0.004));
Wet = max(Wet, Damp * 0.75);
// Water darkens and deepens the colour, then shines. Thin runnels are the wettest, so lights break up into glints.
C = lerp(C, C * C * 2.2 + C * 0.22, Wet);
float Runnel = 0.5 + 0.5 * sin(W.x * 0.11 + W.y * 0.13 + 2.5 * sin(W.z * 0.013 + W.x * 0.02));
Roughness = lerp(lerp(0.86, 0.95, Ground) - Tone * 0.06, lerp(0.20, 0.06, saturate(Runnel + Tone * 0.4)), Wet);
Occlusion = Paint.r;

// Whiteout blend of the three projections.
float3 TX = NormX * 2.0 - 1.0, TY = NormY * 2.0 - 1.0, TZ = NormZ * 2.0 - 1.0;
float Bump = lerp(0.5, 0.25, max(Ground, Wet * 0.6));
TX.xy *= Bump; TY.xy *= Bump; TZ.xy *= Bump;
TX = float3(TX.xy + N.yz, abs(TX.z) * N.x);
TY = float3(TY.xy + N.xz, abs(TY.z) * N.y);
TZ = float3(TZ.xy + N.xy, abs(TZ.z) * N.z);
WorldNormal = normalize(TX.zxy * B.x + TY.xzy * B.y + TZ.xyz * B.z);
return saturate(C);
"""

DUST_HLSL = r"""
float D = length(UV - 0.5) * 2.0;
float Core = saturate(1.0 - D);
return Colour.rgb * (Strength * Core * Core);
"""

GLOW_HLSL = r"""
float D = length(UV - 0.5) * 2.0;
float Halo = exp(-5.0 * D * D) * 0.7 + exp(-22.0 * D * D) * 0.3;
return Colour.rgb * (Strength * Halo * smoothstep(1.0, 0.6, D));
"""

WATER_HLSL = r"""
// A slow river along X. Long swells carry the reflection, small ripples break it into glints. Ripples die out with distance, or they would crawl.
float2 P = WorldPos.xy;
float T = Clock;
float Near = 1.0 - smoothstep(600.0, 2600.0, length(CamPos - WorldPos));
P += 14.0 * sin(P.yx * 0.011 + float2(T * 0.10, -T * 0.13));
float2 Slope = 0;
float2 K; float Phase;
K = float2(0.021, 0.013); Phase = dot(P, K) - T * 0.9; Slope += K * cos(Phase) * 0.70;
K = float2(0.034, -0.029); Phase = dot(P, K) - T * 1.3; Slope += K * cos(Phase) * 0.42;
K = float2(0.083, 0.061); Phase = dot(P, K) - T * 2.3; Slope += K * cos(Phase) * 0.22 * Near;
K = float2(0.132, -0.118); Phase = dot(P, K) - T * 3.1; Slope += K * cos(Phase) * 0.12 * Near;
K = float2(0.260, 0.190); Phase = dot(P, K) - T * 4.6; Slope += K * cos(Phase) * 0.05 * Near * Near;
Normal = normalize(float3(-Slope, 1.0));
Roughness = lerp(0.09, 0.035, Near);
// Shallow and paler along the near bank.
float Shallow = smoothstep(-1760.0, -1580.0, WorldPos.y + 40.0 * sin(WorldPos.x * 0.008));
return lerp(float3(0.004, 0.018, 0.024), float3(0.020, 0.044, 0.040), Shallow);
"""

SUN_HLSL = r"""
// A hard white disc, a halo and slow rays. The disc is a tenth of the plane.
float2 P = UV * 2.0 - 1.0;
float D = length(P);
float A = atan2(P.y, P.x);
float Disc = 1.0 - smoothstep(0.085, 0.105, D);
float Halo = exp(-D * 9.0) * 0.16 + exp(-D * 3.2) * 0.02;
float Rays = pow(saturate(0.5 + 0.5 * sin(A * 9.0 + 1.7 * sin(A * 4.0) + Clock * 0.05)), 3.0) + 0.6 * pow(saturate(0.5 + 0.5 * sin(A * 17.0 + 2.0 * sin(A * 5.0) - Clock * 0.04)), 4.0);
Halo += Rays * exp(-D * 5.5) * 0.07;
return Colour.rgb * (Strength * (Disc + Halo * smoothstep(1.0, 0.7, D)));
"""

GLARE_HLSL = r"""
// Dazzled eyes: a white-hot spot where the light comes from, a veil over the rest, streaks between.
// Divided by exposure, so it looks the same however dark the cave is. The far side of the view keeps some picture: there is always a way out.
float3 Dir = -normalize(ToEye);
float C = saturate(dot(Dir, normalize(Source.xyz)));
float3 S = normalize(Source.xyz);
float3 U = normalize(cross(S, abs(S.y) < 0.9 ? float3(0, 1, 0) : float3(1, 0, 0)));
float A = atan2(dot(Dir, cross(S, U)), dot(Dir, U));
float Rays = pow(saturate(0.5 + 0.5 * sin(A * 11.0 + 2.1 * sin(A * 3.0))), 3.0) + 0.5 * pow(saturate(0.5 + 0.5 * sin(A * 23.0 + 1.7 * sin(A * 6.0))), 4.0);
float Veil = 0.07 + 0.50 * pow(C, 4.0) + 2.2 * pow(C, 34.0) + 9.0 * pow(C, 420.0) + Rays * 0.75 * pow(C, 14.0);
float3 Light = float3(1.0, 0.94, 0.82) * (Veil * Amount * 1.6 / max(Exposure, 0.02));
return Scene.rgb * (1.0 - 0.45 * Amount) + Light;
"""

# The reflection a mirror shows when it has no true picture: the cave from memory. Used where Lumen does not reflect, and it
# moves properly as you walk by because it is worked out against the real walls.
PAINTED_HLSL = r"""
float3 R = normalize(Reflected);
float3 Lo = float3(-1700, -2150, 0), Hi = float3(7300, 5100, 2700);
float3 Far = max((Lo - WorldPos) / R, (Hi - WorldPos) / R);
float3 P = WorldPos + R * max(min(Far.x, min(Far.y, Far.z)), 0.0);
float Up = saturate(P.z / 2700.0);
float3 Wall = lerp(float3(0.030, 0.036, 0.052), float3(0.014, 0.020, 0.034), Up) * (1.0 + 0.35 * sin(P.z * 0.021 + sin((P.x + P.y) * 0.002) * 2.0));
float3 C = P.z < 5.0 ? float3(0.060, 0.044, 0.032) : Wall;
float Pool = length(P - float3(300, -300, 0));
C += float3(1.0, 0.62, 0.30) * (0.9 * exp(-Pool / 75.0) + 0.10 * exp(-Pool / 600.0));
// The shaft of light itself, as the nearest the reflected ray passes to it.
float3 A0 = float3(300, -300, 0), AD = normalize(float3(1100, -1000, 2600));
float3 N = cross(R, AD);
float Gap = abs(dot(A0 - WorldPos, N)) / max(length(N), 0.001);
float Along = dot(cross(A0 - WorldPos, AD), N) / max(dot(N, N), 0.0001);
C += float3(1.0, 0.80, 0.52) * (0.28 * exp(-Gap * Gap / 2600.0) * step(0.0, Along));
C += float3(0.45, 0.62, 0.90) * exp(-length(P - float3(1400, -1300, 2700)) / 160.0);
return C;
"""


# ---- Beta 2, "the Hollow": cosy rock, buildable floor, crystal, glowcap, lantern. Palette: honey stone, cool teal shade, moss green. ----

# Same inputs as CAVERN_HLSL. Warm layered sandstone, cool shale, moss where it is damp and faces up, no worn-path lines.
HOLLOW_ROCK_HLSL = r"""
float3 W = WorldPos;
float3 N = normalize(Normal);
float3 B = pow(abs(N), 5.0);
B /= B.x + B.y + B.z;

float WarpA = sin(W.x * 0.0021 + 1.3 * sin(W.y * 0.0013)) + sin(W.y * 0.0026 + 1.1 * sin(W.x * 0.0011) + 2.0);
float WarpB = sin(W.x * 0.0093 + W.y * 0.0041) * sin(W.y * 0.0082 - W.z * 0.003);
float Tone = dot(B, float3(RockX.g, RockY.g, RockZ.g)) * 2.0 - 1.0;
float H = W.z + WarpA * 80.0 + WarpB * 22.0 + W.x * 0.03 + Tone * 16.0;

float3 Honey = float3(0.300, 0.228, 0.158);
float3 Umber = float3(0.205, 0.150, 0.110);
float3 Shale = float3(0.120, 0.150, 0.165);
float3 Cream = float3(0.420, 0.345, 0.250);

// Broad calm bands, soft transitions: sculpted, not noisy.
float L1 = sin(H * 0.0089) + 0.6 * sin(H * 0.0041 + 1.7);
float L2 = sin(H * 0.0067 + 2.4) + 0.5 * sin(H * 0.0153 + 0.6);
float3 C = lerp(Honey, Umber, smoothstep(0.0, 0.9, L1));
C = lerp(C, Shale, smoothstep(0.7, 1.4, L2 - L1 * 0.3) * 0.8);
float Seam = abs(frac(H / 520.0 + 0.31) - 0.5) * 520.0;
float Thick = 9.0 + 9.0 * sin(W.x * 0.0027 + W.y * 0.0039) + 5.0 * sin(W.y * 0.0091 - W.x * 0.005);
C = lerp(C, Cream, (1.0 - smoothstep(Thick * 0.7, max(Thick, 1.0), Seam)) * step(1.0, Thick) * 0.7);

// Cool the shade: down-facing and high rock leans blue-green, so the lantern side of the cave reads warm and the far side reads cool.
float Shade = saturate(0.5 - N.z * 0.5 + (W.z - 600.0) * 0.0003);
C = lerp(C, C * float3(0.62, 0.86, 0.95), Shade * 0.7);

// Moss: damp (blue paint), up-facing or gently sloping, patchy.
float Patch = sin(W.x * 0.0063 + 1.7 * sin(W.y * 0.0049)) * sin(W.y * 0.0079 + 1.4 * sin(W.x * 0.0057 + 1.0)) + 0.4 * sin(W.x * 0.021 + W.y * 0.012) * sin(W.y * 0.025 - W.x * 0.009);
float Moss = smoothstep(0.30, 0.65, Paint.b * 1.2 + Patch * 0.35 + 0.25 * Tone) * smoothstep(-0.2, 0.55, N.z);
float3 Green = lerp(float3(0.060, 0.135, 0.050), float3(0.115, 0.215, 0.075), saturate(Patch * 0.5 + 0.5));
C = lerp(C, Green, Moss * 0.85);

// Floors: packed earth, never plain grey. Walls keep their stone.
float Edge = Paint.a;
float3 Earth = lerp(dot(DirtZ.rgb, float3(0.3, 0.59, 0.11)).xxx, DirtZ.rgb, 0.55) * float3(1.05, 0.95, 0.80) * 0.9;
float Ground = smoothstep(0.30, 0.60, Paint.g + Tone * 0.2) * smoothstep(0.7, 0.92, N.z);
C = lerp(C, Earth, Ground);
C *= 1.0 + 0.5 * smoothstep(0.35, 0.9, Edge) * (1.0 - Ground) * (1.0 - Moss);
// Broad colour drift: warm patches and cool patches over many metres, so no wall is one colour.
float Broad = sin(W.x * 0.0011 + 1.4 * sin(W.y * 0.0008 + W.z * 0.0006)) + sin(W.y * 0.0014 - W.z * 0.0009 + 2.0) + sin(W.z * 0.0021 + W.x * 0.0005);
C *= lerp(float3(0.88, 0.97, 1.05), float3(1.12, 1.03, 0.90), saturate(Broad * 0.28 + 0.5));
C *= lerp(0.38, 1.0, Paint.r);

float Wet = saturate(Paint.b * 1.2) * (1.0 - Moss * 0.7);
C = lerp(C, C * C * 2.0 + C * 0.2, Wet);
Roughness = lerp(lerp(0.88, 0.94, Ground) - Tone * 0.05, 0.14, Wet);
Roughness = lerp(Roughness, 0.98, Moss);
Occlusion = Paint.r;

float3 TX = NormX * 2.0 - 1.0, TY = NormY * 2.0 - 1.0, TZ = NormZ * 2.0 - 1.0;
float Bump = lerp(0.20, 0.11, max(Ground, Wet * 0.6));
TX.xy *= Bump; TY.xy *= Bump; TZ.xy *= Bump;
TX = float3(TX.xy + N.yz, abs(TX.z) * N.x);
TY = float3(TY.xy + N.xz, abs(TY.z) * N.y);
TZ = float3(TZ.xy + N.xy, abs(TZ.z) * N.z);
WorldNormal = normalize(TX.zxy * B.x + TY.xzy * B.y + TZ.xyz * B.z);
return saturate(C);
"""

# The buildable floor. Reads as flat, level, ready: faint flagstone seams on the 100 cm grid, warm swept stone. On demand
# (GridOn from BUILDER's overlay, written into MPC_DNI_Light) the cell lines show near the cursor and the no-build home zone is tinted.
# The Sunspot is sun-bleached stone with a worn ring.
HOLLOW_FLOOR_HLSL = r"""
float2 P = WorldPos.xy;
float3 N = normalize(Normal);

// Packed earth and stone: flat, organic, never tiles. Macro noise at four scales (no repeat), so the overview shows broad drift, not a pattern.
// Rotated sample points keep the grid of the hash from showing.
float2 R1 = float2(P.x * 0.8 - P.y * 0.6, P.x * 0.6 + P.y * 0.8);
float2 R2 = float2(P.x * 0.6 + P.y * 0.8, -P.x * 0.8 + P.y * 0.6);
float N1; { float2 q = R1 / 2400.0; float2 i = floor(q), f = frac(q); f = f * f * (3.0 - 2.0 * f); float a = frac(sin(dot(i, float2(127.1, 311.7))) * 43758.5453); float b = frac(sin(dot(i + float2(1, 0), float2(127.1, 311.7))) * 43758.5453); float c = frac(sin(dot(i + float2(0, 1), float2(127.1, 311.7))) * 43758.5453); float d = frac(sin(dot(i + float2(1, 1), float2(127.1, 311.7))) * 43758.5453); N1 = lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y); }
float N2; { float2 q = R2 / 900.0; float2 i = floor(q), f = frac(q); f = f * f * (3.0 - 2.0 * f); float a = frac(sin(dot(i, float2(127.1, 311.7))) * 43758.5453); float b = frac(sin(dot(i + float2(1, 0), float2(127.1, 311.7))) * 43758.5453); float c = frac(sin(dot(i + float2(0, 1), float2(127.1, 311.7))) * 43758.5453); float d = frac(sin(dot(i + float2(1, 1), float2(127.1, 311.7))) * 43758.5453); N2 = lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y); }
float N3; { float2 q = R1 / 260.0; float2 i = floor(q), f = frac(q); f = f * f * (3.0 - 2.0 * f); float a = frac(sin(dot(i, float2(127.1, 311.7))) * 43758.5453); float b = frac(sin(dot(i + float2(1, 0), float2(127.1, 311.7))) * 43758.5453); float c = frac(sin(dot(i + float2(0, 1), float2(127.1, 311.7))) * 43758.5453); float d = frac(sin(dot(i + float2(1, 1), float2(127.1, 311.7))) * 43758.5453); N3 = lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y); }
float N4; { float2 q = R2 / 70.0; float2 i = floor(q), f = frac(q); f = f * f * (3.0 - 2.0 * f); float a = frac(sin(dot(i, float2(127.1, 311.7))) * 43758.5453); float b = frac(sin(dot(i + float2(1, 0), float2(127.1, 311.7))) * 43758.5453); float c = frac(sin(dot(i + float2(0, 1), float2(127.1, 311.7))) * 43758.5453); float d = frac(sin(dot(i + float2(1, 1), float2(127.1, 311.7))) * 43758.5453); N4 = lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y); }
float Macro = N1 * 0.50 + N2 * 0.30 + N3 * 0.15 + N4 * 0.05;
// Noise averages out near the middle, so stretch it: without this the floor reads as one flat colour.
float Patch = saturate((Macro - 0.5) * 3.2 + 0.5) * 2.0 - 1.0;
float Drift = saturate((N1 - 0.5) * 3.0 + 0.5) * 2.0 - 1.0;
float3 Dry = float3(0.285, 0.205, 0.130);
float3 Dark = float3(0.130, 0.088, 0.056);
float3 Stone = lerp(Dark, Dry, saturate(Patch * 0.5 + 0.5));
Stone = lerp(Stone, Stone * float3(0.80, 0.97, 1.04), saturate(Drift * 0.5 + 0.4) * 0.7);
// Pebbles and small stones: two rotated, jittered grids at different sizes so no rows show; most cells empty.
for (int L = 0; L < 2; ++L)
{
    float2 Q = L == 0 ? float2(P.x * 0.8 - P.y * 0.6, P.x * 0.6 + P.y * 0.8) / 41.0 : float2(P.x * 0.6 + P.y * 0.8, -P.x * 0.8 + P.y * 0.6) / 83.0;
    float2 Id = floor(Q);
    float2 F = frac(Q) - 0.5;
    float H1 = frac(sin(dot(Id + L * 17.0, float2(127.1, 311.7))) * 43758.5453);
    float H2 = frac(sin(dot(Id + L * 17.0, float2(269.5, 183.3))) * 43758.5453);
    float H3 = frac(sin(dot(Id + L * 17.0, float2(419.2, 371.9))) * 43758.5453);
    float2 Off = (float2(H1, H2) - 0.5) * 0.55;
    float2 Squash = float2(1.0 + H3 * 0.8, 1.0);
    float D = length((F - Off) * Squash);
    float Stoneness = (1.0 - smoothstep(0.06 + 0.10 * H3, 0.12 + 0.14 * H3, D)) * step(0.70 - 0.04 * L, H3 * 0.6 + H1 * 0.4);
    Stone = lerp(Stone, Stone * (0.5 + 1.2 * H1) + 0.012, Stoneness * 0.8);
}
float Grain = dot(DirtZ.rgb, float3(0.3, 0.59, 0.11));
Stone *= 0.94 + 0.12 * Grain;
float2 Cell = frac(P / 100.0);
float2 ToLine = min(Cell, 1.0 - Cell) * 100.0;

// Worn paths: lighter, swept earth along the ways people walk (ramp foot to home door, to the chute and spring, out into the farm).
float2 Ends[8] = { float2(1200, 1780), float2(2500, 1750), float2(2200, 1750), float2(2250, 1250), float2(2200, 1750), float2(2420, 2250), float2(1200, 1780), float2(-1400, 1000) };
float Path = 1e5;
for (int I = 0; I < 8; I += 2)
{
    float2 Along = Ends[I + 1] - Ends[I], From = P - Ends[I];
    Path = min(Path, length(From - Along * saturate(dot(From, Along) / dot(Along, Along))));
}
float Worn = 1.0 - smoothstep(60.0, 190.0, Path + Patch * 40.0);
Stone = lerp(Stone, Stone * float3(1.14, 1.10, 1.02) + 0.01, Worn * 0.7);

// Damp patches: darker, a little cooler, a little glossier.
float Damp = smoothstep(0.35, 1.4, -Patch * 0.6 + 0.5 * Drift) * (1.0 - Worn);
Stone = lerp(Stone, Stone * float3(0.80, 0.88, 0.86), Damp * 0.35);

// Moss creeping in from the edges of the hall (the hall is x -6600..3300, y -3400..2450).
float Edge = min(min(P.x + 6600.0, 3300.0 - P.x), min(P.y + 3400.0, 2450.0 - P.y));
float MossAmount = (1.0 - smoothstep(60.0, 420.0, Edge + 220.0 * Patch)) * smoothstep(-0.6, 0.4, Patch + 0.3 * Drift) * (1.0 - Worn);
Stone = lerp(Stone, lerp(float3(0.070, 0.150, 0.055), float3(0.120, 0.215, 0.075), saturate(Patch * 0.5 + 0.5)), MossAmount * 0.8);
// The rubble margin (WORLD's vertex colour): B = moss patches, a darker R = damp hollows and puddles. The flat buildable floor has neither.
float MarginMoss = smoothstep(0.15, 0.7, Paint.b);
float3 MarginGreen = lerp(float3(0.060, 0.135, 0.048), float3(0.125, 0.220, 0.075), saturate(N4 * 1.4));
Stone = lerp(Stone, MarginGreen, MarginMoss * 0.85);
float MarginDamp = (1.0 - smoothstep(0.35, 0.9, Paint.r)) * (1.0 - MarginMoss);
Stone = lerp(Stone, Stone * float3(0.55, 0.72, 0.78), MarginDamp * 0.8);
Damp = max(Damp, MarginDamp);
// Near the walls the ground is slightly darker and damper.
Stone *= lerp(float3(0.74, 0.84, 0.82), float3(1, 1, 1), smoothstep(0.0, 750.0, Edge));

// The Sunspot: bleached, near white-gold at the middle, a worn darker ring around it. Ellipse because the beam lands slanted.
float2 Rel = (P - SunspotCentre.xy) / SunspotRadii.xy;
float R = length(Rel);
float Bleach = 1.0 - smoothstep(0.55, 1.0, R);
float Ring = exp(-pow((R - 1.12) / 0.10, 2.0));
float3 Pale = float3(0.60, 0.53, 0.40);
Stone = lerp(Stone, Pale, Bleach * 0.85);
Stone = lerp(Stone, Stone * 0.62, Ring * 0.8);

// Grid on demand: cell lines fade out away from the cursor. Never a laser: low alpha, warm white.
float Near = 1.0 - smoothstep(GridRadius * 0.45, GridRadius, length(P - GridCentre.xy));
float Line = 1.0 - smoothstep(0.6, 1.8, min(ToLine.x, ToLine.y));
float3 Glow = float3(0.95, 0.88, 0.70) * (GridOn * Near * Line * 0.55);
// Home: the no-build zone, red tinted on demand.
float2 InHome = step(HomeMin.xy, P) * step(P, HomeMax.xy);
float Home = InHome.x * InHome.y;
Stone = lerp(Stone, float3(0.36, 0.10, 0.08), Home * GridOn * 0.45);

Roughness = lerp(lerp(0.93, 0.42, Damp), 0.78, Bleach);
Roughness = lerp(Roughness, 0.98, MarginMoss);
Occlusion = lerp(0.55, 1.0, Paint.r);
Emissive = Glow;
// Flat floor: only a whisper of bump from the earth grain.
WorldNormal = normalize(lerp(float3(0, 0, 1), N, 0.5));
return saturate(Stone);
"""

# Beta 3: CAVE owns the rock and ground surfaces; the bodies above are the fallback if tools/cave_surfaces.py cannot load.
try:
    import importlib, sys as _sys
    _sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import cave_surfaces
    importlib.reload(cave_surfaces)
    HOLLOW_ROCK_HLSL, HOLLOW_FLOOR_HLSL = cave_surfaces.HOLLOW_ROCK_HLSL, cave_surfaces.HOLLOW_FLOOR_HLSL
except Exception as _exc:  # keep the old surfaces rather than fail the whole level build
    print("materials_light: cave_surfaces.py not used:", _exc)

# Crystal veins in the wall: cool and a little glassy all the time, and a rain of glints when the sunbeam is near.
# Facets come from cells of a hashed grid; each cell flashes when the view hits its mirror angle.
CRYSTAL_HLSL = r"""
float3 W = WorldPos;
float3 V = normalize(CamPos - W);
float3 N = normalize(Normal);
// How lit: distance from this point to the beam's line.
float3 D = normalize(BeamDir.xyz);
float3 Rel = W - BeamPoint.xyz;
float Off = length(Rel - D * dot(Rel, D));
float Lit = exp(-Off * Off / (260.0 * 260.0)) * (0.35 + 0.65 * step(0.0, -dot(N, D) + 0.35));
// Facets
float3 Q = floor(W * 0.045);
float3 H3 = frac(sin(float3(dot(Q, float3(12.9, 78.2, 37.7)), dot(Q, float3(26.6, 11.3, 93.1)), dot(Q, float3(53.1, 7.9, 41.3)))) * 43758.5);
float3 FN = normalize(N + (H3 - 0.5) * 1.1);
float3 Lw = normalize(-D);
float Spec = pow(saturate(dot(reflect(-V, FN), Lw)), 36.0);
float Twinkle = 0.6 + 0.4 * sin(Clock * (1.5 + H3.x * 3.0) + H3.y * 6.28);
float Rim = pow(1.0 - saturate(dot(N, V)), 3.0);
float3 Body = lerp(float3(0.05, 0.22, 0.28), float3(0.12, 0.38, 0.40), H3.z);
Emissive = Body * (0.35 + 0.5 * Rim) + float3(0.85, 1.0, 0.95) * (Spec * Twinkle * (0.12 + 3.2 * Lit)) + float3(1.0, 0.85, 0.55) * (Lit * 0.12);
Roughness = 0.12;
return Body * 0.4;
"""

# Glowcap: a soft pulsing teal-green glow, a paler stalk, freckles. Grows in the dark, so it must read from far away.
GLOWCAP_HLSL = r"""
float3 W = WorldPos;
float3 V = normalize(CamPos - W);
float3 N = normalize(Normal);
float Rim = pow(1.0 - saturate(dot(N, V)), 2.0);
float Breath = 0.78 + 0.22 * sin(Clock * 0.9 + dot(floor(W * 0.01), float3(1.7, 2.3, 3.1)));
float Freckle = smoothstep(0.78, 0.92, sin(W.x * 0.31 + sin(W.y * 0.27)) * sin(W.y * 0.29 + sin(W.z * 0.33)));
float3 Cap = lerp(float3(0.05, 0.62, 0.50), float3(0.22, 0.95, 0.62), Rim);
Cap = lerp(Cap, float3(0.7, 1.0, 0.85), Freckle * 0.5);
Emissive = Cap * (Strength * Breath);
Roughness = 0.55;
return float3(0.04, 0.16, 0.12);
"""

# Lantern glass: honey flame inside, slow breath. Light itself comes from the rig's lantern lights.
LANTERN_HLSL = r"""
float3 V = normalize(CamPos - WorldPos);
float3 N = normalize(Normal);
float Face = pow(saturate(dot(N, V)), 1.5);
float Breath = 1.0 + 0.05 * sin(Clock * 1.7 + Phase) + 0.03 * sin(Clock * 4.3 + Phase * 1.7);
float3 Honey = float3(1.0, 0.56, 0.20);
float3 Core = float3(1.0, 0.86, 0.55);
Emissive = (lerp(Honey, Core, Face * Face) * (Strength * Breath * (0.35 + 0.65 * Face)));
Roughness = 0.2;
return float3(0.45, 0.28, 0.10);
"""

# A plain golden shaft that does not depend on the beam map: soft-edged (bright along the middle seen from the side), fading at both ends,
# slow dust-like drift. The lighting rig draws it along the sun's real segments (ADNILightingRig::UpdateBeamTube).
BEAM_TUBE_HLSL = r"""
float3 Axis = normalize(Dir.xyz);
float T = dot(WorldPos - Start.xyz, Axis) / max(Length, 1.0);
float Ends = smoothstep(0.0, 0.03, T) * (1.0 - smoothstep(0.93, 1.0, T));
float3 V = normalize(CamPos - WorldPos);
float Face = saturate(abs(dot(normalize(Normal), V)));
float Soft = pow(Face, 1.7);
float Hot = pow(Face, 7.0);
float Dist = length(CamPos - WorldPos);
// Never a fogged-up screen when the eye is inside, never a hard wall at the camera.
float Near = smoothstep(40.0, 260.0, Dist);
float Along = T * Length;
float Drift = 0.82 + 0.18 * sin(Along * 0.011 - Clock * 0.35 + 1.3 * sin(Along * 0.0043 + Clock * 0.11)) + 0.06 * sin(Along * 0.05 - Clock * 0.7);
float3 Gold = float3(1.0, 0.70, 0.30);
float3 Core = float3(1.0, 0.90, 0.66);
return Strength * Ends * Near * Drift * (Gold * Soft * 0.55 + Core * Hot * 0.9);
"""

# A shallow puddle: dark, still, glossy, with a faint ripple that wakes up when you are close. Lumen shows the lanterns in it.
PUDDLE_HLSL = r"""
float2 P = WorldPos.xy;
float Near = 1.0 - smoothstep(300.0, 1400.0, length(CamPos - WorldPos));
float2 Slope = 0;
float2 K = float2(0.19, 0.14);
Slope += K * cos(dot(P, K) - Clock * 1.6) * 0.035 * Near;
K = float2(-0.11, 0.23);
Slope += K * cos(dot(P, K) - Clock * 2.1) * 0.03 * Near;
Normal = normalize(float3(-Slope, 1.0));
Roughness = 0.03;
return lerp(float3(0.012, 0.020, 0.020), float3(0.030, 0.040, 0.034), saturate(0.5 + 0.5 * sin(P.x * 0.03 + P.y * 0.021)));
"""

# The Perfect Mirror's glass (CRAFT, Beta 3): a MIRROR. Lit, metallic and smooth, so it reflects what Lumen / screen space / the sky give it;
# the emissive is only a faint sky held in the glass (so it never reads as a dead grey slab on Medium) and the sun's own glint.
# Beta 2's unlit blazing face read as a white light panel (critic 010).
PERFECT_MIRROR_HLSL = r"""
float2 P = UV * 2.0 - 1.0;
float Sky = saturate(0.5 - 0.5 * P.y);
float3 Held = lerp(float3(0.70, 0.78, 0.86), float3(0.36, 0.52, 0.74), Sky);
float Sweep = 0.5 + 0.5 * sin(P.x * 1.6 + P.y * 0.9 - Clock * 0.18);
float Glint = pow(saturate(1.0 - length((P - float2(0.18 * sin(Clock * 0.2), 0.05)) * float2(1.0, 1.6))), 6.0);
return Strength * (Held * (0.05 + 0.02 * Sweep) + float3(1.0, 0.95, 0.82) * Glint * 0.6);
"""

# Spring pool (CRAFT, Beta 3): dark and deep in the middle, rings that move, small ripples near the camera only.
WATER_POOL_HLSL = r"""
float2 P = WorldPos.xy;
float Near = 1.0 - smoothstep(400.0, 2200.0, length(CamPos - WorldPos));
float2 Slope = 0;
float2 K; float Ph;
K = float2(0.071, 0.043); Ph = dot(P, K) - Clock * 1.9; Slope += K * cos(Ph) * 0.20;
K = float2(-0.052, 0.088); Ph = dot(P, K) - Clock * 2.4; Slope += K * cos(Ph) * 0.16;
K = float2(0.16, -0.13); Ph = dot(P, K) - Clock * 3.7; Slope += K * cos(Ph) * 0.07 * Near;
K = float2(-0.27, -0.21); Ph = dot(P, K) - Clock * 5.3; Slope += K * cos(Ph) * 0.035 * Near;
float2 C = P - Centre.xy; float R = length(C) + 0.01;
Slope += (C / R) * cos(R * 0.32 - Clock * 6.0) * 0.06 * exp(-R * 0.012);
Normal = normalize(float3(-Slope, 1.0));
Roughness = 0.035;
float Edge = saturate(length(P - Centre.xy) / 70.0);
return lerp(float3(0.006, 0.014, 0.018), float3(0.040, 0.052, 0.046), Edge * Edge);
"""

# Falling water: UV V runs downstream (Art/home: SM_Home_SpringBasin). Streaks race down it, the edges thin, white water at the foot.
WATERFALL_HLSL = r"""
float V = UV.y - Clock * 1.6;
float S = 0.5 + 0.5 * sin(UV.x * 21.0 + sin(V * 7.0) * 1.3) * sin(V * 19.0 + UV.x * 4.0);
float Streak = 0.5 + 0.5 * sin(UV.x * 37.0 + V * 3.0);
float Foam = smoothstep(2.8, 3.6, UV.y);
float Edge = 1.0 - pow(abs(UV.x * 2.0 - 1.0), 3.0);
Normal = normalize(float3((S - 0.5) * 0.6, (Streak - 0.5) * 0.3, 1.0));
Roughness = lerp(0.06, 0.35, Foam);
float3 Body = lerp(float3(0.10, 0.15, 0.17), float3(0.46, 0.55, 0.58), S * 0.6 + Streak * 0.25);
return lerp(Body * (0.6 + 0.4 * Edge), float3(0.72, 0.78, 0.80), Foam * 0.7);
"""

HOLLOW_FOLDER = "/Game/Materials/Hollow"

# Every build step runs through attempt(): one failure is logged here and in the build report, and the rest of the build carries on.
FAILURES = []


def attempt(label, fn, *args):
    import traceback
    import unreal

    try:
        fn(*args)
        return True
    except Exception as error:  # noqa: BLE001 - nothing may take the level build down
        FAILURES.append(f"{label}: {error}")
        unreal.log_error(f"materials_light: FAILED {label}: {error}\n{traceback.format_exc()}")
        return False


BEAM_VECTORS = ("BeamOrigin", "BeamAxis", "BeamU", "BeamV")
BEAM_SCALARS = {"BeamHalfWidth": 40.0, "BeamLength": 500.0, "BeamSpread": 0.0}


def _png(path, rgba, size=4):
    row = b"\x00" + bytes(rgba) * size

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n")
        out.write(chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)))
        out.write(chunk(b"IDAT", zlib.compress(row * size)))
        out.write(chunk(b"IEND", b""))


def main():
    import unreal

    edit = unreal.MaterialEditingLibrary
    assets = unreal.EditorAssetLibrary
    tools = unreal.AssetToolsHelpers.get_asset_tools()

    def open_material(name, folder=FOLDER):
        path = f"{folder}/{name}"
        if assets.does_asset_exist(path):
            # Something in C++ (a class default) may already hold this material. Wiping a held one crashes the whole editor
            # ("!IsRooted()"), so a held material is left as it is and this build goes into a scratch asset that finish() deletes.
            held = unreal.find_object(None, f"{path}.{name}") is not None
            if held and name not in built:
                unreal.log_warning(f"materials_light: {path} is already loaded by the game's code, so it is NOT rebuilt this run.")
                scratch = f"Z_Skip_{name}"
                if assets.does_asset_exist(f"{folder}/{scratch}"):
                    assets.delete_asset(f"{folder}/{scratch}")
                material = tools.create_asset(scratch, folder, unreal.Material, unreal.MaterialFactoryNew())
                if material is None:
                    raise RuntimeError(f"could not create scratch for {path}")
                return material
            material = assets.load_asset(path)
            edit.delete_all_material_expressions(material)
        else:
            material = tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
        if material is None:
            raise RuntimeError(f"could not create {path}")
        return material

    built = set()

    def finish(material):
        edit.recompile_material(material)
        name = material.get_name()
        if name.startswith("Z_Skip_"):
            assets.delete_loaded_asset(material)
            return
        built.add(name)
        assets.save_loaded_asset(material, False)
        unreal.log(f"materials_light: built {material.get_path_name()}")

    def node(material, cls, x, y, **props):
        made = edit.create_material_expression(material, cls, x, y)
        for key, value in props.items():
            made.set_editor_property(key, value)
        return made

    def link(a, a_out, b, b_in):
        if not edit.connect_material_expressions(a, a_out, b, b_in):
            raise RuntimeError(f"could not connect {a.get_name()}.{a_out} to {b.get_name()}.{b_in}")

    def emit(expression, material, prop=unreal.MaterialProperty.MP_EMISSIVE_COLOR, output=""):
        if not edit.connect_material_property(expression, output, prop):
            raise RuntimeError(f"could not connect {expression.get_name()} to {prop}")

    def custom(material, title, code, inputs, extra=()):
        """inputs: list of (name, expression, output name). extra: list of (name, output type)."""
        made = node(material, unreal.MaterialExpressionCustom, -300, 0,
                    code=code.strip(), description=title,
                    output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        pins = []
        for name, _, _ in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        made.set_editor_property("inputs", pins)
        more = []
        for name, kind in extra:
            out = unreal.CustomOutput()
            out.set_editor_property("output_name", name)
            out.set_editor_property("output_type", kind)
            more.append(out)
        if more:
            made.set_editor_property("additional_outputs", more)
        for name, source, output in inputs:
            link(source, output, made, name)
        return made

    def scalar(material, name, value, y):
        return node(material, unreal.MaterialExpressionScalarParameter, -800, y, parameter_name=name, default_value=value)

    def vector(material, name, value, y):
        return node(material, unreal.MaterialExpressionVectorParameter, -800, y, parameter_name=name,
                    default_value=unreal.LinearColor(*value))

    def near_position(material, cls, y):
        # The cave is metres across, so dropping large-world precision costs nothing and keeps the HLSL plain.
        position = node(material, cls, -1100, y)
        plain = node(material, unreal.MaterialExpressionTruncateLWC, -900, y)
        link(position, "", plain, "")
        return plain

    def additive(material, instanced):
        material.set_editor_property("material_domain", unreal.MaterialDomain.MD_SURFACE)
        material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
        material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
        material.set_editor_property("two_sided", True)
        material.set_editor_property("use_translucency_vertex_fog", False)
        if instanced:
            edit.set_base_material_usage(material, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)

    # A placeholder for the section map. Its settings fix the sampler type the real one must match (linear colour).
    def placeholder_map():
        path = f"{FOLDER}/T_DNI_BeamMapDefault"
        if not assets.does_asset_exist(path):
            source = os.path.join(tempfile.gettempdir(), "T_DNI_BeamMapDefault.png")
            _png(source, (0, 255, 255, 255))
            task = unreal.AssetImportTask()
            for key, value in (("filename", source), ("destination_path", FOLDER), ("destination_name", "T_DNI_BeamMapDefault"),
                               ("automated", True), ("replace_existing", True), ("save", False)):
                task.set_editor_property(key, value)
            tools.import_asset_tasks([task])
        texture = assets.load_asset(path)
        if texture is None:
            raise RuntimeError(f"could not import {path}")
        texture.set_editor_property("srgb", False)
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
        texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        assets.save_loaded_asset(texture, False)
        return texture

    def beam_inputs(material, texture):
        world = near_position(material, unreal.MaterialExpressionWorldPosition, -500)
        pins = [("WorldPos", world, "")]
        y = -300
        for name in BEAM_VECTORS:
            pins.append((name, vector(material, name, (1.0, 0.0, 0.0, 0.0), y), ""))
            y += 180
        for name, value in BEAM_SCALARS.items():
            pins.append((name, scalar(material, name, value, y), ""))
            y += 90
        pins.append(("BeamMap", node(material, unreal.MaterialExpressionTextureObjectParameter, -800, y,
                                     parameter_name="BeamMap", texture=texture,
                                     sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR), ""))
        return pins, y + 250

    if not assets.does_directory_exist(FOLDER):
        assets.make_directory(FOLDER)
    texture = placeholder_map()

    # Dusty shaft.
    shaft = open_material("M_DNI_BeamShaft")
    additive(shaft, instanced=False)
    shaft.set_editor_property("disable_depth_test", True)
    pins, y = beam_inputs(shaft, texture)
    pins += [
        ("CamPos", near_position(shaft, unreal.MaterialExpressionCameraPositionWS, -650), ""),
        ("SceneZ", node(shaft, unreal.MaterialExpressionSceneDepth, -800, y), ""),
        ("PixelZ", node(shaft, unreal.MaterialExpressionPixelDepth, -800, y + 120), ""),
        ("Clock", node(shaft, unreal.MaterialExpressionTime, -800, y + 220), ""),
        ("Side", node(shaft, unreal.MaterialExpressionTwoSidedSign, -800, y + 320), ""),
        ("BeamColour", vector(shaft, "BeamColour", (1.0, 0.76, 0.42, 1.0), y + 420), ""),
        ("Brightness", scalar(shaft, "Brightness", 0.0, y + 600), ""),
        ("Steps", scalar(shaft, "Steps", 20.0, y + 690), ""),
        ("FadeIn", scalar(shaft, "FadeIn", 1.0, y + 780), ""),
        ("NearFade", scalar(shaft, "NearFade", 70.0, y + 870), ""),
        ("Sharpness", scalar(shaft, "Sharpness", 0.3, y + 960), ""),
        ("Core", scalar(shaft, "Core", 1.0, y + 1050), ""),
        ("CoreColour", vector(shaft, "CoreColour", (1.0, 0.92, 0.76, 1.0), y + 1140), ""),
    ]
    emit(custom(shaft, "DNI beam shaft", SHAFT_HLSL, pins), shaft)
    finish(shaft)

    # Light function for the beam's spot lights.
    light = open_material("M_DNI_BeamLight")
    light.set_editor_property("material_domain", unreal.MaterialDomain.MD_LIGHT_FUNCTION)
    pins, y = beam_inputs(light, texture)
    pins += [("Caustic", scalar(light, "Caustic", 0.0, y), ""), ("Clock", node(light, unreal.MaterialExpressionTime, -800, y + 100), "")]
    emit(custom(light, "DNI beam light", LIGHT_HLSL, pins), light)
    finish(light)

    # Camera-facing sprites: motes and glow. Brightness arrives per instance.
    for name, code, colour, softness in (
            ("M_DNI_Dust", DUST_HLSL, (1.0, 0.84, 0.58, 1.0), 4.0),
            ("M_DNI_Glow", GLOW_HLSL, (1.0, 0.70, 0.36, 1.0), 45.0)):
        sprite = open_material(name)
        additive(sprite, instanced=True)
        strength = node(sprite, unreal.MaterialExpressionPerInstanceCustomData, -800, 0, data_index=0, const_default_value=0.0)
        fade = node(sprite, unreal.MaterialExpressionDepthFade, -800, 120, fade_distance_default=softness)
        faded = node(sprite, unreal.MaterialExpressionMultiply, -600, 40)
        link(strength, "", faded, "A")
        link(fade, "", faded, "B")
        emit(custom(sprite, name, code, [
            ("UV", node(sprite, unreal.MaterialExpressionTextureCoordinate, -800, 240), ""),
            ("Strength", faded, ""),
            ("Colour", vector(sprite, "Colour", colour, 340), ""),
        ]), sprite)
        finish(sprite)

    attempt("cave materials", cave_materials, locals())

    # The sun's disc, seen up the shaft.
    sun = open_material("M_DNI_Sun")
    additive(sun, instanced=False)
    emit(custom(sun, "DNI sun", SUN_HLSL, [
        ("UV", node(sun, unreal.MaterialExpressionTextureCoordinate, -800, 0), ""),
        ("Clock", node(sun, unreal.MaterialExpressionTime, -800, 100), ""),
        ("Strength", scalar(sun, "Strength", 60.0, 200), ""),
        ("Colour", vector(sun, "Colour", (1.0, 0.92, 0.76, 1.0), 300), "")]), sun)
    finish(sun)

    # Dazzled eyes, over the whole picture but under the HUD.
    glare = open_material("M_DNI_Glare")
    glare.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    glare.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_BEFORE_BLOOM)
    emit(custom(glare, "DNI glare", GLARE_HLSL, [
        ("Scene", node(glare, unreal.MaterialExpressionSceneTexture, -800, -200, scene_texture_id=unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0), "Color"),
        ("ToEye", node(glare, unreal.MaterialExpressionCameraVectorWS, -800, 0), ""),
        ("Exposure", node(glare, unreal.MaterialExpressionEyeAdaptation, -800, 100), ""),
        ("Amount", scalar(glare, "Amount", 0.0, 200), ""),
        ("Source", vector(glare, "Source", (0.0, 0.0, 1.0, 0.0), 300), "")]), glare)
    finish(glare)

    # One switch for every mirror at once: 1 where the graphics level has no real reflections.
    shared_path = f"{FOLDER}/MPC_DNI_Light"
    if not assets.does_asset_exist(shared_path):
        tools.create_asset("MPC_DNI_Light", FOLDER, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    shared = assets.load_asset(shared_path)
    ensure_light_collection(shared)
    assets.save_loaded_asset(shared, False)

    # Polished sheet metal. The nearest one shows a true picture (DNIReflections.cpp), the rest what Lumen gives them,
    # and on Low a painted cave.
    mirror = open_material("M_DNI_Mirror")
    blend = scalar(mirror, "PictureBlend", 0.0, 400)
    painted = node(mirror, unreal.MaterialExpressionCollectionParameter, -800, 500, collection=shared, parameter_name="PaintedReflection")
    where = near_position(mirror, unreal.MaterialExpressionWorldPosition, 600)
    memory = custom(mirror, "DNI painted cave", PAINTED_HLSL, [
        ("WorldPos", where, ""), ("Reflected", node(mirror, unreal.MaterialExpressionReflectionVectorWS, -800, 750), "")])
    glass = custom(mirror, "DNI mirror", """
float3 From = WorldPos - GlassCentre.xyz;
float2 At = float2(0.5 + dot(From, GlassRight.xyz), 0.5 - dot(From, GlassUp.xyz));
float3 Seen = Picture.SampleLevel(PictureSampler, saturate(At), 0).rgb;
// Metal under the picture goes dark as the picture comes in, or the cave would be reflected twice.
Metal = lerp(float3(0.90, 0.93, 0.95), 0.0, max(Blend, Painted));
return min(lerp(Memory * Painted, Seen, Blend) * float3(0.92, 0.95, 0.97), 400.0);
""", [
        ("WorldPos", where, ""), ("Memory", memory, ""), ("Blend", blend, ""), ("Painted", painted, ""),
        ("GlassCentre", vector(mirror, "GlassCentre", (0, 0, 0, 0), 900), ""),
        ("GlassRight", vector(mirror, "GlassRight", (0, 0.01, 0, 0), 1080), ""),
        ("GlassUp", vector(mirror, "GlassUp", (0, 0, 0.01, 0), 1260), ""),
        ("Picture", node(mirror, unreal.MaterialExpressionTextureObjectParameter, -800, 1440, parameter_name="Picture", texture=texture,
                         sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR), ""),
    ], [("Metal", unreal.CustomMaterialOutputType.CMOT_FLOAT3)])
    emit(glass, mirror, output="return")
    emit(glass, mirror, unreal.MaterialProperty.MP_BASE_COLOR, "Metal")
    emit(node(mirror, unreal.MaterialExpressionConstant, -400, 200, r=1.0), mirror, unreal.MaterialProperty.MP_METALLIC)
    emit(node(mirror, unreal.MaterialExpressionConstant, -400, 300, r=0.03), mirror, unreal.MaterialProperty.MP_ROUGHNESS)
    finish(mirror)

    attempt("hollow materials", hollow_materials, locals())
    attempt("optic materials", optic_materials, dict(locals(), attempt=attempt))
    if FAILURES:
        unreal.log_error("materials_light: " + str(len(FAILURES)) + " step(s) failed: " + "; ".join(FAILURES))


def cave_texture(name, kind):
    """Imports a texture itself, so this script does not depend on what ran before it."""
    import unreal

    path = f"/Game/Textures/{name}"
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        task = unreal.AssetImportTask()
        source = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Art", "textures", name + ".png")
        for key, value in (("filename", source), ("destination_path", "/Game/Textures"), ("destination_name", name),
                           ("automated", True), ("replace_existing", True), ("save", False)):
            task.set_editor_property(key, value)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.EditorAssetLibrary.load_asset(path)
    if texture is None:
        raise RuntimeError(f"could not import {path}")
    texture.set_editor_property("srgb", kind == "COLOR")
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP if kind == "NORMAL"
                                else unreal.TextureCompressionSettings.TC_DEFAULT)
    unreal.EditorAssetLibrary.save_loaded_asset(texture, False)
    return texture


def cave_materials(kit):
    """Rock and earth in one world-aligned material, dark water, glow-worms."""
    import unreal

    P = unreal.MaterialProperty
    F3, F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT3, unreal.CustomMaterialOutputType.CMOT_FLOAT1
    kinds = unreal.MaterialSamplerType
    node, link, emit, custom, finish = (kit[k] for k in ("node", "link", "emit", "custom", "finish"))
    folder = "/Game/Materials/Cave"
    if not unreal.EditorAssetLibrary.does_directory_exist(folder):
        unreal.EditorAssetLibrary.make_directory(folder)

    def constant(material, value, y):
        return node(material, unreal.MaterialExpressionConstant, -400, y, r=value)

    rock = kit["open_material"]("M_Cavern", folder)
    rock.set_editor_property("tangent_space_normal", False)
    kit["edit"].set_base_material_usage(rock, unreal.MaterialUsage.MATUSAGE_NANITE)
    position = kit["near_position"](rock, unreal.MaterialExpressionWorldPosition, -700)

    def plane(axes, size, y):
        mask = node(rock, unreal.MaterialExpressionComponentMask, -1700, y, r="x" in axes, g="y" in axes, b="z" in axes, a=False)
        scale = node(rock, unreal.MaterialExpressionMultiply, -1550, y, const_b=1.0 / size)
        link(position, "", mask, "")
        link(mask, "", scale, "A")
        return scale

    def sample(texture, where, kind, y):
        made = node(rock, unreal.MaterialExpressionTextureSample, -1300, y, texture=texture, sampler_type=kind,
                    sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
        link(where, "", made, "")
        return made

    base, bump = cave_texture("T_Cavern_M", "LINEAR"), cave_texture("T_Cavern_N", "NORMAL")
    dirt = cave_texture("T_Earth_BC", "COLOR")
    pins = [("WorldPos", position, ""),
            ("Normal", node(rock, unreal.MaterialExpressionVertexNormalWS, -900, -500), "")]
    paint = node(rock, unreal.MaterialExpressionVertexColor, -900, -350)
    joined = node(rock, unreal.MaterialExpressionAppendVector, -700, -350)
    link(paint, "", joined, "A")
    link(paint, "A", joined, "B")
    pins.append(("Paint", joined, ""))
    y = 0
    for axis, axes in (("X", "yz"), ("Y", "xz"), ("Z", "xy")):
        where = plane(axes, 420.0, y)
        pins.append((f"Rock{axis}", sample(base, where, kinds.SAMPLERTYPE_LINEAR_COLOR, y), "RGB"))
        normal = sample(bump, where, kinds.SAMPLERTYPE_NORMAL, y + 200)
        # Normal samples arrive as -1..1. The shader wants 0..1 for all its inputs.
        packed = node(rock, unreal.MaterialExpressionMultiply, -1050, y + 200, const_b=0.5)
        shifted = node(rock, unreal.MaterialExpressionAdd, -950, y + 200, const_b=0.5)
        link(normal, "RGB", packed, "A")
        link(packed, "", shifted, "A")
        pins.append((f"Norm{axis}", shifted, ""))
        y += 450
    pins.append(("DirtZ", sample(dirt, plane("xy", 560.0, y), kinds.SAMPLERTYPE_COLOR, y), "RGB"))
    skin = custom(rock, "DNI cavern", CAVERN_HLSL, pins, [("Roughness", F1), ("Occlusion", F1), ("WorldNormal", F3)])
    emit(skin, rock, P.MP_BASE_COLOR, "return")
    emit(skin, rock, P.MP_ROUGHNESS, "Roughness")
    emit(skin, rock, P.MP_AMBIENT_OCCLUSION, "Occlusion")
    emit(skin, rock, P.MP_NORMAL, "WorldNormal")
    finish(rock)

    # Dark, opaque and slowly moving: cheap, and Lumen can mirror the glow in it.
    water = kit["open_material"]("M_Water", folder)
    water.set_editor_property("tangent_space_normal", False)
    flow = custom(water, "DNI river", WATER_HLSL, [
        ("WorldPos", kit["near_position"](water, unreal.MaterialExpressionWorldPosition, 0), ""),
        ("CamPos", kit["near_position"](water, unreal.MaterialExpressionCameraPositionWS, 150), ""),
        ("Clock", node(water, unreal.MaterialExpressionTime, -900, 300), "")], [("Normal", F3), ("Roughness", F1)])
    emit(flow, water, P.MP_BASE_COLOR, "return")
    emit(flow, water, P.MP_NORMAL, "Normal")
    emit(flow, water, P.MP_ROUGHNESS, "Roughness")
    emit(constant(water, 0.7, 300), water, P.MP_SPECULAR)
    finish(water)

    worms = kit["open_material"]("M_Glow", folder)
    worms.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    emit(node(worms, unreal.MaterialExpressionVectorParameter, -400, 0, parameter_name="Colour",
              default_value=unreal.LinearColor(0.10, 0.24, 0.27, 1)), worms)
    finish(worms)


# Shared switches and anchors, written at run time by ADNILightingRig (beam, Sunspot) and BUILDER's overlay (grid, home zone).
LIGHT_SCALARS = {"PaintedReflection": 0.0, "GridOn": 0.0, "GridRadius": 900.0}
LIGHT_VECTORS = {
    "GridCentre": (0.0, 0.0, 0.0, 0.0),
    "HomeMin": (0.0, 0.0, 0.0, 0.0), "HomeMax": (0.0, 0.0, 0.0, 0.0),       # xy, cm. Equal = no zone.
    "SunspotCentre": (1550.0, 2150.0, 0.0, 0.0), "SunspotRadii": (160.0, 85.0, 0.0, 0.0),
    "BeamPoint": (1550.0, 2150.0, 0.0, 0.0), "BeamDir": (0.8660254, 0.0, -0.5, 0.0),
}


def ensure_light_collection(shared):
    """Adds any missing parameter to MPC_DNI_Light. Existing ones keep their values."""
    import unreal

    have_s = {str(p.get_editor_property("parameter_name")) for p in shared.get_editor_property("scalar_parameters")}
    have_v = {str(p.get_editor_property("parameter_name")) for p in shared.get_editor_property("vector_parameters")}
    scalars, vectors = list(shared.get_editor_property("scalar_parameters")), list(shared.get_editor_property("vector_parameters"))
    for name, value in LIGHT_SCALARS.items():
        if name not in have_s:
            entry = unreal.CollectionScalarParameter()
            entry.set_editor_property("parameter_name", name)
            entry.set_editor_property("default_value", value)
            scalars.append(entry)
    for name, value in LIGHT_VECTORS.items():
        if name not in have_v:
            entry = unreal.CollectionVectorParameter()
            entry.set_editor_property("parameter_name", name)
            entry.set_editor_property("default_value", unreal.LinearColor(*value))
            vectors.append(entry)
    shared.set_editor_property("scalar_parameters", scalars)
    shared.set_editor_property("vector_parameters", vectors)


def hollow_materials(kit):
    """Beta 2's cosy cave: M_Hollow_Rock, M_Hollow_Floor, M_Hollow_Crystal, M_Hollow_Glowcap, M_Hollow_Lantern."""
    import unreal

    P = unreal.MaterialProperty
    F3, F1 = unreal.CustomMaterialOutputType.CMOT_FLOAT3, unreal.CustomMaterialOutputType.CMOT_FLOAT1
    kinds = unreal.MaterialSamplerType
    node, link, emit, custom, finish = (kit[k] for k in ("node", "link", "emit", "custom", "finish"))
    near = kit["near_position"]
    shared = kit["shared"]
    if not unreal.EditorAssetLibrary.does_directory_exist(HOLLOW_FOLDER):
        unreal.EditorAssetLibrary.make_directory(HOLLOW_FOLDER)

    def constant(material, value, y):
        return node(material, unreal.MaterialExpressionConstant, -400, y, r=value)

    def tri_planar(material, position, base, bump, dirt, hlsl, title):
        def plane(axes, size, y):
            mask = node(material, unreal.MaterialExpressionComponentMask, -1700, y, r="x" in axes, g="y" in axes, b="z" in axes, a=False)
            scale = node(material, unreal.MaterialExpressionMultiply, -1550, y, const_b=1.0 / size)
            link(position, "", mask, "")
            link(mask, "", scale, "A")
            return scale

        def sample(texture, where, kind, y):
            made = node(material, unreal.MaterialExpressionTextureSample, -1300, y, texture=texture, sampler_type=kind,
                        sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
            link(where, "", made, "")
            return made

        pins = [("WorldPos", position, ""), ("Normal", node(material, unreal.MaterialExpressionVertexNormalWS, -900, -500), "")]
        paint = node(material, unreal.MaterialExpressionVertexColor, -900, -350)
        joined = node(material, unreal.MaterialExpressionAppendVector, -700, -350)
        link(paint, "", joined, "A")
        link(paint, "A", joined, "B")
        pins.append(("Paint", joined, ""))
        y = 0
        for axis, axes in (("X", "yz"), ("Y", "xz"), ("Z", "xy")):
            where = plane(axes, 900.0, y)
            pins.append((f"Rock{axis}", sample(base, where, kinds.SAMPLERTYPE_LINEAR_COLOR, y), "RGB"))
            normal = sample(bump, where, kinds.SAMPLERTYPE_NORMAL, y + 200)
            packed = node(material, unreal.MaterialExpressionMultiply, -1050, y + 200, const_b=0.5)
            shifted = node(material, unreal.MaterialExpressionAdd, -950, y + 200, const_b=0.5)
            link(normal, "RGB", packed, "A")
            link(packed, "", shifted, "A")
            pins.append((f"Norm{axis}", shifted, ""))
            y += 450
        pins.append(("DirtZ", sample(dirt, plane("xy", 560.0, y), kinds.SAMPLERTYPE_COLOR, y), "RGB"))
        return pins

    base, bump = cave_texture("T_Cavern_M", "LINEAR"), cave_texture("T_Cavern_N", "NORMAL")
    dirt = cave_texture("T_Earth_BC", "COLOR")

    def scalar_node(material, name, value, y):
        return node(material, unreal.MaterialExpressionScalarParameter, -800, y, parameter_name=name, default_value=value)

    def collection(material, name, y, vector=False):
        return node(material, unreal.MaterialExpressionCollectionParameter, -800, y, collection=shared, parameter_name=name)

    # Crystal, glowcap, lantern: surface materials with emissive from HLSL.
    def glow_surface(name, hlsl, extra_pins, extra_outputs=()):
        material = kit["open_material"](name, HOLLOW_FOLDER)
        material.set_editor_property("tangent_space_normal", False)
        pins = [("WorldPos", near(material, unreal.MaterialExpressionWorldPosition, -700), ""),
                ("CamPos", near(material, unreal.MaterialExpressionCameraPositionWS, -550), ""),
                ("Normal", node(material, unreal.MaterialExpressionVertexNormalWS, -900, -420), ""),
                ("Clock", node(material, unreal.MaterialExpressionTime, -900, -300), "")]
        pins += extra_pins(material)
        skin = custom(material, name, hlsl, pins, [("Roughness", F1), ("Emissive", F3)])
        emit(skin, material, P.MP_BASE_COLOR, "return")
        emit(skin, material, P.MP_ROUGHNESS, "Roughness")
        emit(skin, material, P.MP_EMISSIVE_COLOR, "Emissive")
        finish(material)

    def _rock():
        # Rock
        rock = kit["open_material"]("M_Hollow_Rock", HOLLOW_FOLDER)
        rock.set_editor_property("tangent_space_normal", False)
        kit["edit"].set_base_material_usage(rock, unreal.MaterialUsage.MATUSAGE_NANITE)
        pins = tri_planar(rock, near(rock, unreal.MaterialExpressionWorldPosition, -700), base, bump, dirt, HOLLOW_ROCK_HLSL, "DNI hollow rock")
        skin = custom(rock, "DNI hollow rock", HOLLOW_ROCK_HLSL, pins, [("Roughness", F1), ("Occlusion", F1), ("WorldNormal", F3)])
        emit(skin, rock, P.MP_BASE_COLOR, "return")
        emit(skin, rock, P.MP_ROUGHNESS, "Roughness")
        emit(skin, rock, P.MP_AMBIENT_OCCLUSION, "Occlusion")
        emit(skin, rock, P.MP_NORMAL, "WorldNormal")
        finish(rock)

    attempt("rock", _rock)

    def _floor():
        # Floor: needs only the earth grain, the MPC anchors and the vertex colour is not used.
        floor = kit["open_material"]("M_Hollow_Floor", HOLLOW_FOLDER)
        floor.set_editor_property("tangent_space_normal", False)
        where = near(floor, unreal.MaterialExpressionWorldPosition, -700)
        mask = node(floor, unreal.MaterialExpressionComponentMask, -1700, 700, r=True, g=True, b=False, a=False)
        scale = node(floor, unreal.MaterialExpressionMultiply, -1550, 700, const_b=1.0 / 560.0)
        link(where, "", mask, "")
        link(mask, "", scale, "A")
        grain = node(floor, unreal.MaterialExpressionTextureSample, -1300, 700, texture=dirt, sampler_type=kinds.SAMPLERTYPE_COLOR,
                     sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
        link(scale, "", grain, "")
        paint = node(floor, unreal.MaterialExpressionVertexColor, -900, -350)
        joined = node(floor, unreal.MaterialExpressionAppendVector, -700, -350)
        link(paint, "", joined, "A")
        link(paint, "A", joined, "B")
        pins = [("WorldPos", where, ""), ("Normal", node(floor, unreal.MaterialExpressionVertexNormalWS, -900, -500), ""),
                ("DirtZ", grain, "RGB"), ("Paint", joined, "")]
        y = 0
        for name in ("GridOn", "GridRadius"):
            pins.append((name, collection(floor, name, y), ""))
            y += 120
        for name in ("GridCentre", "HomeMin", "HomeMax", "SunspotCentre", "SunspotRadii"):
            pins.append((name, collection(floor, name, y), ""))
            y += 120
        skin = custom(floor, "DNI hollow floor", HOLLOW_FLOOR_HLSL, pins,
                      [("Roughness", F1), ("Occlusion", F1), ("Emissive", F3), ("WorldNormal", F3)])
        emit(skin, floor, P.MP_BASE_COLOR, "return")
        emit(skin, floor, P.MP_ROUGHNESS, "Roughness")
        emit(skin, floor, P.MP_AMBIENT_OCCLUSION, "Occlusion")
        emit(skin, floor, P.MP_EMISSIVE_COLOR, "Emissive")
        emit(skin, floor, P.MP_NORMAL, "WorldNormal")
        finish(floor)


    attempt("floor", _floor)

    def _guide_box():
        # The tutorial's green placement box (PROGRESSION's ADNIGuideBox): translucent, unlit, a soft pulse, visible on dark stone from 10 m.
        guide = kit["open_material"]("M_GuideBox", "/Game/Materials")
        guide.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        guide.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
        guide.set_editor_property("two_sided", True)
        colour = node(guide, unreal.MaterialExpressionVectorParameter, -800, 0, parameter_name="Color", default_value=unreal.LinearColor(0.25, 1.0, 0.35, 1.0))
        boost = node(guide, unreal.MaterialExpressionMultiply, -500, 0, const_b=2.2)
        link(colour, "", boost, "A")
        emit(boost, guide)
        clock = node(guide, unreal.MaterialExpressionTime, -800, 200)
        wave = node(guide, unreal.MaterialExpressionSine, -600, 200)
        link(clock, "", wave, "")
        soft = node(guide, unreal.MaterialExpressionMultiply, -400, 200, const_b=0.06)
        link(wave, "", soft, "A")
        alpha = node(guide, unreal.MaterialExpressionAdd, -200, 200, const_b=0.42)
        link(soft, "", alpha, "A")
        emit(alpha, guide, unreal.MaterialProperty.MP_OPACITY)
        finish(guide)

    attempt("guide box", _guide_box)

    def _sky():
        # The sky beyond the portal: an unlit picture (HOME's T_HomeSky_BC, set on the material by name) times a brightness, so it blazes against the dim cave.
        sky = kit["open_material"]("M_HomeSky", HOLLOW_FOLDER)
        sky.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
        sky.set_editor_property("two_sided", True)
        picture = node(sky, unreal.MaterialExpressionTextureSampleParameter2D, -700, 0, parameter_name="Sky")
        path = "/Game/Textures/T_HomeSky_BC"
        if not unreal.EditorAssetLibrary.does_asset_exist(path):
            # build_level imports textures after this script, so bring HOME's picture in here if it is on disk.
            source = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Art", "export", "home", "textures", "T_HomeSky_BC.png")
            if os.path.exists(source):
                task = unreal.AssetImportTask()
                for key, value in (("filename", source), ("destination_path", "/Game/Textures"), ("destination_name", "T_HomeSky_BC"),
                                   ("automated", True), ("replace_existing", True), ("save", True)):
                    task.set_editor_property(key, value)
                unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            picture.set_editor_property("texture", unreal.EditorAssetLibrary.load_asset(path))
        lift = node(sky, unreal.MaterialExpressionMultiply, -400, 0)
        link(picture, "RGB", lift, "A")
        link(scalar_node(sky, "Brightness", 6.0, 200), "", lift, "B")
        emit(lift, sky)
        finish(sky)

    attempt("sky", _sky)

    attempt("glow surface", lambda: glow_surface("M_Hollow_Crystal", CRYSTAL_HLSL, lambda m: [
        ("BeamPoint", collection(m, "BeamPoint", 0), ""), ("BeamDir", collection(m, "BeamDir", 120), "")]))
    attempt("glow surface", lambda: glow_surface("M_Hollow_Glowcap", GLOWCAP_HLSL, lambda m: [("Strength", scalar_node(m, "Strength", 2.2, 0), "")]))
    attempt("glow surface", lambda: glow_surface("M_Hollow_Lantern", LANTERN_HLSL, lambda m: [
        ("Strength", scalar_node(m, "Strength", 6.0, 0), ""), ("Phase", scalar_node(m, "Phase", 0.0, 100), "")]))


DIFFUSE_GLOW_HLSL = r"""
// A soft square of light on the floor with a crisp outline: the diffuser's footprint. Cells = side length in 100 cm cells.
float2 P = UV * 2.0 - 1.0;
float Box = max(abs(P.x), abs(P.y));
float Line = 0.04 / max(Cells, 1.0) * 2.0;
float Fill = 1.0 - smoothstep(0.55, 1.0, Box);
float Outline = (1.0 - smoothstep(1.0 - Line * 2.0, 1.0 - Line, Box)) * 0.0 + smoothstep(1.0 - Line * 2.0, 1.0 - Line, Box) * (1.0 - smoothstep(1.0 - Line * 0.3, 1.0, Box));
float Dust = 0.9 + 0.1 * sin(Clock * 0.8 + P.x * 9.0 + P.y * 7.0);
return Colour.rgb * (Strength * (Fill * 0.30 * Dust + Outline * 0.9) * step(Box, 1.0));
"""

RING_HLSL = r"""
// An unlit ring: lands round a patch, or marks a bed or machine the beam is feeding.
float D = length(UV - 0.5) * 2.0;
float Ring = smoothstep(0.80, 0.90, D) * (1.0 - smoothstep(0.93, 1.0, D));
float Soft = exp(-pow((D - 0.9) / 0.14, 2.0)) * 0.35;
return Colour.rgb * (Strength * (Ring + Soft));
"""


def optic_materials(kit):
    """What OPTICS' parts look for in /Game/Materials/Light: M_DNI_Glass, M_DNI_Frost, M_DNI_DiffuseGlow, M_DNI_Ring."""
    import unreal

    P = unreal.MaterialProperty
    node, link, emit, custom, finish = (kit[k] for k in ("node", "link", "emit", "custom", "finish"))
    scalar, vector, additive, open_material = kit["scalar"], kit["vector"], kit["additive"], kit["open_material"]

    def constant(material, value, y):
        return node(material, unreal.MaterialExpressionConstant, -400, y, r=value)

    def build_glass():
        glass = open_material("M_DNI_Glass")
        glass.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        glass.set_editor_property("two_sided", True)
        emit(node(glass, unreal.MaterialExpressionConstant3Vector, -600, 0, constant=unreal.LinearColor(0.55, 0.78, 0.86, 1)), glass, P.MP_BASE_COLOR)
        emit(constant(glass, 0.16, 100), glass, P.MP_OPACITY)
        emit(constant(glass, 0.05, 200), glass, P.MP_ROUGHNESS)
        emit(constant(glass, 0.9, 300), glass, P.MP_SPECULAR)
        finish(glass)

    def build_frost():
        frost = open_material("M_DNI_Frost")
        frost.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        frost.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
        frost.set_editor_property("two_sided", True)
        out = custom(frost, "DNI frost", """
float3 V = normalize(CamPos - WorldPos);
float3 N = normalize(Normal);
float Rim = pow(1.0 - saturate(dot(N, V)), 2.0);
float3 Milk = float3(0.62, 0.70, 0.76);
float3 Warm = float3(1.0, 0.80, 0.50);
Alpha = saturate(0.55 + 0.3 * Rim + 0.15 * Glow);
return lerp(Milk, Warm, saturate(Glow)) * (0.12 + Glow * 3.2 + Rim * 0.25);
""", [("WorldPos", kit["near_position"](frost, unreal.MaterialExpressionWorldPosition, -700), ""),
      ("CamPos", kit["near_position"](frost, unreal.MaterialExpressionCameraPositionWS, -550), ""),
      ("Normal", node(frost, unreal.MaterialExpressionVertexNormalWS, -900, -420), ""),
      ("Glow", scalar(frost, "Glow", 0.0, 0), "")], [("Alpha", unreal.CustomMaterialOutputType.CMOT_FLOAT1)])
        emit(out, frost, P.MP_EMISSIVE_COLOR, "return")
        emit(out, frost, P.MP_OPACITY, "Alpha")
        finish(frost)

    def build_sprite(name, hlsl, extra):
        material = open_material(name)
        additive(material, instanced=False)
        pins = [("UV", node(material, unreal.MaterialExpressionTextureCoordinate, -800, 0), ""),
                ("Clock", node(material, unreal.MaterialExpressionTime, -800, 100), ""),
                ("Strength", scalar(material, "Strength", 1.0, 200), ""),
                ("Colour", vector(material, "Colour", (1.0, 0.82, 0.5, 1.0), 300), "")]
        pins += extra(material)
        emit(custom(material, name, hlsl, pins), material)
        finish(material)

    def build_tube():
        tube = open_material("M_DNI_BeamTube")
        additive(tube, instanced=False)
        pins = [("WorldPos", kit["near_position"](tube, unreal.MaterialExpressionWorldPosition, -700), ""),
                ("CamPos", kit["near_position"](tube, unreal.MaterialExpressionCameraPositionWS, -550), ""),
                ("Normal", node(tube, unreal.MaterialExpressionVertexNormalWS, -900, -420), ""),
                ("Clock", node(tube, unreal.MaterialExpressionTime, -900, -300), ""),
                ("Start", vector(tube, "Start", (0, 0, 0, 0), 0), ""), ("Dir", vector(tube, "Dir", (1, 0, 0, 0), 120), ""),
                ("Length", scalar(tube, "Length", 1000.0, 240), ""), ("Strength", scalar(tube, "Strength", 1.0, 330), "")]
        emit(custom(tube, "DNI beam tube", BEAM_TUBE_HLSL, pins), tube)
        finish(tube)

    def build_puddle():
        puddle = open_material("M_Hollow_Puddle", "/Game/Materials/Hollow")
        puddle.set_editor_property("tangent_space_normal", False)
        out = custom(puddle, "DNI puddle", PUDDLE_HLSL, [
            ("WorldPos", kit["near_position"](puddle, unreal.MaterialExpressionWorldPosition, 0), ""),
            ("CamPos", kit["near_position"](puddle, unreal.MaterialExpressionCameraPositionWS, 150), ""),
            ("Clock", node(puddle, unreal.MaterialExpressionTime, -900, 300), "")],
            [("Normal", unreal.CustomMaterialOutputType.CMOT_FLOAT3), ("Roughness", unreal.CustomMaterialOutputType.CMOT_FLOAT1)])
        emit(out, puddle, P.MP_BASE_COLOR, "return")
        emit(out, puddle, P.MP_NORMAL, "Normal")
        emit(out, puddle, P.MP_ROUGHNESS, "Roughness")
        emit(constant(puddle, 0.8, 400), puddle, P.MP_SPECULAR)
        finish(puddle)

    def build_perfect():
        mirror = open_material("M_DNI_PerfectMirror")
        mirror.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
        out = custom(mirror, "DNI perfect mirror", PERFECT_MIRROR_HLSL, [
            ("UV", node(mirror, unreal.MaterialExpressionTextureCoordinate, -800, 0), ""),
            ("Clock", node(mirror, unreal.MaterialExpressionTime, -800, 100), ""),
            ("Strength", scalar(mirror, "Strength", 5.0, 200), "")])
        emit(out, mirror, P.MP_EMISSIVE_COLOR)
        emit(node(mirror, unreal.MaterialExpressionConstant3Vector, -600, 300, constant=unreal.LinearColor(0.93, 0.94, 0.96, 1)), mirror, P.MP_BASE_COLOR)
        emit(constant(mirror, 1.0, 400), mirror, P.MP_METALLIC)
        emit(constant(mirror, 0.035, 500), mirror, P.MP_ROUGHNESS)
        finish(mirror)

    def build_water():
        water = open_material("M_DNI_Water")
        water.set_editor_property("tangent_space_normal", False)
        out = custom(water, "DNI pool", WATER_POOL_HLSL, [
            ("WorldPos", kit["near_position"](water, unreal.MaterialExpressionWorldPosition, 0), ""),
            ("CamPos", kit["near_position"](water, unreal.MaterialExpressionCameraPositionWS, 150), ""),
            ("Centre", node(water, unreal.MaterialExpressionObjectPositionWS, -900, 450), ""),
            ("Clock", node(water, unreal.MaterialExpressionTime, -900, 300), "")],
            [("Normal", unreal.CustomMaterialOutputType.CMOT_FLOAT3), ("Roughness", unreal.CustomMaterialOutputType.CMOT_FLOAT1)])
        emit(out, water, P.MP_BASE_COLOR, "return")
        emit(out, water, P.MP_NORMAL, "Normal")
        emit(out, water, P.MP_ROUGHNESS, "Roughness")
        emit(constant(water, 0.8, 400), water, P.MP_SPECULAR)
        finish(water)

    def build_fall():
        fall = open_material("M_DNI_WaterFall")
        fall.set_editor_property("two_sided", True)
        out = custom(fall, "DNI waterfall", WATERFALL_HLSL, [
            ("UV", node(fall, unreal.MaterialExpressionTextureCoordinate, -800, 0), ""),
            ("Clock", node(fall, unreal.MaterialExpressionTime, -800, 100), "")],
            [("Normal", unreal.CustomMaterialOutputType.CMOT_FLOAT3), ("Roughness", unreal.CustomMaterialOutputType.CMOT_FLOAT1)])
        emit(out, fall, P.MP_BASE_COLOR, "return")
        emit(out, fall, P.MP_NORMAL, "Normal")
        emit(out, fall, P.MP_ROUGHNESS, "Roughness")
        emit(constant(fall, 0.7, 400), fall, P.MP_SPECULAR)
        finish(fall)

    kit["attempt"]("perfect mirror", build_perfect)
    kit["attempt"]("spring water", build_water)
    kit["attempt"]("falling water", build_fall)
    kit["attempt"]("puddle", build_puddle)
    kit["attempt"]("beam tube", build_tube)
    kit["attempt"]("optic glass", build_glass)
    kit["attempt"]("optic frost", build_frost)
    kit["attempt"]("optic diffuse glow", build_sprite, "M_DNI_DiffuseGlow", DIFFUSE_GLOW_HLSL, lambda m: [("Cells", scalar(m, "Cells", 2.0, 400), "")])
    kit["attempt"]("optic ring", build_sprite, "M_DNI_Ring", RING_HLSL, lambda m: [])


if __name__ == "__main__":
    main()
