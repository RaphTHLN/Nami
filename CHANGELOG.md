# Changelog

Toutes les évolutions notables sont consignées ici (format [Keep a Changelog](https://keepachangelog.com/fr/), versionnage [SemVer](https://semver.org/lang/fr/)).

## [Non publié]

### Phase 3 — Moteur complet
- OSC B, unison 1-16 (detune, blend, spread stéréo, phase aléatoire), 9 warps (Sync, Bend±, PWM, Asym, Mirror, FM, RM, Quantize) avec choix de mip sur l'incrément effectif.
- Sub (sinus, triangle, scie, carré, à -1 ou -2 octaves) sans repliement ; Noise (blanc, rose, brun, crackle, digital).
- Filtres : SVF ZDF (LP/HP/BP/Notch, 12 et 24 dB) et ladder 4 pôles saturé (12 et 24 dB) ; drive, mix, suivi de clavier ; routage vers le filtre réglable par source.
- Modes Poly, Mono, Legato ; glide Always ou Legato.
- Benchmark CPU (`NamiBench`).
- Tests : réponses des filtres, stabilité à résonance max avec cutoff modulé à chaque bloc (10 s, tous les types), absence de dénormaux, warps, FM avec B muet, octaves du sub, spectre du bruit rose, stéréo de l'unison, stress 16 notes × 2 osc × 16 voix, routage, mono, legato et glide.

### Phase 2 — Moteur minimal
- Table déclarative des paramètres (`ParamSpecs`) qui génère l'APVTS ; snapshot lock-free par bloc.
- Wavetables 2048 × jusqu'à 256 frames, 11 mip-maps par octave générées par FFT, interpolation Hermite dans la frame et linéaire entre frames.
- 10 tables d'usine procédurales (Basic Shapes, PWM, Harmonic Sweep, Formant, FM Growl, Sync Saw, Wavefold, Digital, Spectral, Organ) et import .wav.
- `RealtimeHandoff` : publication lock-free des tables vers le thread audio, libération différée côté message thread.
- Enveloppe ADSR avec courbe par segment, retrigger sans clic, kill en 3 ms.
- Moteur polyphonique : 24 voix physiques, polyphonie 1-16, vol de voix en fondu, MIDI à l'échantillon près, sustain, pitch bend.
- Tests : aliasing par FFT (toutes les notes testées sous −94 dB, contre −22 dB pour une scie naïve), mip-maps, DC, NaN, enveloppes, polyphonie, sustain, précision MIDI.

### Phase 1 — Squelette
- Projet CMake + JUCE 8.0.15 (VST3, Standalone, AU sur macOS), C++20.
- Cible partagée `NamiCore` (src/dsp, src/state, src/ui, src/plugin), utilisée par le plugin et les tests.
- Processeur vide (sortie stéréo, entrée MIDI) avec `AudioProcessorValueTreeState` et volume master.
- Tests Catch2 de fumée : instanciation, rendu de silence, aller-retour de l'état, création de l'éditeur.
- CI GitHub Actions Linux / macOS Universal / Windows, avec tests et pluginval.
