# Changelog

Toutes les évolutions notables sont consignées ici (format [Keep a Changelog](https://keepachangelog.com/fr/), versionnage [SemVer](https://semver.org/lang/fr/)).

## [Non publié]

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
