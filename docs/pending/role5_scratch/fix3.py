p="art3_edit.py"; s=open(p,encoding="utf8").read()
for a,b in (("pipe sockets at z=14 on","pipe sockets at z=7 on"),("(17, 2), (15.5, 3.2), (7, 4), (6, 6)]","(17, 1.2), (15.5, 2.2), (7, 2.6), (6, 3)]"),
("for k in range(6): a = math.radians(60 * k + 30); bolt(m, (13 * math.cos(a), 13 * math.sin(a), 3.2)","for k in range(4): a = math.radians(90 * k + 45); bolt(m, (13 * math.cos(a), 13 * math.sin(a), 2.2)"),
("[(6, 5), (8.4, 6), (8.4, 21)","[(6, 2), (8.4, 3), (8.4, 21)"),("np.array([0, 0, 14.])","np.array([0, 0, 7.])")):
    assert s.count(a)==1,a; s=s.replace(a,b)
open(p,"w",encoding="utf8",newline="\n").write(s)
