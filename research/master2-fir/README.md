# Reproduce isolated final limiter A/B
From package root on a POSIX development environment:

```sh
mkdir -p /tmp/master2-baseline
cp research/master2-fir/FinalTruePeak.baseline.h /tmp/master2-baseline/FinalTruePeak.h
c++ -std=c++17 -O3 -I /tmp/master2-baseline research/master2-fir/compare.cpp -o /tmp/master2-before
c++ -std=c++17 -O3 -I Source research/master2-fir/compare.cpp -o /tmp/master2-after
/tmp/master2-before
/tmp/master2-after
```

Compare output hashes per rate before comparing timing. Five repetitions of 262144 stereo samples, 64-frame blocks, 9 dB drive; inputs precomputed outside measured time. Median nanoseconds per stereo frame. GCC 14.2.0, AMD EPYC 9V74 x86_64, Linux shared environment. Not host/whole-plugin/Windows timing. The baseline is the exact supplied archive header, not the older reference implementation from the original benchmark. Both active outputs had identical hashes in this fixture; this does not establish equivalence for every input. Bypass now intentionally differs when drive is nonzero or inputs are nonfinite. The shared FIR primitive is isolated for transfer in SkellCore draft PR #57 (503db5fde2cc8c8ba232d9a984d83f86366d3c6a).
