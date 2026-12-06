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
