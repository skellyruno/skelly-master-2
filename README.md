# SKELLY MASTER 2

Professional modular mastering workstation, distinct from Skell Master OG.

Authoritative development branch: `development/master2-r18`; draft PR #1. The imported R18 source was checked against 145 local Git blob hashes. No private recordings, captured reference profiles, historical audio renders, or generated binaries are included. [R18 handoff](R18_HANDOFF.md) documents the actual experimental and verified behavior.

## Build
Portable DSP qualification:
```sh
cmake -S . -B build-portable -DMASTERLAB_PLUGIN=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-portable --parallel 2
ctest --test-dir build-portable --output-on-failure
```
Native VST3 qualification requires verified local JUCE 8.0.12, matching the pinned revision `29396c22c93392d6738e021b83196283d6e4d850`.
```sh
cmake -S . -B build-native -DMASTERLAB_PLUGIN=ON -DJUCE_PATH=/path/to/JUCE -DCMAKE_BUILD_TYPE=Release
cmake --build build-native --config Release --target SkellyMaster2_VST3 Master2PluginTests
ctest --test-dir build-native -C Release -R '^Master2PluginTests$' --output-on-failure
```

## Release policy
R18 has 47 portable suites passing locally, but that is not host or listening approval. See [qualification checklist](docs/RELEASE_QUALIFICATION.md). No automated merge or public product release. Original supplied workspace provenance: https://github.com/jurekbak71-dev/JerzyMasterLabXJerzyMasterLabX. The supplied archive and upstream repository have no explicit root license; preserve attribution and review rights and dependency licensing before any commercial distribution. No new license grant is made.
