# Décisions

Choix faits là où la spec était ambiguë ou laissait de la latitude. À chaque fois, l'option la plus standard de l'industrie a été retenue.
Format : **contexte → décision (pourquoi)**.

## Build & projet

- **Récupération de JUCE** → `FetchContent`, épinglé sur le tag `8.0.15` (pas de sous-module : le repo reste léger, et le clone superficiel est reproductible grâce au tag exact).
- **Framework de test** → Catch2 `v3.16.1` via `FetchContent`, tests découverts par `catch_discover_tests`.
- **Partage du code entre plugin et tests** → bibliothèque CMake `INTERFACE` (`NamiCore`) compilée dans chaque consommateur. C'est le pattern des templates JUCE open source (Pamplejuce), et il évite de lier deux fois les modules JUCE.
- **Formats** → VST3 et Standalone partout, AU sur macOS uniquement (AU n'existe pas ailleurs). Pas de LV2/CLAP pour l'instant.
- **macOS** → cible de déploiement 11.0, binaire Universal (`arm64;x86_64`) fixé dans la CI via `CMAKE_OSX_ARCHITECTURES`.
- **Codes plugin** → fabricant `Ktba` (Kotoba Audio), plugin `Nami`, bundle id `com.kotobaaudio.nami`.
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
- **Warps** → appliqués à la phase (Sync, Bend±, PWM, Asym, Mirror, FM) ou à l'amplitude (RM, Quantize), une instanciation de boucle par mode (template, aucun branchement par échantillon).
  - *Sync* : ratio esclave 1 → 16. *Bend±* : fonction rationnelle u(1+c)/(1+cu), symétrique autour du centre de la période (aucun `pow`). *PWM* : la forme est comprimée dans une largeur 100 % → 3 %, le reste de la période tient la valeur de phase 0 (continue). *Asym* : point de cassure 50 % → 3 %. *Mirror* : fondu vers la lecture aller-retour. *FM* : modulation de **phase** (comme la plupart des synthés « FM »), profondeur max 2 cycles. *RM* : fondu de 1 vers le signal modulant. *Quantize* : quantification d'amplitude de 128 à 2 niveaux.
  - La mip est choisie sur l'incrément **effectif** (pente maximale du warp). Limite connue : les warps à discontinuité (Sync, PWM, Quantize) gardent un repliement résiduel, comme chez la concurrence. Un sur-échantillonnage optionnel de l'oscillateur est envisageable plus tard.
- **Source FM/RM** → OSC A est modulé par OSC B, et OSC B par OSC A. L'oscillateur source est calculé même s'il est coupé (on ne l'entend pas, mais il module) : c'est l'usage classique d'un modulateur muet. Si chacun module l'autre, B reçoit la sortie de A du sous-bloc précédent (retard de 16 échantillons), ce qui casse la boucle de dépendance de façon déterministe.
- **Sub** → lu dans une table de 4 formes (sinus, triangle, scie, carré) générée par séries de Fourier et mip-mappée par le même code : sans repliement, sans code DSP spécifique. Le sub suit la note jouée (plus le bend et le glide) mais pas l'accord d'OSC A.
- **Noise** → blanc, rose (filtre de Paul Kellet), brun (intégrateur à fuite), et deux « samples » **procéduraux** : Crackle (vinyle) et Digital (S&H 4 bits). Aucun fichier à charger, et chaque voix a un générateur indépendant (décorrélé).
- **Filtre SVF 24 dB** → deux étages en cascade ; le second garde Q ≤ 1 (sinon, à résonance maximale, le pic serait élevé au carré : +68 dB).
- **Ladder** → 4 pôles TPT résolus en ZDF linéaire, puis saturation `tanh` (approximation de Padé) sur l'entrée sommée avec la rétroaction, avec 6 dB de marge. La compensation partielle de perte de basses (1 + k/2) s'applique **en sortie**. « Ladder 12 » prend la sortie du 2ᵉ pôle avec la rétroaction du 4ᵉ.
- **Drive du filtre** → 0 à +24 dB dans un `tanh` avant le filtre, avec gain de compensation.
- **Detune d'unison** → courbe quadratique : demi-écart en demi-tons = d², soit ±6 ct au défaut (0,25) et ±1 demi-ton au maximum. Voix réparties linéairement en hauteur ; le panoramique alterne le signe pour ne pas corréler hauteur et position stéréo. Gain normalisé par 1/√Σg² (puissance constante pour des voix décorrélées).
- **Mono / Legato** → priorité à la dernière note, pile des touches tenues (capacité fixe de 32, sans allocation). *Mono* redéclenche les enveloppes (depuis le niveau courant) ; *Legato* ne les redéclenche que si aucune autre touche n'était tenue. Au relâchement, on revient à la dernière touche encore tenue, sans redéclenchement.
- **Glide** → temps constant (et non vitesse constante), en demi-tons linéaires. En mode *Legato*, le glide n'opère que si des touches se chevauchent. En polyphonie, la nouvelle voix glisse depuis la dernière note jouée.

## Modulation

- **Tout dans l'APVTS** → les 32 slots (source, aux, destination, montant, courbe, bipolaire), les macros, les 4 ENV et les 4 LFO sont des paramètres APVTS : sauvegarde de session, undo de l'hôte et lecture lock-free gratuits. Source, aux et destination ne sont pas automatisables (changer de routage en cours de lecture n'a pas de sens musical).
- **Sémantique de la matrice** → chaque slot ajoute `montant × courbe(source) × aux` à la valeur **normalisée** (0..1, celle de l'hôte) de la destination ; la somme est bornée à [0, 1] puis reconvertie. Un montant de 1 balaie toute la course du knob, quelle que soit l'unité ou la courbe (Hz, ms, dB) : c'est le comportement de Serum et Vital, et c'est ce que l'anneau du knob affichera.
- **Sources unipolaires** → ENV, LFO, vélocité, note, aftertouch, molette, macros, random et slide valent 0..1 ; le pitch bend vaut -1..1. Le bouton **Bipolaire** d'un slot convertit 0..1 en -1..1 (comme le « +/- » de Serum) ; c'est un 6ᵉ champ par slot, ajouté à la spec.
- **Courbe d'un slot** → exposant 2^(−2,5·c) appliqué à |source| (signe conservé) : c > 0 donne une montée rapide, c < 0 une montée lente.
- **Aux source** → multiplie la contribution (usage typique : un LFO dont la profondeur est pilotée par la molette).
- **Listes en ajout seul** → l'index des sources et des destinations est stocké dans les sessions ; on ajoute toujours en fin de liste (les FX de la phase 5 s'ajouteront à la suite).
- **Évaluation** → la liste des slots actifs est compilée une fois par bloc. Par voix et par sous-bloc de 16 échantillons, on copie la base puis on n'applique que les destinations touchées. Les montants sont lus dans les valeurs lissées (pas de zipper en automation). Les modulations au note-on (par exemple vélocité → attaque) sont appliquées **avant** le démarrage des enveloppes.
- **LFO** → forme dessinée (points et courbe par segment, même courbe exponentielle que les enveloppes) rendue en table de 2048 points sur le message thread, puis publiée par `RealtimeHandoff`. Modes : *Trig* (reset au note-on, par voix), *Env* (un seul cycle puis maintien), *Free* (une phase globale partagée par toutes les voices ; en sync tempo, transport en lecture, la phase est **calée sur la position PPQ de l'hôte**). Formes par défaut : triangle, sinus, scie descendante, carré (LFO 1 à 4).
- **Sync** → 17 divisions de 8 mesures à 1/32, pointées et triolets. En sync, moduler le *Rate* multiplie la fréquence issue du tempo par le ratio taux modulé / taux de base.
- **Aftertouch** → max(pression canal, aftertouch polyphonique de la note). **Slide** = CC74 par canal (prêt pour le MPE).
- **Retour visuel** → la valeur normalisée modulée de chaque destination (pour la voix la plus récente) et la valeur de chaque source sont publiées une fois par bloc dans des `std::atomic<float>` (ordre relaxé), et lues par l'UI sans verrou.
- **Formes LFO dans l'état** → stockées dans l'arbre APVTS (`LFO_SHAPES`, une chaîne `x,y,courbe;…` par LFO), donc sauvegardées avec la session.

## Effets

- **Chaîne globale, après la somme des voix** → les 9 effets sont des inserts master (comme dans Serum et Vital), pas des effets par voix : coût CPU constant quelle que soit la polyphonie.
- **Ordre réordonnable** → permutation de 9 indices, empaquetée sur 4 bits par slot dans un `std::atomic<uint64_t>` (écrite par le message thread, lue au début de chaque bloc). Sauvegardée dans l'état (`fxOrder`) et dans les presets. Ordre par défaut : Distortion → Filter → EQ → Chorus → Phaser → Flanger → Delay → Reverb → Compressor.
- **Activation** → chaque effet a un paramètre *On*. Un effet coupé ne coûte rien. Il est **remis à zéro quand on le rallume** : on n'entend jamais la vieille queue d'une reverb.
- **Wet/dry** → chaque effet a son *Mix*, rampé par échantillon. Flanger et phaser : mix = 1 correspond au mélange classique 50/50 (c'est la somme sec + retardé qui crée les creux).
- **Distortion** → 7 modèles. Tube (asymétrique, harmoniques paires), Soft clip, Hard clip, Diode, Fold tournent en **suréchantillonnage ×4** (demi-bande IIR polyphase de JUCE, phase quasi linéaire inutile pour un insert de synthé). Crush et Downsample tournent au taux de base : leur repliement *est* le son. Drive 0..+36 dB avec compensation 1/√gain, tone low-pass, DC blocker.
- **Chorus** → 2 taps par canal, LFO sinus en quadrature entre L et R. **Flanger** → LFO triangle et feedback bipolaire. **Phaser** → 4/6/8/12 all-pass du 1ᵉʳ ordre balayés exponentiellement (±3 octaves autour de la fréquence), coefficients mis à jour tous les 16 échantillons.
- **Delay** → jusqu'à 4 s, sync tempo (mêmes 17 divisions que les LFO) ou libre. Dans la réinjection : low-pass (tone), passe-haut fixe 60 Hz et saturation douce, si bien qu'un feedback de 100 % sonne indéfiniment sans exploser. Un changement de temps glisse sur 50 ms, comme une bande. En ping-pong, l'entrée mono part à gauche puis rebondit.
- **Reverb FDN** → 8 lignes (longueurs non commensurables de 30 à 68 ms × taille), matrice de Hadamard normalisée, 4 diffuseurs all-pass en entrée. Gain par ligne calculé depuis le RT60 (−60 dB après *Decay* secondes), amortissement low-pass par ligne, modulation lente des longueurs (±0,4 ms) contre le son métallique. **Coupe-bas 60 Hz en entrée et DC blockers en sortie** : un FDN à longue décroissance a un gain énorme aux très basses fréquences (le bruit rose faisait apparaître un offset DC, trouvé par les tests des presets).
- **Compresseur** → *Single* : feed-forward, détection crête liée en stéréo, knee de 6 dB, makeup. *OTT* : 3 bandes (88 Hz / 2,5 kHz, Linkwitz-Riley 4ᵉ ordre ; la bande grave passe dans un all-pass à 2,5 kHz pour que la somme soit plate). Dans chaque bande, compression descendante au-dessus du seuil (ratio 20:1) et montante sous seuil −24 dB (ratio 3:1, +24 dB max, coupée sous −90 dB). *Depth* met à l'échelle les gains en dB, comme l'OTT de référence. Les ratios montant et descendant sont fixes. À depth 0, la somme des bandes est transparente (vérifié : < 0,1 dB).
- **EQ** → low shelf, peak, high shelf (RBJ). Coefficients recalculés seulement quand un réglage change.
- **Filter FX** → réutilise le `VoiceFilter` du synthé (SVF et ladder), avec les mêmes types.
- **Modulation des FX** → 17 destinations FX ajoutées en fin de liste. La matrice est évaluée une fois par bloc avec les sources de la **voix la plus récente**, ou avec les sources globales (macros, molette, pitch bend, LFO en mode Free) quand aucune voix ne joue. Une enveloppe ou une vélocité module donc les FX « à la mono », ce qui est la convention habituelle.
- **Tail** → `getTailLengthSeconds() = 20 s` (reverb et delay).

## Presets

- **Format** → JSON versionné (`"format": "nami-preset", "version": 1`), extension `.namipreset`. On ne stocke que les paramètres **différents du défaut**, par **id texte** et en **valeur réelle** (Hz, ms…), pas en normalisé. À la lecture, un id inconnu est ignoré, une valeur hors plage est bornée, les choix sont arrondis, un paramètre absent prend son défaut. Un preset survit donc aux ajouts de paramètres, et un preset écrit par une version plus récente est refusé proprement.
- **Wavetables importées** → frames sources (avant mip-mapping) en float32 little-endian **base64** (environ 11 Ko par frame). Les tables d'usine ne sont référencées que par leur index de choix (liste en ajout seul). Les mêmes données sont gardées dans l'état de session (`USER_TABLES`) : une session hôte se rouvre avec ses tables importées, sans dépendre du fichier .wav d'origine.
- **Chargement** → tous les paramètres absents reviennent à leur défaut (le preset décrit le son entier). Chaque changement est encadré par begin/endChangeGesture pour l'automation et l'undo de l'hôte. Le nom du preset courant est gardé dans l'état.
- **Bibliothèque** → presets d'usine compilés dans le binaire (BinaryData), donc en lecture seule. Presets utilisateur dans `<AppData>/Nami/Presets/<Catégorie>/<Nom>.namipreset`, favoris dans `<AppData>/Nami/favourites.json` (clés `factory/<nom>` ou `user/<chemin relatif>`). Recherche : tous les mots doivent apparaître dans nom, auteur, catégorie ou tags (insensible à la casse) ; filtres par catégorie, tag et favoris. Catégories fixes : Bass, Lead, Pad, Pluck, Keys, FX, Sequence, Other.
- **Banque d'usine** → générée par `tools/make_factory_presets.py`, la source lisible et versionnée des 30 presets. Le script vérifie que sa liste de destinations a la même taille que celle du C++. Un test charge chaque preset dans le processeur et vérifie qu'un accord rendu est fini, audible, sans DC et sous 2,5 de crête.

## Interface

- **Style néomorphique / futuriste (remplace le skeuomorphisme de la spec)** → **demande explicite de l'utilisateur** après la maquette « studio 70-80 », qu'il a rejetée. Tout est moulé dans une seule surface gris-lavande (`#E4E6EE`). Chaque élément est **en relief** (ombre claire en haut à gauche, ombre bleutée en bas à droite) ou **en creux** (mêmes ombres à l'intérieur). La couleur est réservée aux données et aux états : dégradé indigo → cyan pour les valeurs et les tracés lumineux, vert pour « allumé », une couleur par famille de sources de modulation.
- Abandonnés avec l'ancien style : aluminium brossé, noyer, vis, LCD ambre, CRT phosphore et VU à aiguille. Leurs équivalents :
  - Afficheur de wavetable dans un puits en creux.
  - Read-outs en pilule creuse.
  - LEDs en points lumineux.
  - Interrupteurs en bouton power rond (enfoncé quand actif).
- La lumière unique en haut à gauche, les tokens centralisés (`Theme.h`) et le LookAndFeel unique sont conservés.
- **Knob** → puits circulaire en creux, arc de valeur lumineux (depuis le centre pour les paramètres bipolaires), dôme en relief et point d'index lumineux. Les anneaux de modulation sont dessinés à l'extérieur du puits.
- **Typographie** → Montserrat SemiBold/Bold (géométrique, comme le kit de référence) et Noto Sans Mono pour les valeurs. Les deux sont sous SIL OFL et embarquées.
- **Contraste** → texte `#555A7C` sur la surface : 5,6:1. Titres : 9,1:1. Le gris clair (3,4:1) n'est utilisé que pour les légendes non essentielles.
- **Performance** → les ombres floues sont coûteuses : les cartes de module sont mises en cache (`setBufferedToImage`) et ne sont redessinées qu'au redimensionnement.

- **Pages plutôt que tiroirs superposés** → la matrice et les effets occupent la zone des modules (Synth / Matrix / FX), avec une entrée animée façon tiroir. L'en-tête et le clavier restent visibles. Une matrice de 32 lignes et 9 cartes d'effets ne tiennent pas lisiblement dans un tiroir partiel à 100 %.
- **Canevas de conception fixe 1280 × 920, mis à l'échelle par une transformation** → une seule mise en page pour toutes les tailles de 75 à 200 %. La taille est mémorisée dans la session et bornée à l'écran au démarrage.
- **Pas d'OpenGL** → le rendu logiciel de JUCE suffit une fois les reliefs statiques mis en cache en bitmap (environ 4–5 % d'un cœur au repos). Un contexte OpenGL apporte des problèmes connus selon les hôtes et sous Linux, sans gain mesurable ici.
- **LFO Trig / Env sans note** → pas de tête de lecture : ces LFO n'existent que dans une voix. Les LFO Free tournent en permanence.
- **Modulation par glisser-déposer** → lâcher une source sur un knob crée un slot dans la matrice (le premier libre, ou celui qui fait déjà ce routage) avec un amount de 50 %. Le réglage fin se fait dans la page Matrix ; le clic droit sur un knob retire une modulation.
- **Clavier virtuel et molettes** → leurs messages MIDI passent par une FIFO sans verrou (512 événements), appliquée en début de bloc audio.
