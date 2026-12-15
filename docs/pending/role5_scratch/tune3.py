import sys
DRY = "--apply" not in sys.argv
def ed(p,reps):
    s=open(p,encoding='utf-8',newline='').read(); crlf='\r\n' in s; s=s.replace('\r\n','\n')
    for a,b in reps:
        assert s.count(a)==1,(p,s.count(a),a[:70]); s=s.replace(a,b)
    if not DRY: open(p,'w',encoding='utf-8',newline='').write(s.replace('\n','\r\n') if crlf else s)
R='Source/DNI/Optics/DNILightingRig'; V='Source/DNI/Optics/DNIBeamVisuals'
ed(R+'.h',[
('ShapeLight = 0.22f','ShapeLight = 0.34f'),('FarPools = 1.f','FarPools = 2.2f'),
('float SkyIntensityLumen = 0.8f;','float SkyIntensityLumen = 0.1f;'),('float SkyIntensityNoLumen = 0.12f;','float SkyIntensityNoLumen = 0.015f;'),
('	UPROPERTY(EditAnywhere, Category = "Rig|Outside") FLinearColor OutsideSunColour','''	/** Brightens the sliver of sky without burning out the village. The sky light sees it too: lower its intensities to match. */
	UPROPERTY(EditAnywhere, Category = "Rig|Outside", meta = (ClampMin = 0)) float SkyBrightness = 8.f;
	UPROPERTY(EditAnywhere, Category = "Rig|Outside") FLinearColor OutsideSunColour''')])
ed(R+'.cpp',[
('	OutsideSun->SetLightColor(OutsideSunColour);\n','	OutsideSun->SetLightColor(OutsideSunColour);\n	Atmosphere->SetSkyLuminanceFactor(FLinearColor(SkyBrightness, SkyBrightness, SkyBrightness));\n'),
('	Fog->SetVolumetricFog(true);\n','	// The cave is fogged end to end, the sky behind the crack is not.\n	Fog->SetFogCutoffDistance(14000.f);\n	Fog->SetVolumetricFog(true);\n'),
('-750.0), 1900.f, 1.3f, Teal) };','-750.0), 1900.f, 1.3f, Teal),\n		MakePool(FVector(3000.0, 1700.0, 900.0), 1900.f, 0.8f, Blue),\n		MakePool(FVector(2500.0, -1500.0, 700.0), 1800.f, 0.7f, Violet) };')])
ed(V+'.h',[('AimedBoost = 1.35f','AimedBoost = 2.6f')])
ed(V+'.cpp',[('Leg.bAimed ? 340.f : 120.f','Leg.bAimed ? 260.f : 120.f'),
('GlowSprites.Add(FSprite{ Leg.Origin + Leg.Axis * 250.0, 420.f, Leg.Power.GetLuminance() * GlowScale * 0.5f });','GlowSprites.Add(FSprite{ Leg.Origin + Leg.Axis * 500.0, 300.f, Leg.Power.GetLuminance() * GlowScale * 0.2f });')])
ed('tools/materials_light.py',[('lerp(1.0, 0.22, smoothstep(0.35, 0.97, D.x))','lerp(1.0, 0.45, smoothstep(0.45, 0.99, D.x))')])
print('dry run ok' if DRY else 'applied')
