# Changelog

Toutes les évolutions notables sont consignées ici (format [Keep a Changelog](https://keepachangelog.com/fr/), versionnage [SemVer](https://semver.org/lang/fr/)).

## [Non publié]

### Phase 1 — Squelette
- Projet CMake + JUCE 8.0.15 (VST3, Standalone, AU sur macOS), C++20.
- Cible partagée `NamiCore` (src/dsp, src/state, src/ui, src/plugin), utilisée par le plugin et les tests.
- Processeur vide (sortie stéréo, entrée MIDI) avec `AudioProcessorValueTreeState` et volume master.
- Tests Catch2 de fumée : instanciation, rendu de silence, aller-retour de l'état, création de l'éditeur.
- CI GitHub Actions Linux / macOS Universal / Windows, avec tests et pluginval.
