# R19 native qualification checkpoint

Source baseline: ccf08ce1e76d0ea57c65b35636d99fd771043f03. CMake C/CXX fix resolves missing CMAKE_C_COMPILE_OBJECT on native JUCE configuration. No shipping DSP, parameter definitions or UI source changed.

- Verified recovered JUCE 8.0.12 archive SHA256 a97e17d3eb39e26dd51736c435e2b4d25b0e20d329dcac44c7ad287377c1a02f; 143 SDK archive checks passed. Debian 13, Clang 17, Debug -O0 -g0.
- Built actual Linux x86-64 VST3 and native processor test. CTest Master2PluginTests passed (0.33 s), including state roundtrip, fixed PDC, oversized buffers, routing automation, host-bypass function and deterministic render.
- Independent shared-library load and non-null GetPluginFactory passed. VST3 module SHA256 d12641eaa668c896bb007351f23b665b5499436d058c64858d0dc67dac3d4483. This is a factory smoke check, not independent host audio playback.
- Legacy desktop GUI test failed with X11 BadAtom, forced process exit and JUCE leaked-object reports. Root cause of the desktop integration failure not resolved. Do not interpret forced-exit messages as confirmed production leaks or pass.
- Added opt-in --offscreen-ui test, exact locally tested blob 60c142742452ca87d714391199246c07bd346419. With Xvfb, native editor creation, seven header widths, eight workspace callback/snapshot checks, compact/expanded captures and editor destruction passed; 10 real captures produced. EQ and compact visually inspected. Not complete interaction or DAW GUI qualification.
- Native build emitted 573 warning lines, chiefly sign conversions/float conversions plus dangling-else and shadow warnings. Warning cleanup and Release timing are outstanding. Do not hide warnings.
- Windows/Linux Actions qualification workflow added; inspect current run before claiming remote results. Physical FL Studio, actual host audio playback, listening, selectable quality/PDC, full-chain Learn and rights review remain open. No 98% claim.

Run offscreen test from native build directory with a working display:
```sh
xvfb-run -a -s '-screen 0 2000x1400x24' ./Master2PluginTests_artefacts/Debug/Master2PluginTests --offscreen-ui
```
