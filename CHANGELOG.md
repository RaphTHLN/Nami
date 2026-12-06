# Changelog

Toutes les évolutions notables sont consignées ici (format [Keep a Changelog](https://keepachangelog.com/fr/), versionnage [SemVer](https://semver.org/lang/fr/)).

## [Non publié]

### Phase 6 — Interface complète
- Style néomorphique / futuriste (demande utilisateur), logo Nami et page de crédits.
- Page **Synth** :
  - Oscillateurs A et B, avec routage « → Filter ».
  - Sub / Noise.
  - Filtre, avec courbe de réponse déplaçable (glisser = cutoff / résonance).
  - Enveloppes 1–4, avec points déplaçables et niveau en direct.
  - LFO 1–4 :
    - Éditeur dessinable : points, courbes, formes prédéfinies, grille.
    - Tête de lecture en direct.
  - 4 macros.
- Page **Matrix** : les 32 slots (source, aux, destination groupée, amount, courbe, bipolaire, effacer), avec activité des sources en direct.
- Page **FX** :
  - Chaîne réordonnable par glisser-déposer ou au clavier (Alt + flèches).
  - 9 cartes d'effets réorganisées en animation selon l'ordre de la chaîne.
- **Modulation par glisser-déposer** :
  - Une poignée sur les enveloppes, les LFO et les macros se lâche sur n'importe quel knob modulable.
  - Clic droit sur un knob pour retirer une modulation.
  - Anneaux colorés par source.
- **En-tête** :
  - Navigation entre les pages.
  - Barre de presets : favori, précédent / suivant, sauvegarde.
  - Navigateur de presets : recherche, catégories, tags, favoris, suppression des presets utilisateur.
  - Volume général et VU-mètre stéréo.
  - Zoom.
- **Bas de fenêtre** :
  - Clavier virtuel (C2–C7, vélocité selon la hauteur du clic).
  - Molettes pitch (à retour) et mod.
  - Réglages de voix.
  - Le MIDI de l'interface passe par une FIFO sans verrou vers l'audio.
- **Fenêtre** :
  - Redimensionnable de 75 à 200 % à ratio fixe.
  - Taille mémorisée dans la session.
  - Rafraîchissement à 60 Hz.
- **Performance** :
  - Les reliefs statiques (cartes, puits, dômes de knobs, courbes) sont mis en cache en bitmap.
  - Lectures des paramètres sans recherche par identifiant.
  - Coût de l'interface au repos : environ 4–5 % d'un cœur, audio compris.
- **Accessibilité** :
  - Titres et descriptions sur les contrôles.
  - Sélecteurs et molettes exposés aux lecteurs d'écran.
  - Navigation au clavier : knobs, sélecteurs, chaîne d'effets.
- Tests : routage de la matrice, modèle de réponse du filtre, axe temporel de l'enveloppe, évaluation de l'LFO identique à la table audio, FIFO MIDI de l'interface, construction de l'éditeur, pages et zoom.

### Phase 5 — Effets et presets
- 9 effets globaux réordonnables, chacun avec On et Mix : Distortion (7 modèles, ×4 OS), Chorus, Phaser (4 à 12 étages), Flanger, Delay (ping-pong, sync, feedback saturé), Reverb FDN 8 lignes, Compressor (Single et OTT 3 bandes), EQ 3 bandes, Filter FX.
- 17 destinations de modulation FX (évaluées depuis la voix la plus récente ou les sources globales).
- Presets JSON v1 avec wavetables importées en base64. Bibliothèque factory et utilisateur avec recherche, tags et favoris.
- Les wavetables importées sont sauvegardées dans la session hôte.
- 30 presets d'usine (7 Bass, 6 Lead, 6 Pad, 5 Pluck, 2 Keys, 4 FX), générés par `tools/make_factory_presets.py`.
- Correctifs :
  - DC blocker sur le bruit rose.
  - Coupe-bas et DC blockers dans la reverb.
  - Avertissements -Wshadow et -Wsign-conversion.
- Tests :
  - Stabilité de chaque effet sous réglages aléatoires extrêmes.
  - Retour au silence sans denormals.
  - Bypass à mix 0.
  - Aliasing de la distortion (≤ −73 dB).
  - Écho calé sur le tempo et ping-pong.
  - RT60 de la reverb et décorrélation L/R.
  - Courbe du compresseur.
  - OTT : remontée et transparence du crossover.
  - Gains de l'EQ.
  - Ordre de la chaîne.
  - Modulation des FX.
  - Persistance de l'ordre.
  - Round-trip JSON et base64.
  - Tolérance aux presets malformés.
  - Validité et rendu des 30 presets.
  - Bibliothèque : recherche, favoris, presets utilisateur.

### Phase 4 — Modulation
- 4 enveloppes ADSR à courbes (ENV 1 = amplitude), 4 LFO dessinables (points et courbes) en modes Trig, Env ou Free, sync tempo (17 divisions) avec calage sur la position de l'hôte.
- Sources : ENV 1-4, LFO 1-4, vélocité, note, aftertouch (canal ou poly), molette, pitch bend, macros 1-4, random par note, slide (CC74).
- Matrice de 32 slots : source, aux, destination, montant bipolaire, courbe, bipolaire ; 49 destinations (oscillateurs, sub, noise, filtre, vitesses des LFO, segments des enveloppes).
- Valeurs de modulation live publiées pour l'UI (atomiques).
- Table des paramètres générée (environ 310 paramètres), recherche par id (`paramFromId`).
- Tests : sémantique normalisée, courbe, aux et bipolaire, rendu des formes LFO, divisions de sync, ENV 2 → cutoff, vélocité et aftertouch par note, Trig contre Free, mode Env, calage sur l'hôte, valeurs live, modulation au note-on, sauvegarde des formes.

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
