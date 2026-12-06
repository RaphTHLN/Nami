# Nami

Synthétiseur wavetable polyphonique (VST3 / AU / Standalone) en C++20 et JUCE 8, avec une interface skeuomorphique inspirée du hardware de studio des années 70-80.

> État : en développement, phase par phase (voir `CHANGELOG.md`).

## Compilation

### Prérequis

- CMake ≥ 3.25, un compilateur C++20 (GCC 11+, Clang 14+, MSVC 2022, Xcode 15+), Ninja recommandé.
- JUCE et Catch2 sont téléchargés automatiquement par CMake (`FetchContent`), aucune installation manuelle n'est nécessaire.
- **Linux** : dépendances système de JUCE.
  - Debian/Ubuntu :
    ```sh
    sudo apt install libasound2-dev libjack-jackd2-dev libfreetype-dev libfontconfig1-dev \
      libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev \
      libxrender-dev libgtk-3-dev libwebkit2gtk-4.1-dev libglu1-mesa-dev mesa-common-dev
    ```
  - Fedora :
    ```sh
    sudo dnf install cmake alsa-lib-devel freetype-devel fontconfig-devel libX11-devel \
      libXcomposite-devel libXcursor-devel libXext-devel libXinerama-devel libXrandr-devel \
      libXrender-devel gtk3-devel webkit2gtk4.1-devel mesa-libGL-devel
    ```

### Build

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

macOS Universal : ajouter `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"`.

Les binaires sont dans `build/Nami_artefacts/Release/{VST3,AU,Standalone}`.

### Options CMake

| Option | Défaut | Rôle |
|---|---|---|
| `NAMI_BUILD_TESTS` | `ON` | Suite de tests Catch2 (`NamiTests`) |
| `NAMI_BUILD_BENCHMARKS` | `ON` | Benchmark CPU (`NamiBench`) |

## Arborescence

```
src/
  dsp/      moteur audio (oscillateurs, filtres, modulation, effets), sans dépendance UI
  state/    paramètres (APVTS), presets, échanges temps réel UI ↔ audio
  ui/       interface skeuomorphique (LookAndFeel, composants, shaders)
  plugin/   AudioProcessor / AudioProcessorEditor (colle JUCE)
tests/      tests Catch2 (DSP, état, plugin)
bench/      benchmark CPU
resources/  presets d'usine (JSON), ressources embarquées
```

## Architecture

Détaillée au fil des phases. Voir aussi `DECISIONS.md`.
