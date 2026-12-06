# Décisions

Choix faits là où la spec était ambiguë ou laissait de la latitude. À chaque fois, l'option la plus standard de l'industrie a été retenue.
Format : **contexte → décision (pourquoi)**.

## Build & projet

- **Récupération de JUCE** → `FetchContent`, épinglé sur le tag `8.0.15` (pas de sous-module : le repo reste léger, et le clone superficiel est reproductible grâce au tag exact).
- **Framework de test** → Catch2 `v3.16.1` via `FetchContent`, tests découverts par `catch_discover_tests`.
- **Partage du code entre plugin et tests** → bibliothèque CMake `INTERFACE` (`NamiCore`) compilée dans chaque consommateur. C'est le pattern des templates JUCE open source (Pamplejuce), et il évite de lier deux fois les modules JUCE.
- **Formats** → VST3 et Standalone partout, AU sur macOS uniquement (AU n'existe pas ailleurs). Pas de LV2/CLAP pour l'instant.
- **macOS** → cible de déploiement 11.0, binaire Universal (`arm64;x86_64`) fixé dans la CI via `CMAKE_OSX_ARCHITECTURES`.
- **Codes plugin** → fabricant `Nmau`, plugin `Nami`, bundle id `com.namiaudio.nami`.
- **Fonctionnalités JUCE désactivées** → `JUCE_WEB_BROWSER=0`, `JUCE_USE_CURL=0` (inutiles, et elles ajoutent des dépendances système lourdes sous Linux).
- **CI** → matrice GitHub Actions (Ubuntu 24.04, macOS 14, Windows 2022) avec Ninja partout, puis ctest, puis **pluginval** (strictness 5) sur le VST3 pour vérifier automatiquement que le plugin se charge dans un hôte.

## Moteur audio

- **Paramètres** → table déclarative unique (`src/state/ParamSpecs.cpp`). Elle génère l'APVTS, les plages (`NormalisableRange`) et la liste des destinations modulables. Le moteur reçoit chaque bloc un `ParamValues` (copie des atomiques) et ne touche jamais l'APVTS. Les **ids** (chaînes) sont stables ; l'ordre de l'`enum P` ne l'est pas.
- **Lissage** → le processeur lisse le volume master avec `juce::SmoothedValue`. Dans le moteur, chacun des ~200 paramètres continus est lissé par un filtre à un pôle (τ = 15 ms) **à la cadence de contrôle**, et les gains sont rampés linéairement échantillon par échantillon dans les oscillateurs. On évite ainsi 200 `SmoothedValue` par échantillon, sans zipper audible.
- **Cadence de contrôle** → 16 échantillons (0,33 ms à 48 kHz). Les modulations sont évaluées à ce rythme ; l'enveloppe d'amplitude, elle, tourne à l'échantillon.
- **Mip-maps** → 11 niveaux (un par octave). Le niveau *m* garde les harmoniques 1…1024 » *m* ; la sélection se fait par voix d'unison, depuis l'incrément de phase.
- **Repliement toléré** → un partiel peut dépasser Nyquist tant que son repli retombe au-dessus de 20 kHz (inaudible) : limite = (sr − 20 kHz) / sr, bornée à [0,5 ; 0,6]. À 48 kHz, on garde ainsi jusqu'à 28 kHz de bande au lieu de 24 kHz, ce qui atténue la perte d'aigus en haut de chaque octave de mip. Les tests d'aliasing mesurent donc la bande 20 Hz–20 kHz.
- **Résolution des tables** → toutes les mips gardent 2048 échantillons (pas de décimation des mips hautes), pour simplifier l'adressage et l'interpolation. Coût mémoire : 11 × 2052 × 4 o ≈ 90 Ko par frame.
- **Tables d'usine** → 10 tables procédurales de **64 frames** (et non 256) : ≈ 5,8 Mo chacune au lieu de 23 Mo. Elles sont construites à la demande et partagées entre instances (cache en `weak_ptr`). Les imports .wav gardent jusqu'à 256 frames.
- **Import .wav** → mixage en mono, découpe en frames de 2048. Un fichier plus court que 2048 est traité comme un cycle unique et ré-échantillonné (cubique). Le reste non multiple de 2048 est ignoré. Les métadonnées propriétaires de taille de frame (chunk `clm`) ne sont pas lues.
- **Phase des oscillateurs** → accumulateur entier 32 bits : wrap gratuit, aucune dérive, et compatible SIMD.
- **Échange de tables UI → audio** → `RealtimeHandoff<T>` : pointeur atomique plus numéros de génération acquittés par le thread audio. Les objets sont libérés côté message thread uniquement (voir le commentaire de sécurité dans `src/dsp/RealtimeHandoff.h`). La sélection de table est lue par un `Timer` à 20 Hz sur le message thread, jamais dans un listener de paramètre (qui peut tourner sur le thread audio).
- **Allocation des voix** → allocateur maison (pas `juce::Synthesiser`, pour l'unison, le mono/legato et le MPE). Le pool compte 24 voix physiques pour une polyphonie utilisateur de 1-16. Une voix volée fait un fondu de 3 ms sur sa voix physique pendant que la nouvelle note démarre sur une autre : aucun clic, aucune latence. Priorité de vol : d'abord les voix relâchées (la plus faible en premier), sinon la plus ancienne.
- **Même note rejouée** → l'ancienne voix fait un fondu et une nouvelle démarre (comportement Serum/Vital).
- **Vélocité** → n'affecte pas l'amplitude par défaut ; elle se route via la matrice de modulation (comme Serum). Les presets d'usine l'utilisent.
- **MIDI** → analysé depuis les octets bruts (`MidiBufferIterator`), sans construire de `juce::MidiMessage`, donc aucune allocation possible même pour un SysEx.
