"""Run against the compiled VST3, optionally with the Phase 04-B mix.f32."""
from pathlib import Path
import sys, time
import numpy as np
import pedalboard as pb

bundle = str(Path(sys.argv[1]).resolve())
def run(mode,trigger,x,block=128,rate=48000,**kwargs):
    p=pb.load_plugin(bundle)
    p.mode=mode
    p.trigger=trigger
    for key,val in kwargs.items():
        setattr(p,key,val)
    t=time.perf_counter()
    y=p.process(x,rate,block)
    seconds=time.perf_counter()-t
    assert np.isfinite(y).all() and y.shape==x.shape
    return y,p.reported_latency_samples,seconds

print('Pedalboard',pb.__version__)
rng=np.random.default_rng(7)
for mode,d in [('Low latency',1280),('Quality',1408)]:
    x=rng.normal(0,.05,24000).astype('f')
    dry=np.pad(x,(d,0))[:len(x)]
    for size in (64,128,257,512):
        a,host,_=run(mode,'Manual',x,size)
        assert np.array_equal(a,dry), (mode,size,np.argmax(abs(a-dry)))
    print(mode,'manual dry, measured',d,'host cache',host,'block sizes PASS')
    wet,_,_=run(mode,'Always',x)
    delta,_,_=run(mode,'Always',x,listen_removed=True)
    assert np.max(abs(delta+wet-dry)) < 1e-6 and np.max(abs(delta))>.001
    assert np.array_equal(run(mode,'Always',x,reduction=0)[0],x)
    assert np.array_equal(run(mode,'Always',x,bypass=True)[0],x)
    assert np.array_equal(run(mode,'Always',x,rate=44100)[0],x)
    stereo=np.stack([x,np.zeros_like(x)])
    z=run(mode,'Always',stereo)[0]
    assert np.array_equal(z[0],wet) and not z[1].any()
    print(mode,'delta + wet, 0%, bypass, 44.1 kHz dry, stereo isolation PASS')
    if len(sys.argv)>2:
        audio=np.fromfile(sys.argv[2],dtype='f')
        assert len(audio)==4896000
        sig,_,elapsed=run(mode,'Auto',audio)
        changed=np.count_nonzero(sig[d:]!=audio[:-d])
        assert changed>0 and np.max(abs(sig))<1
        print(mode,'102s real-source mix Auto offline render',round(elapsed,3),'s, peak',float(np.max(abs(sig))),'changed',changed,'PASS')
