#!/usr/bin/env python3
"""Zeigt Datenzugriffe und Aufrufe einer Spielfunktion in Reihenfolge: refs.py <Adresse oder Name> ... (im Projektordner)"""
import re,sys
sys.path.insert(0,"tools"); import make_function_map as m
d=open("work/disc/sys/main.dol","rb").read(); S=m.sections(d)
sym={};ds=[]
for l in open("work/dtk/symbols.txt"):
    x=re.match(r"(\S+) = \S+?:0x([0-9A-Fa-f]{8}); // type:(\w+)(?: size:0x([0-9A-Fa-f]+))?",l)
    if x: sym[int(x[2],16)]=(x[1],int(x[4] or "0",16),x[3])
def W(a,n):
    for b,w,c in S:
        if b<=a<b+4*len(w): return w[(a-b)//4:(a-b)//4+n]
def nm(a):
    if a in sym: return sym[a][0]
    k=[x for x in sym if x<=a<x+max(sym[x][1],1)]
    return f"{sym[k[0]][0]}+{a-k[0]:X}" if k else "?"
OP={14:"la",32:"lwz",33:"lwzu",34:"lbz",36:"stw",37:"stwu",38:"stb",40:"lhz",42:"lha",44:"sth",48:"lfs",50:"lfd",52:"stfs",54:"stfd",24:"la",56:"psq_l",60:"psq_st"}
def refs(a):
    n=sym[a][1]//4; hi={13:0x806E9A20,2:0x806ECF40}; out=[]
    for k,w in enumerate(W(a,n)):
        op,D,A,lo=w>>26,w>>21&31,w>>16&31,w&0xffff; s=(lo^0x8000)-0x8000
        if op==15 and A==0: hi[D]=lo<<16; continue
        if op==18: 
            t=w&0x3fffffc; t=t-0x4000000 if t&0x2000000 else t
            if w&1: out.append("bl "+sym.get(a+4*k+t,(hex(a+4*k+t),))[0])
            for r in list(hi):
                if r in (0,)+tuple(range(3,13)) and w&1: hi.pop(r)
            continue
        if op in OP and A in hi and (A or op==14 and 0):
            v=(hi[A]+s)&0xffffffff if op!=24 else hi[A]|lo
            if v>>28 in (8,12) : out.append(f"{OP[op]} {v:08X} {nm(v)}")
            if op in(14,): hi[D]=v
            continue
        if op in(14,32,34,40,31,21) and D in hi and D not in(13,2) and op!=31: hi.pop(D)
    return out
if __name__=="__main__":
    byname={v[0]:k for k,v in sym.items()}
    for x in sys.argv[1:]:
        a=byname.get(x) or int(x,16); print(f"== {a:08X} {nm(a)} size {sym[a][1]:X}"); print("   "+" | ".join(refs(a)))
