# Skelly Master 2 — R18 / prepared quality and reference safety

## Authority and boundaries
Baseline: Skelly_Master_2_R17.zip. All 426 entries in the R17 SHA256SUMS manifest verified before editing. At code comparison, 421/427 original files were unchanged; six existing files changed, four new source/test files added, zero removed. Changes are confined to CMake test registration, HarmonicExciter, SerialGraph, BrainPreview, PreviewPeak, AuditionPair, new PairedColorSearch and three tests. No UI source, OG artwork, parameter identifiers, presets or state schema changed. Existing host preparation still defaults to quality 0 (legacy); quality selection is a portable graph API, not a new host control. Keep the original R17 archive. Public skelly-master-2 repository was still empty when checked; no public publication or private recordings were uploaded. SkellWorld/AGENTS.md was inspected; latest Library kit/directive retrieval did not return the exact assets in this turn. Previously supplied caches remain intact. Portable GCC build did not require JUCE. No new native editor capture or VST3 build was performed; historical screenshots remain historical.

## Implemented and tested
1. Connect fixed quality shaper to the existing harmonic-exciter stage via `SerialGraph::prepare(rate, legacy, order, exciterQuality)`; 0 retains legacy, 1/2/4/8 are prepared options.
2. All prepared quality modes add 56 base-rate samples to graph latency; match dry and generated paths. Preserve that delay when the exciter is bypassed, enabled or reset. Nonfinite input is sanitized. Delay and filters are prepared outside audio processing, and the optional aligned bank is not constructed for the default legacy mode.
3. Dry impulse and graph-reported latency agree exactly at 44.1, 48, 96, 192 kHz in Serial and Parallel. Active 64/257-sample partitions compare exactly. Stationary aligned 1x and legacy output differ by less than 1e-6 in this fixture. Exciter automation/bypass/reset audit detects zero C++ heap allocations during 160 x 128-frame processing blocks per quality.
4. Cubic 10 kHz input at 48 kHz, amplitude .8, isolated shaper: the 18 kHz alias amplitude is .128 at 1x, 1.04501e-5 at 2x, 1.04635e-5 at 4x, 1.04448e-5 at 8x. Approx. 81.8 dB suppression in this particular test. Higher factors do not materially improve this alias metric. Single-run wall-clock timings in quality-test.log are illustrative, not host performance qualification.
5. Apply the independent 8x reconstructed-peak estimator to EQ-only reference proposals as well as Character proposals. Reject sample or reconstructed peaks above 1.0 in the tested excerpt, even when the tonal improvement passes. The estimate is not a certified true-peak measurement. Reject nonfinite samples; finalization of the estimator is idempotent.
6. Training render prevalidation reads training samples only; a NaN in holdout does not change training selection, but prevents approval. Retain bounded candidate selection and no holdout reranking.
7. Use common attenuation based on reconstructed peaks in A/B exports, not just sample peaks. For an identical overloaded test pair, attenuation factor .89094 results in reconstructed peak .99. Attenuation-only and cancellation safeguards remain.
8. New offline paired-color search evaluates ten existing nonlinear processor parameter candidates (four Analog Color modes at two drive levels, two harmonic-exciter amounts). It compares sample-aligned paired before/after excerpts with a single gain fitted on the training signal and frozen for holdout. Select only on training; check independent held-out residual and reconstructed peak. Reject foreign parameter modifications, invalid data and cancellation. No host Apply integration. Unrelated songs cannot identify a specific nonlinear transfer function.

## Measurements
Intel Xeon Platinum 8573C x86_64, GCC 14.2.0, Release -O3 -DNDEBUG; portable CMake/Ninja, synthetic fixtures only.
- Peak adversarial: output sample peak 0.837812, reconstructed 1.11119; held-out tonal error 5.6995 -> 2.58194 dB RMS would pass tonal criteria but proposal rejected. An initial fixture at 1.12 amplitude also exceeded sample peak; reduced input burst to .80 to isolate intersample overload rather than mislabel the result.
- Paired coloration: training normalized residual .0809198 -> .0237281; independent holdout .0838161 -> .0234096 (72.07% reduction); candidate index 3 (tape mode, 9 dB drive), training-fixed comparison gain .88819, reconstructed output peak .664613. Synthetic reference has tape mode with drive 7.2, mix .61, impact .16, not a candidate setting. This is parameter fitting using existing architectures, not mathematical discovery or real-music listening approval. Mismatched holdout is rejected with unchanged training winner.
- A/B measured reconstructed peaks .800598/.95044 in ordinary test; both .99 in identical overload pair after common attenuation.

## Reproduction
From archive root:
```
cmake -S . -B build-r18 -G Ninja -DCMAKE_BUILD_TYPE=Release -DMASTERLAB_PLUGIN=OFF
cmake --build build-r18 -j 5
ctest --test-dir build-r18 -j 5 --output-on-failure
./build-r18/R18QualityGraphTests
./build-r18/R18PeakAuditionTests
./build-r18/R18PairedColorTests
```
See evidence/r18 for final test logs and source comparison. Existing evidence in earlier directories is retained for history, not current R18 qualification.

## Remaining gates
Expose a real host quality selector only after qualifying state/PDC policy, stopped or safe quality switching, native host bypass and plugin lifecycle, CPU budgets and actual alias/sound behavior on music. The fixed quality option presently covers the exciter only, not clipping/limiting/analog color or the full chain. No live toolbar quality selector, no in-plugin instant candidate audition, no real private mastering pair recovered, no learned personal preference integration, no real SkellForge automatic discovery yet. Existing A/B export is local and worker-side. Windows VST3, native editor and FL Studio qualification remain outstanding. Never claim quality improvements on music or completion based on the synthetic fixture alone.
