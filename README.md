<p align="center">
  <img src="docs/assets/banner.png" alt="Nami, synthétiseur wavetable polyphonique" width="100%">
</p>

# Nami

Synthétiseur wavetable polyphonique (VST3 / AU / Standalone) en C++20 et JUCE 8, avec une interface redimensionnable de 75 à 200 % dans le design system Kotoba Audio (papier crème, encre, filets gris, angles droits).

- **Deux oscillateurs wavetable** avec 9 modes de warp (FM, RM, sync, PWM…), unisson jusqu'à 16 voix, import de `.wav`, plus un sub et un générateur de bruit.
- **Filtres** SVF 12/24 dB (passe-bas, passe-haut, passe-bande, coupe-bande) et ladder, avec courbe de réponse déplaçable.
- **Modulation** :
  - 4 enveloppes à courbes et 4 LFO dessinables.
  - 4 macros.
  - Matrice de 32 slots.
  - Glisser-déposer d'une source sur n'importe quel knob.
- **9 effets réordonnables** : distortion, chorus, phaser, flanger, delay, reverb, compresseur et OTT, EQ, filtre.
- **Presets** : 30 presets d'usine et un navigateur avec recherche, tags et favoris.

| Synth | Matrice | Effets |
|---|---|---|
| ![Page Synth](docs/mockups/editor_100.png) | ![Page Matrix](docs/mockups/matrix_100.png) | ![Page FX](docs/mockups/fx_100.png) |

> État : en développement, phase par phase (voir `CHANGELOG.md`).

## Compilation

### Prérequis

- CMake ≥ 3.25, un compilateur C++20 (GCC 11+, Clang 14+, MSVC 2022, Xcode 15+), Ninja recommandé.
- JUCE et Catch2 sont téléchargés automatiquement par CMake (`FetchContent`), aucune installation manuelle n'est nécessaire.
- Le design system Kotoba Audio (module JUCE `kotoba_ui` : LookAndFeel, composants, polices Unageo / JetBrains Mono / Kotoba Kana) est pris dans `../DesignSystem` s'il existe à côté du dépôt (cache CMake `KOTOBA_DESIGN_SYSTEM_DIR`), sinon téléchargé depuis `github.com/kotoba-audio/DesignSystem`.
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
| `NAMI_BUILD_TOOLS` | `ON` | Rendus hors écran : captures de l'interface (`NamiSnapshot`) et visuels de la marque (`NamiBrand`) |

### Visuels

La bannière, l'image d'aperçu et l'icône (`docs/assets/`, `resources/icon/`) sont dessinées par le code de l'interface avec le design system Kotoba. Elles suivent donc le style du plugin. Pour les régénérer :

```sh
cmake --build build --target NamiBrand
./build/tools/snapshot/NamiBrand docs/assets
cp docs/assets/icon-1024.png resources/icon/ && rm docs/assets/icon-1024.png
```

`docs/assets/social-preview.png` (1280 × 640 à 2×) s'utilise comme image d'aperçu du dépôt GitHub (*Settings → General → Social preview*).

## Arborescence

```
src/
  dsp/      moteur audio (oscillateurs, filtres, modulation, effets), sans dépendance UI
  state/    paramètres (APVTS), presets, échanges temps réel UI ↔ audio
  ui/       interface (design system Kotoba : LookAndFeel, composants, panneaux)
  plugin/   AudioProcessor / AudioProcessorEditor (colle JUCE)
tests/      tests Catch2 (DSP, état, plugin)
bench/      benchmark CPU
resources/  presets d'usine (JSON), icône de l'application
tools/      générateur de presets, rendus hors écran (captures, visuels)
docs/       captures (mockups) et visuels (assets)
```

## Architecture

Détaillée au fil des phases. Voir aussi `DECISIONS.md`.
