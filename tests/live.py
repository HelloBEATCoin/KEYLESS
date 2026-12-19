"""Run ./live via stdin only. No recordings or key sequences on disk."""
import subprocess as sp, hashlib,sys
import numpy as np
from scipy.signal import find_peaks
def load(url,sha):
    raw=sp.check_output(['curl','-fsSL','--max-time','40','--retry','2',url])
    assert hashlib.sha256(raw).hexdigest()==sha
    return np.frombuffer(sp.check_output(['ffmpeg','-v','error','-i','pipe:0','-ac','1','-ar','48000','-f','f32le','pipe:1'],input=raw),'f')
v=load('https://raw.githubusercontent.com/realpython/python-speech-recognition/master/audio_files/harvard.wav','971b4163670445c415c6b0fb6813c38093409ecac2f6b4d429ae3574d24ad470')
k=load('https://upload.wikimedia.org/wikipedia/commons/a/a4/Computer_keyboard.ogg','e7f0bbad87e89a557c87ed4e40b667c4d5b124a0379746b576ab85226b959219')
n=8*48000
def rms(x):return np.sqrt(np.mean(x*x))
def db(x):return 20*np.log10(max(1e-12,x))
assert len(k)>=33*48000 and len(v)>=n
offset=int(sys.argv[2]) if len(sys.argv)>2 else 0
assert offset in (0,8)
learn=np.concatenate((k[:48000*offset],k[48000*offset+n:33*48000])).copy()
learn*=.65/abs(learn).max()
v=v[:n]*.02/rms(v[:n])
k=k[48000*offset:48000*offset+n]
k=k*.02/rms(k)
assert np.max(abs(k+v))<1
p=np.zeros(n,'B')
# Acoustic peaks are a proxy for OS timestamps. Keep all algorithms on identical timing.
idx=find_peaks(abs(np.diff(k)),distance=2400,height=.012)[0]
p[np.clip(idx+(int(sys.argv[3]) if len(sys.argv)>3 else 0),0,n-1)]=1
print('reference pulses',len(idx))
r=sp.run([sys.argv[1]],input=b''.join(x.tobytes() for x in (learn,p,v,k,k+v,v)),capture_output=True)
if r.returncode:raise RuntimeError(r.stderr.decode())
out=np.frombuffer(r.stdout,'f').reshape(4,4,n)
active=np.repeat(np.mean(v.reshape(-1,960)**2,1)>.00004,960)
for i,d in enumerate([1280,1408,320,640]):
    voice,keys,mix,idle=out[:,i]
    eff=r.stderr.decode().splitlines()[8+i].split()
    print(d,'hits',eff[2],'CPU ms/8s',eff[3],'voice level dB %.3f, voice error rel dB %.2f, keys reduced dB %.2f, active mix error improvement dB %.2f'%(
        db(rms(voice)/rms(v)),db(rms(voice-v)/rms(v)),db(rms(k)/rms(keys)),db(rms(k[active])/rms((mix-v)[active]))))
    assert np.array_equal(v,idle)
