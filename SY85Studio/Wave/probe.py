import zipfile, struct, json, sys, math, hashlib
from pathlib import Path

def inspect(d):
    if len(d)<1024 or not d.startswith(b'SY80 WAVE1'): raise ValueError('invalid WAVE1 header')
    count=int.from_bytes(d[31:34],'big')+1
    stop=1024+2*count
    if stop>len(d): raise ValueError('candidate sample range exceeds file')
    pcm=d[1024:stop]
    def roughness(order):
        x=struct.unpack(order+str(count)+'h',pcm)
        mean=sum(x)/count
        sd=math.sqrt(sum((v-mean)**2 for v in x)/count)
        return sum(abs(a-b) for a,b in zip(x,x[1:]))/max(1,count-1)/sd if sd else None
    return dict(sha256=hashlib.sha256(d).hexdigest(),candidate_count=count,root_candidate=d[18],payload_offset=1024,tail_bytes=len(d)-stop,tail_nonzero=sum(v!=0 for v in d[stop:]),roughness_be=roughness('>'),roughness_le=roughness('<'))

if __name__=='__main__':
    with zipfile.ZipFile(sys.argv[1]) as z:
        rows={n:inspect(z.read(n)) for n in z.namelist() if Path(n).suffix.lower() in ('.w01','.w02','.w03','.w04')}
    print(json.dumps(rows,indent=2))
