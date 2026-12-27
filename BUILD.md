# Building EPS-16 PLUS 1.0.0

Needs Windows, Visual Studio 2022 (C++ desktop workload), CMake 3.22+ and JUCE 9.0.1:

```powershell
git clone --branch 9.0.1 --depth 1 https://github.com/juce-framework/JUCE _tools/JUCE
cmake -S . -B build -A x64
cmake --build build --config Release --target EPS16Plus_VST3
cmake --build build --config Release --target EPS16Plus_Standalone
```

The output is in `build/plugins/EPS16Plus/EPS16Plus_artefacts/Release/`.

## Tests
- Engine, from an x64 developer prompt in `plugins/EPS16Plus`:
  `cl /O2 /std:c++20 /EHsc /fp:fast /bigobj Tests\EngineTests.cpp Source\Engine.cpp Source\Factory.cpp /Fe:EngineTests.exe`.
  Run it alone, or with the two ROM chip files (lower, upper) to test the original effects too.
- Plugin: configure with `-DEPS16_TESTS=ON`, build `EpsPluginTests`. It expects your ROM to be set up.
  `--shots <dir>` saves screenshots, `--disk <image>` tries a sampler disk.

The ROM is not part of this repository. Please do not add it to issues or pull requests.
The installer script is `plugins/EPS16Plus/Installer/EPS16Plus.iss` (Inno Setup 6).
