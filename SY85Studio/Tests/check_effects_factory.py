"""Optional evidence reproduction using the user's own SY85 factory dump ZIP.
Does not copy, extract, or ship factory patch data."""
import collections, hashlib, pathlib, sys, zipfile
source=pathlib.Path(sys.argv[1])
print("Input SHA256:",hashlib.sha256(source.read_bytes()).hexdigest())
with zipfile.ZipFile(source) as z:
    data=z.read("SY85_SYNTH_ALL.syx")
records=[b"\xf0"+part.split(b"\xf7")[0]+b"\xf7" for part in data.split(b"\xf0")[1:]]
records=[b for b in records if b[14:16] in (b"VC",b"PF")]
assert len(records)==380
counts=collections.Counter()
for b in records:
    assert len(b)==(240 if b[14:16]==b"VC" else 290)
    assert b[4]*128+b[5]==len(b)-8 and sum(b[6:-1])%128==0
    assert b[33]<=2 and max(b[34:36])<=90
    assert all(b[i]<=100 for i in (66,67,92,93,94,95))
    assert b[100]<=99 and b[101]<=99
    counts[b[14:16].decode()]+=1
print("Common FX ranges hold across",dict(counts))
fields=[(1,2,11,4,10),(1,3,15,4,4),(1,4,17,2,100),(23,1,7,4,100),(23,2,11,4,100)]
for a,p,rel,width,limit in fields:
    samples=[b[42+26*u:66+26*u] for b in records for u in range(2) if b[34+u]==a]
    assert len(samples)==(56 if a==1 else 26)
    assert all(not any(b[rel-width+1:rel]) and b[rel]<=limit for b in samples)
    print(f"Algorithm {a}, parameter {p+1}: {len(samples)} blocks, integer range {min(b[rel] for b in samples)}..{max(b[rel] for b in samples)}, all upper bytes zero")
print("Corroboration only; hardware differential capture still required.")
