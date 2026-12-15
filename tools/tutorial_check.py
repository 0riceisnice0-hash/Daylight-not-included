#!/usr/bin/env python3
"""Fails if a tutorial step waits on a counter/milestone that no source file ever fires.
Usage: python tools/tutorial_check.py [source_root]   (default: Source/DNI next to this script's project)
Names with a dot (Planted.Tomato) may be built in code, so the prefix ('Planted.') or the bare tail counts too."""
import json, os, re, sys
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
src = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, 'Source', 'DNI')
text = ''
for dp, _, fs in os.walk(src):
    for f in fs:
        if f.endswith(('.cpp', '.h')):
            text += open(os.path.join(dp, f), encoding='utf-8', errors='ignore').read() + '\n'
data = json.load(open(os.path.join(root, 'Content', 'Story', 'story.json'), encoding='utf-8'))
bad = 0
def fired(name):
    cands = [name]
    if '.' in name:
        cands.append(name.split('.')[0] + '.')
    return any(re.search(r'"' + re.escape(c) + r'|TEXT\("' + re.escape(c) + r'|\b' + re.escape(c) + r'\b', text) for c in cands)
for g in data['goals']:
    if not g.get('tutorial'):
        continue
    for key in ('done', 'skip'):
        t = g.get(key)
        if not t:
            continue
        kind, _, rest = t.partition(':')
        if kind not in ('count', 'milestone'):
            continue
        name = re.split(r'>=', rest)[0]
        ok = fired(name)
        print(('ok   ' if ok else 'NEVER'), g['id'], key, t)
        bad += 0 if ok else 1
print('FAILED: %d never-fired' % bad if bad else 'PASSED')
sys.exit(1 if bad else 0)
