"""No audio or individual event data written to disk. Run from the project root."""
import csv, subprocess as sp, hashlib, sys
from pathlib import Path
import numpy as np
from scipy.signal import find_peaks
from statistics import median
from concurrent.futures import ThreadPoolExecutor
root=Path(sys.argv[1])
sr=48000
url='https://upload.wikimedia.org/wikipedia/commons/a/a4/Computer_keyboard.ogg'
ogg=sp.check_output(['curl','--retry','2','-fsSL',url])
assert hashlib.sha256(ogg).hexdigest()=='e7f0bbad87e89a557c87ed4e40b667c4d5b124a0379746b576ab85226b959219'
raw=sp.check_output(['ffmpeg','-v','error','-i','pipe:0','-ar','48000','-ac','1','-f','f32le','pipe:1'],input=ogg)
kb=np.frombuffer(raw,dtype='f')
assert len(kb)>=80*sr
train=kb[:25*sr].copy()
train*=.7/np.max(abs(train))
def power(x):return np.mean(x.astype(float)**2)
def db(a,b):return 10*np.log10((a+1e-12)/(b+1e-12))
def sisdr(s,y):
    s=s.astype(float)-s.mean(dtype=float)
    y=y.astype(float)-y.mean(dtype=float)
    proj=s*np.dot(s,y)/(np.dot(s,s)+1e-12)
    return db(power(proj),power(y-proj))
def mask(x):
    v=x[:240000].reshape(-1,960)
    return np.repeat((v*v).mean(axis=1)>.01*power(v),960)
old=np.fromfile(root/'speech.f32','f').reshape(20,244800)
def make():
    chunks=[];pulse=[]
    for i,t in enumerate([35,45,55,65,75]):
        speech=old[i*4+1,:240000]
        keys=kb[t*sr:(t+5)*sr]
        for snr in [-5,0,5,10]:
            k=keys*np.float32(np.sqrt(power(speech)/power(keys))*10**(-snr/20))
            g=np.float32(min(1,.85/max(abs(speech+k).max(),abs(speech).max(),abs(k).max())))
            a,b=(np.pad(g*v,(0,4800)) for v in (speech,k))
            chunks.append(np.array([a,b,a+b]))
            v=np.sqrt((b.reshape(-1,96)**2).mean(1))
            rms=np.sqrt(power(b))
            onsets=find_peaks(v,distance=15,prominence=.25*rms,height=.45*rms)[0]*96+48
            events=np.zeros(len(b),np.uint8)
            events[onsets+384]=1
            pulse.append(events)
    return np.concatenate(chunks,axis=1),np.concatenate(pulse)
audio,pulses=make()
s,k,m=audio
def evaluate(arg):
    q,sc=arg
    proc=sp.run(['out/replay',str(q),str(sc)],input=train.tobytes()+pulses.tobytes()+audio.tobytes(),stdout=sp.PIPE,stderr=sp.PIPE)
    if proc.returncode:raise RuntimeError(proc.stderr.decode())
    print(proc.stderr.decode(),flush=True)
    output=np.frombuffer(proc.stdout,dtype='f').reshape(3,2,-1)
    assert output.shape==(3,2,len(s))
    rows=[]
    for enabled in (0,1):
        a,b,z=output[:,enabled,:]
        for i in range(20):
            r=slice(i*244800,(i+1)*244800)
            speech,keys,voice,typing,mix=[v[r] for v in (s,k,a,b,z)]
            w=mask(speech)&mask(keys)
            cut=lambda x:x[:240000][w]
            rows.append(dict(model=['Low','Quality'][q],trigger=['Auto','Sync','Jitter'][sc],phase=['fallback','06-B'][enabled],pair=1+i//4,snr=-5+5*(i%4),
                voice=sisdr(speech,voice),mix=sisdr(speech,mix),
                typing=db(power(keys),power(typing)),
                overlap=db(power(cut(keys)),power(cut(mix-voice))),
                joint=db(power(cut(keys)),power(cut(mix-speech)))))
    print(q,sc,[(k,round(median(r[k] for r in rows[20:]),3)) for k in list(rows[0])[5:]],flush=True)
    return rows
with ThreadPoolExecutor(2) as pool:
    rows=sum(pool.map(evaluate,[(q,sc) for sc in [1,0,2] for q in [0,1]]),[])
# Both fallback modes use the same low-latency 05-B control.
with open('tests/history.csv') as ref:
    history=list(csv.DictReader(ref))
assert len(history)==480 and len(rows)==240
merged=[]
for i in range(0,240,40):
    control=[v for v in history if v['trigger']==rows[i]['trigger'] and v['model']=='Low' and v['phase']=='05-B']
    old=[v for v in history if v['trigger']==rows[i]['trigger'] and v['model']==rows[i]['model'] and v['phase']=='06-A']
    assert len(control)==len(old)==20
    for b,a,new in zip(control,old,rows[i:i+20]):
        for name in ('pair','snr'):assert b[name]==a[name]==str(new[name])
        for name in list(new)[5:]:
            assert abs(float(b[name])-new[name])<1e-4,(name,new,b)
            a[name]=float(a[name])
    merged.extend(old+rows[i+20:i+40])
rows=merged
print('PASS 120 fallback controls vs Low 05-B. 06-A from previous benchmark.')
with open('reports/detail.csv' ,'w') as f:
    w=csv.DictWriter(f,fieldnames=rows[0]);w.writeheader();w.writerows(rows)
with open('reports/summary.csv','w') as f:
    w=csv.writer(f)
    w.writerow(['model','trigger','phase','overlap10','voice','mix','typing','overlap','joint'])
    for i in range(0,len(rows),20):
        subs=rows[i:i+20]
        w.writerow(list(subs[0].values())[:3]+[sum(r['overlap']>=10 for r in subs)]+[round(median(r[k] for r in subs),3) for k in list(rows[0])[5:]])
print(open('reports/summary.csv').read())
