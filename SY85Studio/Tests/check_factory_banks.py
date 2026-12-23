"""Optional offline comparison of the two original user-owned factory ZIPs."""
import re, sys, zipfile
from collections import Counter
from pathlib import Path

def records(path):
    with zipfile.ZipFile(path) as z:
        data=z.read(next(n for n in z.namelist() if 'SYNTH_ALL' in n and n.endswith('.syx')))
    def frames(kind):
        return [m.group() for m in re.finditer(rb'\xf0\x43....'+b'LM  0065'+kind+rb'[^\xf7]*\xf7',data)]
    pf=frames(b'PF')
    vc=frames(b'VC')
    assert len(pf)==128 and len(vc)==252
    return pf,[v[105:113].decode().strip() for v in vc]

old,names=records(sys.argv[1])
restore,other=records(sys.argv[2])
assert names[64]==other[64]=='SP Space'
assert old[0][105:113]==restore[0][105:113]==b'CO Dream'
assert restore[0][159:163]==bytes([0,17,1,1])
counts=Counter()
matches=0
for a,b in zip(old,restore):
    for i in range(116,288,43):
        if b[i+1] in range(16,20):
            counts[b[i+1]]+=1
            if a[105:113]==b[105:113] and a[i:i+4]==bytes([0,b[i+1]-16])+b[i+2:i+4] and b[i]==0:
                matches+=1
            else:
                assert (a[105:113],b[105:113])==(b'CO Megin',b'CO Sabl2')
assert counts=={16:46,17:58,18:50,19:48} and matches==201
assert [(i,x,y) for i,(x,y) in enumerate(zip(names,other)) if x!=y]==[(247,'SE S&H','Rory')]
print("PASS 128 performances per archive, 201 matching flagged references, CO Dream B = SP Space")
