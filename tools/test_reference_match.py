import tempfile,pathlib
import numpy as np
from scipy import signal
from scipy.io import wavfile
from reference_match import load,match
with tempfile.TemporaryDirectory() as t:
    rate=48000;rng=np.random.default_rng(918);x=rng.normal(0,.03,(rate*8,2));y=rng.normal(0,.03,(rate*8,2));taps=signal.firwin2(513,[0,200,600,2000,6000,24000],[1.5,1.5,1,1,.8,.8],fs=rate);y=signal.fftconvolve(y,taps[:,None],mode='same',axes=0)
    a=pathlib.Path(t)/'source.wav';b=pathlib.Path(t)/'reference.wav';wavfile.write(a,rate,x.astype('float32'));wavfile.write(b,rate,y.astype('float32'));r=match(*load(a),*load(b));print(r);assert r['accepted'] and r['heldout_after_db']<r['heldout_before_db']*.95
    q=match(rate,x,rate,x*2);assert not q['accepted'];
    try: match(rate,x,rate,np.zeros_like(x));raise AssertionError('silence accepted')
    except ValueError: pass
    print('PASS: local WAV import, independent synthetic noise, held-out improvement, gain invariance, silence rejected')
