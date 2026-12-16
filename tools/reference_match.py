#!/usr/bin/env python3
"""Offline local WAV tonal matching. No network, no uploaded audio, no preset writes.
Requires NumPy and SciPy. Reports bounded EQ proposal only when held-out render improves.
"""
import argparse,json,pathlib
import numpy as np
from scipy.io import wavfile
from scipy import signal
BANDS=np.array([20,120,500,2000,6000,18000.])
CENTERS=np.sqrt(BANDS[:-1]*BANDS[1:])
def load(path):
    path=pathlib.Path(path)
    if path.stat().st_size>256*1024**2: raise ValueError('WAV exceeds 256 MiB offline limit')
    rate,x=wavfile.read(path)
    if not 44100<=rate<=192000 or x.ndim>2 or (x.ndim==2 and x.shape[1] not in (1,2)): raise ValueError('Use mono/stereo WAV, 44.1–192 kHz')
    if x.dtype.kind=='u': x=(x.astype(np.float64)-128)/128
    elif x.dtype.kind=='i': x=x.astype(np.float64)/2**(8*x.dtype.itemsize-1)
    elif x.dtype.kind=='f': x=x.astype(np.float64)
    else: raise ValueError('Unsupported WAV format')
    if x.ndim==1: x=x[:,None]
    if len(x)<4*rate or not np.isfinite(x).all() or np.max(np.abs(x))>32: raise ValueError('Need >=4 seconds of finite audio')
    return rate,x
def shape(rate,x):
    f,p=signal.welch(x,fs=rate,nperseg=min(8192,len(x)),axis=0)
    p=p.mean(axis=1); power=np.array([p[(f>=a)&(f<b)].sum() for a,b in zip(BANDS[:-1],BANDS[1:])]); total=power.sum()
    if total<=1e-12 or np.count_nonzero(power/total>1e-5)<3: raise ValueError('Silence or insufficient spectral coverage')
    return power/total
def score(a,b): return float(np.sqrt(np.mean((10*np.log10(np.maximum(a,1e-6)/np.maximum(b,1e-6)))**2)))
def match(sr,x,rr,y):
    a,b=np.array_split(x,2),np.array_split(y,2)
    source,reference=shape(sr,a[0]),shape(rr,b[0]); holdA,holdB=shape(sr,a[1]),shape(rr,b[1]); before=score(holdA,holdB)
    db=np.clip(5*np.log10(np.maximum(reference,1e-6)/np.maximum(source,1e-6)),-3,3)
    db[(source<1e-5)|(reference<1e-5)]=0
    # Candidate selection on training audio only; held-out half is final gate.
    def render(z,g):
        knots=np.r_[0,CENTERS,sr/2]; gains=10**(np.r_[g[0],g,g[-1]]/20)
        taps=signal.firwin2(513,knots,gains,fs=sr)
        return signal.fftconvolve(z,taps[:,None],mode='same',axes=0)
    options=[db*.25,db*.5,db]; winner=min(options,key=lambda g:score(shape(sr,render(a[0],g)),reference))
    after=score(shape(sr,render(a[1],winner)),holdB)
    accepted=before>.1 and after<=before*.95
    return {'accepted':bool(accepted),'method':'five-band relative power, training-selected FIR, held-out spectral RMS error','centers_hz':CENTERS.tolist(),'candidate_db':winner.tolist(),'heldout_before_db':before,'heldout_after_db':after,'proposed_db':winner.tolist() if accepted else [0.]*5,'not_a_sound_match':True}
def main():
    p=argparse.ArgumentParser();p.add_argument('source');p.add_argument('reference');a=p.parse_args()
    try:
        sr,x=load(a.source);rr,y=load(a.reference);print(json.dumps(match(sr,x,rr,y),indent=2,allow_nan=False))
    except (ValueError,OSError) as e: p.error(str(e))
if __name__=='__main__': main()
