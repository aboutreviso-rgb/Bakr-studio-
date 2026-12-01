#!/usr/bin/env bash
# Installe (sous Linux) tout le nécessaire pour compiler et tester les plugins BAKR :
#   - bibliothèques système dont JUCE a besoin
#   - JUCE 8.0.4 (même version que les plugins) dans /opt/juce/JUCE-8.0.4
#   - pluginval (testeur de plugins VST3) compilé depuis ses sources -> /usr/local/bin/pluginval
# Utilisation : sudo bash tools/installer_outils_vst.sh
set -euo pipefail

export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq cmake ninja-build g++ pkg-config git xvfb ladspa-sdk \
  libasound2-dev libjack-jackd2-dev libfreetype-dev libfontconfig1-dev libcurl4-openssl-dev \
  libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev \
  libxrender-dev libxi-dev libxtst-dev libgl1-mesa-dev libwebkit2gtk-4.1-dev >/dev/null

if [ ! -d /opt/juce/JUCE-8.0.4 ]; then
  mkdir -p /opt/juce
  git clone -q --depth 1 --branch 8.0.4 https://github.com/juce-framework/JUCE.git /opt/juce/JUCE-8.0.4
fi

if ! command -v pluginval >/dev/null; then
  [ -d /opt/pluginval-src ] || git clone -q --depth 1 --recurse-submodules --shallow-submodules \
    https://github.com/Tracktion/pluginval.git /opt/pluginval-src
  cmake -S /opt/pluginval-src -B /opt/pluginval-src/build -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null
  cmake --build /opt/pluginval-src/build -j"$(nproc)"
  ln -sf /opt/pluginval-src/build/pluginval_artefacts/Release/pluginval /usr/local/bin/pluginval
fi

echo "Prêt. Compiler un plugin :"
echo "  cmake -S plugins/BAKR_INFLATE -B build/inf -G Ninja -DCMAKE_BUILD_TYPE=Release -DJUCE_LOCAL_PATH=/opt/juce/JUCE-8.0.4"
echo "  cmake --build build/inf --target BAKR_INFLATE_VST3"
echo "Tester : xvfb-run -a pluginval --strictness-level 5 --skip-gui-tests --validate 'build/inf/.../BAKR INFLATE.vst3'"
