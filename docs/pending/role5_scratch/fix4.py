import sys
d=sys.argv[1]
def r(f,a,b):
    s=open(d+f,encoding='utf8').read(); assert s.count(a)==1,(a,s.count(a))
    open(d+f,'w',newline='\n',encoding='utf8').write(s.replace(a,b))
r('/DNIPlaytestRunner.cpp','''	return Plants[Index]->GetReceptorBounds().GetCenter();
''','''	// Where a person would aim: the leaves, low on a seedling, not the middle of its tall stake.
	FVector Centre = Plants[Index]->GetReceptorBounds().GetCenter();
	const double Leaves = Plants[Index]->GetActorLocation().Z + FMath::Lerp(16.0, 45.0, static_cast<double>(Plants[Index]->GetGrowth()));
	Centre.Z = FMath::Min(Centre.Z, Leaves);
	return Centre;
''')
