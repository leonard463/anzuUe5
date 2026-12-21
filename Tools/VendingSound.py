import wave
import numpy as np
from pathlib import Path

root=Path(__file__).resolve().parents[1]/'Art/Sound'
root.mkdir(exist_ok=True,parents=True)
rate=44100
rng=np.random.default_rng(163)
time=np.arange(2*rate)/rate
sound=np.zeros_like(time)
def strike(start,frequencies,life,air,level,sweep=0):
    t=np.maximum(time-start,0)
    noise=rng.standard_normal(len(t))
    hiss=noise-np.convolve(noise,np.ones(13)/13,'same')
    tone=sum(np.sin(2*np.pi*(f*t+sweep*t*t))/np.sqrt(i+1) for i,f in enumerate(frequencies))
    sound[:]+=level*(1-np.exp(-1250*t))*np.exp(-t/life)*(tone+air*hiss)
def save(name,length,amp):
    data=sound[:int(length*rate)]
    data[-600:]*=np.linspace(1,0,600)
    with wave.open(str(root/('vend_'+name+'.wav')),'wb') as stream:
        stream.setparams((1,2,rate,0,'NONE','not compressed'))
        stream.writeframes((data/np.max(np.abs(data))*amp*32760).astype('<i2').tobytes())
    sound.fill(0)

strike(.003,[470,1303,2394],.018,.6,.45)
strike(.02,[1344],.063,.007,.26)
save('select',.31,.47)
strike(0,[84,121,177,272],.073,.05,1.4,-54)
strike(.013,[235,453,688,1443],.04,.87,.46)
strike(.079,[215,670,1356],.078,.26,.16)
save('kick',.51,.95)
for a,g in [(0,.95),(.103,.51),(.172,.31),(.213,.19)]:
    strike(a,[182,329,511],.038,.13,g)
    strike(a+.004,[739,1248,2280,3831],.024,.5,g*.45)
save('drop',.48,.81)
strike(.003,[812,1140,2319],.013,.42,.89)
strike(.069,[644,905,1712,4252],.035,.8,1)
strike(.093,[],.21,1,.24)
save('open',1.13,.62)
for i in range(3):
    start=.46*i
    for j in range(9):
        strike(start+.022*j,[rng.uniform(290,560)],.019,.04,.14,1150)
    strike(start+.068,[168,214],.038,.073,.42,-228)
save('sip',1.29,.23)
