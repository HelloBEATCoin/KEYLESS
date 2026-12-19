"""Check the no-profile route against the previous VST3 binary, in memory."""
import sys, numpy as np, pedalboard as pb
from pathlib import Path
x=np.fromfile(sys.argv[1],'f')
assert len(x)==4896000
for mode in ('Low latency','Quality'):
    def run(folder):
        vst=pb.load_plugin(str((Path(folder)/'out/Keyless_artefacts/Release/VST3/KEYLESS.vst3').resolve()))
        vst.mode='Low latency' if folder!='.' else mode
        vst.trigger='Auto'
        return vst.process(x,48000,128)
    y0=run(sys.argv[2])
    y1=run('.')
    pad=16 if mode=='Low latency' else 144
    assert np.array_equal(y0[:-pad],y1[pad:])
    print(mode,'PASS Auto no profile vs original 05-B binary, low path, aligned samples equal')
