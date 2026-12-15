p="b2a_edit.py"; s=open(p,encoding="utf8").read()
def r(a,b):
    global s
    assert s.count(a)==1,(s.count(a),a[:80]); s=s.replace(a,b)
r("constexpr double MarkerScale = 0.0032;","constexpr double MarkerScale = 0.004;")
r("about 30 pixels at 1080p","about 37 pixels at 1080p")
r('''	const double Distance = FVector::Dist(Eye, GetActorLocation());
	const double Scale =''','''	const ADNICropBed* Bed = Cast<ADNICropBed>(GetOwner());
	// Measured to the bed, so that neighbours always agree on who shares with whom.
	const double Distance = FVector::Dist(Eye, Bed ? Bed->GetActorLocation() : GetActorLocation());
	const double Scale =''')
r('''	const ADNICropBed* Bed = Cast<ADNICropBed>(GetOwner());
	int32 Share = 1;''','''	int32 Share = 1;''')
r('''		Share = FMath::Clamp(FMath::CeilToInt32(2.1 * MarkerWidth * Scale / Bed->Spacing), 1, Bed->GetSpotCount());
''','''		const double Needed = 2.1 * MarkerWidth * Scale / Bed->Spacing;
		Share = Needed <= 1.0 ? 1 : Needed <= 2.0 ? 2 : Needed <= 3.0 ? 3 : Bed->GetSpotCount();
''')
r('''sub(RC, "		Kick(0.9f);\\n", "		Kick(2.6f);\\n")
''','''sub(RC, "	if (bLit && !bWasFed)\\n	{\\n		Kick(0.9f);\\n		PlayAt(LightOnSound, GetActorLocation());\\n", """	WakeRest = FMath::Max(0.f, WakeRest - DeltaSeconds);
	if (bLit && !bWasFed)
	{
		// A wobbling beam must not set it off again and again.
		if (WakeRest <= 0.f)
		{
			Kick(2.6f);
			PlayAt(LightOnSound, GetActorLocation());
		}
		WakeRest = 1.5f;
""")
''')
r('''	float Wake = 0.f;          // 0 leaves folded in the dark .. 1 open to the light
''','''	float Wake = 0.f;          // 0 leaves folded in the dark .. 1 open to the light
	float WakeRest = 0.f;      // seconds until light may startle it again
''')
open(p,"w",encoding="utf8",newline="\n").write(s)
