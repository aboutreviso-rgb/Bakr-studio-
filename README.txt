BAKR SKY Compressor - JUCE VST3 starter project

This is C++ source for a working basic compressor plugin with adjustable:
Threshold, Ratio, Attack, Release, Make-up Gain and Mix (parameter is present;
mix control currently serves as UI parameter and needs dry/wet blend logic).

Requirements:
- Windows 10
- Visual Studio 2022 (Desktop development with C++)
- CMake
- JUCE 7 or 8 installed

Build:
1. Install JUCE and Visual Studio C++ tools.
2. Open a terminal in this folder.
3. Configure CMake, providing JUCE's CMake package path if needed:
   cmake -S . -B build -DJUCE_DIR="C:/JUCE/lib/cmake/JUCE"
4. Build:
   cmake --build build --config Release
5. The VST3 is normally created under build/BAKR_SKY_artefacts/Release/VST3/
6. In FL Studio, open Plugin Manager and scan the VST3 folder.

Note: This archive contains source project, not a precompiled .vst3 binary.
