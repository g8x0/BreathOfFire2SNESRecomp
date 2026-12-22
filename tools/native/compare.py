#!/usr/bin/env python3
"""Compare two runs frame by frame: compare.py REFERENCE_DIR NEW_DIR, each holding <scenario>/hash.txt.

hash.txt is what BOF2_HASH_LOG writes (src/bof2_testtools.c): one line per frame with a hash of work RAM and whether
the game was at rest ("idle") or in the middle of its work ("busy") when the frame ended. Idle frames must match
exactly. A busy frame can be caught a few instructions apart in the two builds; it is counted, and must not last.
"""
import sys
from pathlib import Path
a,b=map(Path,sys.argv[1:3]); bad=0; tot=0
for d in sorted(p.parent for p in a.glob('*/hash.txt')):
    x=[l.split() for l in (d/'hash.txt').read_text().split('\n')[:-1]]; y=[l.split() for l in (b/d.name/'hash.txt').read_text().split('\n')[:-1]]
    n=min(len(x),len(y)); tot+=n
    df=[i for i in range(n) if x[i][1]!=y[i][1]]; idle=[i for i in df if x[i][2]=='idle' and y[i][2]=='idle']
    runs=[]
    for i in df:
        if runs and i==runs[-1][1]+1: runs[-1][1]=i
        else: runs.append([i,i])
    bad+=bool(idle) or len(x)!=len(y)
    print(f'{d.name:12} frames {len(x)}/{len(y)} idle {sum(r[2]=="idle" for r in x)} differ busy {len(df)-len(idle)} idle {len(idle)} longest {max([q-p+1 for p,q in runs],default=0)}', [f"{x[i][0]}:{x[i][3]}/{y[i][3]}" for i in idle[:5]])
print('IDENTICAL at every idle frame' if not bad else f'{bad} DIFFER', tot,'frames')
