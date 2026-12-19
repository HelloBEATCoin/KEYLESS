"""All samples and training examples stay in memory. Only generic weights are exported."""
import sys, subprocess as sp, struct, hashlib
from pathlib import Path
import numpy as np,torch
from torch import nn
torch.set_num_threads(2)
torch.manual_seed(173)
rng=np.random.default_rng(173)
root=Path(sys.argv[1])
def decode(p=None,data=None):
    a=sp.check_output(['ffmpeg','-v','error','-xerror','-i',str(p) if p else 'pipe:0','-ac','1','-ar','48000','-f','f32le','pipe:1'],input=data)
    return np.frombuffer(a,'f')
def rms(x):return np.sqrt(np.mean(x*x)+1e-12)
n=240000
speech=[]
for p in sorted((root/'LibriSpeech/dev-clean/2277/149896').glob('*.flac')):
    if int(p.stem.split('-')[-1]) in [0,7,30,13,9,5]:continue
    speech.append(decode(p))
assert len(speech)==18
sounds=[decode(p)[:n] for p in sorted(root.glob('*-32.wav'))]
assert len(sounds)==5
raw=sp.check_output(['curl','-fsSL','--max-time','40','--retry','2','https://upload.wikimedia.org/wikipedia/commons/a/a4/Computer_keyboard.ogg'])
assert hashlib.sha256(raw).hexdigest()=='e7f0bbad87e89a557c87ed4e40b667c4d5b124a0379746b576ab85226b959219'
kb=decode(data=raw)
sounds.extend([kb[25*48000:30*48000],kb[30*48000:35*48000]])
# 96 bands, 64 individual low bins then wider bands.
edges=np.array(list(range(64))+list(range(64,128,4))+list(range(128,512,24))+[513])
assert len(edges)==97
def group(x):return np.add.reduceat(x,edges[:-1],axis=-1)
def spec(x):
    frames=np.lib.stride_tricks.sliding_window_view(x,1024)[::256]
    return np.fft.rfft(frames*np.sin(np.pi*(np.arange(1024)+.5)/1024)/np.sqrt(2)).astype('complex64')
def profile(k):
    p=sp.check_output(['out/profiles'],input=(k*.7/max(abs(k))).astype('f').tobytes())
    shape=np.frombuffer(p,'f').reshape(-1,129)
    return np.stack([np.interp(np.arange(513)/4,np.arange(129),v) for v in shape]).astype('f')
def examples(k,i):
    prof=profile(k)
    blocks=[]
    for j,snr in enumerate([-10,-6,-4,-2,0,2,4,6,8,10,14,20,99,99,-99,-99,0,5]):
        s=np.resize(speech[(i*5+j)%len(speech)],n)
        s=np.roll(s,int(rng.integers(n)))*.048/rms(s)
        b=np.roll(k,int(rng.integers(n)))*.048/rms(k)
        if snr==99:b*=0
        elif snr==-99:s*=0
        else:b*=10**(-snr/20)
        gain=min(1,.88/np.max(abs(s+b)))
        a=spec(gain*s);v=spec(gain*(s+b))
        power=group(abs(v)**2)
        m=np.sqrt(power)
        norm=np.linalg.norm(m,axis=1,keepdims=True)+1e-6
        shapes=np.sqrt(group(prof**2))
        shapes/=np.linalg.norm(shapes,axis=1,keepdims=True)
        sim=m@shapes.T/norm
        template=shapes[sim.argmax(axis=1)]
        ref=norm*template*sim.max(axis=1,keepdims=True)
        x=np.log1p(50*m/norm)
        contrast=(m-ref)/(m+ref+1e-6)
        future=np.roll(m,-1,axis=0)
        delta=(future-m)/(future+m+1e-6)
        target=np.clip(group((v.conj()*a).real)/(power+1e-10),0,1)
        w=np.minimum(m,12)**1.25
        w*=np.where(target>.9,1.4,1.)
        blocks.append(np.concatenate([x,contrast,delta,target,w],axis=1)[:-1])
    return np.stack(blocks)
data=torch.from_numpy(np.concatenate([examples(k,i) for i,k in enumerate(sounds)]).astype('f'))
print('sequences',data.size(),flush=True)
class Net(nn.Module):
    def __init__(self):
        super().__init__()
        self.enc=nn.Linear(288,96)
        self.gru=nn.GRU(96,96,batch_first=True)
        self.out=nn.Linear(192,96)
        self.local=nn.Linear(5,8)
        self.final=nn.Linear(8,1)
    def forward(self,x):
        h=torch.relu(self.enc(x))
        z,_=self.gru(h)
        context=self.out(torch.cat([h,z],dim=-1))
        m,c,d=x.chunk(3,-1)
        diff=m-nn.functional.avg_pool1d(m,5,1,2)
        local=torch.stack([m,c,d,diff,context],dim=-1)
        return self.final(self.local(local).relu()).squeeze(-1).sigmoid()
model=Net()
opt=torch.optim.AdamW(model.parameters(),lr=.003)
seq=24
for step in range(1900):
    if step==1500:opt.param_groups[0]['lr']=.0007
    b=data[torch.randint(len(data),(24,1)),torch.randint(data.shape[1]-seq,(24,1))+torch.arange(seq)]
    pred=model(b[:,:,:288])
    target,w=b[:,:,288:384],b[:,:,384:]
    loss=((pred-target).square()*w).sum()/w.sum()
    opt.zero_grad();loss.backward();torch.nn.utils.clip_grad_norm_(model.parameters(),1.);opt.step()
    if step%100==0:print(step,loss.item(),flush=True)
with open('src/GRUWeights.hpp','w') as f:
    print('#pragma once\nnamespace separation {',file=f)
    for name,p in model.named_parameters():
        print('inline constexpr float '+name.replace('.','_')+'[]={',file=f)
        if p.ndim==2:p=p.t()
        for row in p.detach().reshape(-1,p.shape[-1]):
            print(','.join('%.9ef'%float(v) for v in row)+',',file=f)
        print('};',file=f)
    print('}',file=f)
test=torch.sin(torch.arange(4*288).float()*.032).reshape(1,4,288)
np.savetxt('tests/reference.txt',model(test).detach().numpy().reshape(-1))
print('weights',sum(p.numel() for p in model.parameters()))
