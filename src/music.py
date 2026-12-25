"""Moonlight Bouquet: synthesises the soundtrack from scratch (no samples)."""
from pathlib import Path
import numpy as np
from scipy.signal import fftconvolve,butter,sosfilt
from scipy.io import wavfile
R=48000;N=R*16;rng=np.random.default_rng(1);dry=np.zeros((N+R*4,2));wet=np.zeros_like(dry)
f=lambda m:440*2**((m-69)/12)
def add(x,t,g,pan=0,send=.5):
    i=int(t*.8*R);x=x[:len(dry)-i];l=np.cos((pan+1)*np.pi/4);r=np.sin((pan+1)*np.pi/4);s=np.stack([x*l,x*r],1)*g;dry[i:i+len(x)]+=s;wet[i:i+len(x)]+=s*send
def pluck(m,d=2.6,b=1.):   # felt piano
    t=np.arange(int(d*R))/R;x=0
    for k in range(1,8):
        x=x+np.sin(2*np.pi*f(m)*k*np.sqrt(1+.0004*k*k)*t+k)*np.exp(-t*(1.5+.9*k)*(1+(m-60)/50))*b**k/k**1.5
    return x*np.minimum(1,t/.004)*np.minimum(1,(d-t)/.2)
def bell(m,d=2.8):
    t=np.arange(int(d*R))/R;return sum(a*np.sin(2*np.pi*f(m)*q*t)*np.exp(-t*c) for q,a,c in [(1,1,2.2),(2.0,.35,3.5),(3.01,.22,5),(5.4,.08,9)])*np.minimum(1,t/.002)*np.minimum(1,(d-t)/.2)
def pad(ms,d,cut):
    t=np.arange(int(d*R))/R;o=[]
    for s in(0,1):
        x=0
        for m in ms:
            for dt in(-.06,.05):
                ph=2*np.pi*f(m+dt*(1 if s else -1))*t+rng.random()*6;x=x+sum(np.sin(ph*k)/k**1.7 for k in range(1,7))
        o.append(sosfilt(butter(2,cut,fs=R,output='sos'),x))
    e=np.minimum(1,t/1.1)*np.minimum(1,(d-t)/1.1);return np.stack(o,1)*e[:,None]
B=2.5;S8=.3125
ch=[(42,[61,66,69,73,76]),(38,[62,66,69,73,78]),(45,[61,64,69,73,76]),(40,[59,64,68,71,76]),(42,[61,66,69,73,78]),(38,[62,66,69,74,78]),(45,[64,69,73,76,81]),(45,[64,69,73,76,83])]
pat=[0,2,1,3,2,4,3,1]
for b,(ba,c) in enumerate(ch):
    t0=b*B;v=[.45,.5,.6,.68,.72,.78,1,.7][b]
    if b<7:
        for i,p in enumerate(pat):add(pluck(c[p],b=.5+.4*v),t0+i*S8+rng.normal(0,.004),.15*v*(1.2 if i in(0,3,6) else .8),(-.4 if i%2 else .35),.6)
    else:
        for i,m in enumerate([57,64,69,73,76,81]):add(pluck(m,3,.8),t0+i*.08,.13,(i-2.5)*.2,.8)
    add(pluck(ba,3.,.8)+.6*pluck(ba+12,3.,.6),t0,.25*(.6+.4*v),0,.2)
    if b in(3,4,5,6):add(pluck(ba+12,1.6,.6),t0+3*S8,.12*v);add(pluck(ba+12,1.6,.6),t0+6*S8,.12*v)
    x=pad([ba+12]+c[:4],3.1,450+950*v);i=int(max(0,t0*.8-.5)*R);x=x[:len(dry)-i]*.016*(.5+.6*v);dry[i:i+len(x)]+=x;wet[i:i+len(x)]+=x*.7
def tap(hi):
    t=np.arange(int(.05*R))/R;n=sosfilt(butter(2,[1500*hi,6500],'band',fs=R,output='sos'),rng.normal(0,1,len(t)));return n*np.exp(-t*120)+.5*np.sin(2*np.pi*230*hi*t)*np.exp(-t*110)
CODE=[(24,-.35,1.2),(34,2.3,3.7),(34,4.8,6.2),(36,8.4,9.95),(33,11.1,12.45),(24,13.8,14.95),(34,16.2,17.5)]
for n,a,e in CODE:
    for k in range(0,n,2):
        q=a+(e-a)*k/n
        if q>0:add(tap(rng.uniform(.85,1.2)),q,rng.uniform(.035,.06),rng.uniform(-.25,.25),.12)
    add(tap(.6),e,.10,0,.3)
BL=[1.25,3.75]+[6.25+.3125*i for i in range(7)]+[10+.3125*i for i in range(4)]+[12.5,13.125]
SC=[85,81, 81,85,88,83,88,92,95, 85,90,93,97, 78,86]
for i,(t,m) in enumerate(zip(BL,SC)):add(bell(m),t,.055,np.sin(i*2.1)*.6,1.2)
for i in range(30):add(bell([88,90,93,95,97,100][rng.integers(6)],1.2),13.5+1.5*(i/30)**.8,.004+.012*i/30,rng.uniform(-.9,.9),1.5)
for i,m in enumerate([69,76,81,85,88,93]):add(bell(m,4),15+i*.05,.05,(i-2.5)*.3,1.3)
t=np.arange(int(2*R))/R;n=sosfilt(butter(2,[900,7000],'band',fs=R,output='sos'),rng.normal(0,1,len(t)));add(n*(t/2)**3*np.minimum(1,(2-t)/.05),12.5,.026,0,1)
t=np.arange(int(1.6*R))/R;add(np.sin(2*np.pi*(52*t+6*(1-np.exp(-t*9))))*np.exp(-t*3)*np.minimum(1,t/.005),15,.28,0,.2)
n=int(3.2*R);t=np.arange(n)/R;ir=rng.normal(0,1,(n,2))*np.exp(-t*2.1)[:,None]*np.minimum(1,t/.02)[:,None];ir=sosfilt(butter(1,[250,5200],'band',fs=R,output='sos'),ir,axis=0);ir/=np.sqrt((ir**2).sum(0))
mx=dry+.55*np.stack([fftconvolve(wet[:,k],ir[:,k])[:len(dry)] for k in(0,1)],1)
mx=mx[:N];mx=sosfilt(butter(2,30,'high',fs=R,output='sos'),mx,axis=0);e=np.ones(N);k=int(1.3*R);e[-k:]=np.cos(np.linspace(0,np.pi/2,k))**1.5;e[:400]=np.linspace(0,1,400)
mx*=e[:,None];mx=np.tanh(mx/np.abs(mx).max()*1.5)*.8;wavfile.write(Path(__file__).resolve().parent.parent/'build'/'music.wav',R,(mx*32767).astype(np.int16))
