p="b2a_edit.py"; s=open(p,encoding="utf8").read()
for a,b in (("	const FVector At = Middle +","	const FVector Above = Middle +"),("(Eye - At).Rotation();\n	const FVector Across","(Eye - Above).Rotation();\n	const FVector Across"),("SetWorldLocationAndRotation(At + Across","SetWorldLocationAndRotation(Above + Across")):
    assert s.count(a)==1,a; s=s.replace(a,b)
open(p,"w",encoding="utf8",newline="\n").write(s)
