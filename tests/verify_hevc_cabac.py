"""Independent integer interval encoder, not a duplicate decoder.
Both implementations use the normative H.265 probability tables.
No real slice syntax, trailing-bit conformance or pixel claim."""
import json
import pathlib
import random
import subprocess
import sys
probe=pathlib.Path(sys.argv[1]).resolve()
out=pathlib.Path(sys.argv[2]);out.mkdir(parents=True,exist_ok=True)
L=[list(map(int,line.split())) for line in """128 176 208 240
128 167 197 227
128 158 187 216
123 150 178 205
116 142 169 195
111 135 160 185
105 128 152 175
100 122 144 166
95 116 137 158
90 110 130 150
85 104 123 142
81 99 117 135
77 94 111 128
73 89 105 122
69 85 100 116
66 80 95 110
62 76 90 104
59 72 86 99
56 69 81 94
53 65 77 89
51 62 73 85
48 59 69 80
46 56 66 76
43 53 63 72
41 50 59 69
39 48 56 65
37 45 54 62
35 43 51 59
33 41 48 56
32 39 46 53
30 37 43 50
29 35 41 48
27 33 39 45
26 31 37 43
24 30 35 41
23 28 33 39
22 27 32 37
21 26 30 35
20 24 29 33
19 23 27 31
18 22 26 30
17 21 25 28
16 20 23 27
15 19 22 25
14 18 21 24
14 17 20 23
13 16 19 22
12 15 18 21
12 14 17 20
11 14 16 19
11 13 15 18
10 12 15 17
10 12 14 16
9 11 13 15
9 11 12 14
8 10 12 14
8 9 11 13
7 9 11 12
7 9 10 12
7 8 10 11
6 8 9 11
6 7 9 10
6 7 8 9
2 2 2 2""".splitlines()]
T=list(map(int,"0 0 1 2 2 4 4 5 6 7 8 9 9 11 11 12 13 13 15 15 16 16 18 18 19 19 21 21 22 22 23 24 24 25 26 26 27 27 28 29 29 30 30 30 31 32 32 33 33 33 34 34 35 35 35 36 36 36 37 37 37 38 38 63".split()))
def call(mode,inp):
    return subprocess.run([str(probe),mode],input=inp,text=True,capture_output=True,timeout=20)
def rows(q):return [list(map(int,x.split())) for x in q.stdout.splitlines()]
# Exhaustive initialization incl. negative QP clipping and floor division.
cases=[(v,q) for v in range(256) for q in range(-12,64)]
expected=[]
for v,q in cases:
    p=max(1,min(126,((v//16)*5-45)*max(0,min(51,q))//16+8*(v%16)-16))
    expected.append([abs(p-64) if p>=64 else 63-p,int(p>=64)])
q=call("init","".join(f"{v} {q}\n" for v,q in cases))
assert q.returncode==0 and rows(q)==expected,q.stderr
def encode(state,mps,ops):
    # At precision n, the valid code integers form [low,low+width).
    # Shift the entire interval on each renormalization/bypass.
    low,width,n=0,510,9
    trace=[]
    for op,bin in ops:
        done=0
        if op=="r":
            l=L[state][width//64-4]
            width-=l
            if bin!=mps:
                low+=width;width=l
                if state==0:mps^=1
                state=T[state]
            else:state=state+1 if state<62 else state
        elif op=="b":
            low=2*low+bin*width;n+=1
        else:
            width-=2
            if bin:
                low+=width;done=1
                trace.append([bin,state,mps,width,n,done])
                break
        if op!="b":
            while width<256:
                low*=2;width*=2;n+=1
        trace.append([bin,state,mps,width,n,done])
    assert done and 0<=low<2**n
    pad=(-n)%8
    raw=(low<<pad).to_bytes((n+pad)//8,"big")
    return raw,trace
rng=random.Random(265)
report=[]
for state in range(64):
    for mps in (0,1):
        for variant in range(3):
            ops=[("r",mps if variant==0 else 1-mps)]
            for j in range(96):
                op=rng.choice("rrrbbt")
                bin=0 if op=="t" else rng.randrange(2)
                ops.append((op,bin))
            ops.append(("t",1))
            raw,trace=encode(state,mps,ops)
            sequence="".join(o for o,_ in ops)
            q=call("decode",f"{state} {mps} {raw.hex()} {sequence}\n")
            assert q.returncode==0 and rows(q)==trace,(state,mps,variant,q.stderr,rows(q)[:3],trace[:3])
            report.append({"state":state,"mps":mps,"variant":variant,"bins":len(ops),"bytes":len(raw),"status":"PASS"})
# Explicit malformed initial offsets, exhaustion, missing/extra termination.
invalid=["0 0 ff00 t","0 0 ff80 t","0 0 00 t","0 0 0000 "+"b"*40+"t","0 0 0000 t","0 0 fe80 tb","64 0 fe80 t","0 2 fe80 t"]
for inp in invalid:
    q=call("decode",inp+"\n")
    assert q.returncode==1,(inp,q.stdout,q.stderr)
(out/"report.json").write_text(json.dumps({"initializations":len(cases),"streams":report,"invalid":len(invalid),"bins":sum(x["bins"] for x in report)},indent=2))
print(f"HEVC CABAC interval oracle: {len(cases)} initializations, {len(report)} streams, {sum(x['bins'] for x in report)} bins, {len(invalid)} rejected PASS")
