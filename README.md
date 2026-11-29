# Trailer Horn — VST3

Instrument VST3 de cuivre de trailer façon « BRAAM » : très gras, très saturé, très sale.

## Comment ça sonne

- **Source** : 3 à 9 dents de scie désaccordées par note, plus du souffle, puis un filtre cuivre 24 dB/oct qui s'ouvre d'un coup à l'attaque.
- **Blat** : à l'attaque, la note part en dessous et remonte, comme un cor qui « crache ».
- **Sub** : une octave en dessous, **en dehors de la distorsion**, pour garder des graves énormes mais pas boueux.
- **Distorsion** : suréchantillonnée 4x, pour limiter le repliement. Elle enchaîne une lampe asymétrique, un fuzz dur, un repli d'onde, une octave redressée et un écrêtage doux, puis une égalisation qui retire la bouillie et le grésillement.
- **Sortie** : un compresseur « glue » et un limiteur doux.

## Réglages

| Bouton | Rôle |
|---|---|
| Fat | Nombre de voix d'unisson et désaccord |
| Sub | Niveau du sub propre |
| Growl | Flatterzunge / rugissement (aussi sur la **molette de modulation**) |
| Brightness | Ouverture du filtre (réagit aussi à la vélocité) |
| Bend | Profondeur de la montée de hauteur à l'attaque |
| Width | Largeur stéréo de l'unisson |
| Drive | Gain d'entrée de la distorsion (jusqu'à +42 dB) |
| Saturation | Lampe asymétrique : chaleur, harmoniques paires |
| Dirt | Fuzz, repli d'onde, octave redressée : le côté sale |
| Attack / Release | Enveloppe d'amplitude (5 ms–600 ms / 50 ms–4 s) |
| Output | Volume de sortie |

Presets : Dirty Braam, Warm Tube Horn, Apocalypse, Staccato Hits, Low Growl Swell.

Astuce : joue des quintes et des octaves dans le grave (Do1 + Do2 + Sol2) avec une vélocité forte.

## Compiler le .vst3

### Option A — sans rien installer (GitHub Actions)
1. Crée un dépôt GitHub (privé si tu veux) et envoie-y tout ce dossier.
2. Le workflow `.github/workflows/build.yml` se lance tout seul. Va dans l'onglet **Actions**, ouvre le dernier build, puis télécharge l'artefact **TrailerHorn-VST3-Windows**. Une version macOS est aussi fournie.
3. Copie `Trailer Horn.vst3` dans `C:\Program Files\Common Files\VST3\`, puis relance un scan des plugins dans Cubase.

### Option B — sur ton PC
Prérequis : Visual Studio 2022 (charge de travail « Développement desktop en C++ »), CMake et Git.
```
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target TrailerHorn_VST3
```
Le plugin est créé dans `build/TrailerHorn_artefacts/Release/VST3/`.

## Écouter le moteur sans DAW
`Tools/render_demo.cpp` produit une démo WAV avec quatre BRAAM, de plus en plus sales, puis des hits staccato :
```
g++ -O2 -std=c++17 Tools/render_demo.cpp -o render && ./render demo.wav
```

Construit avec JUCE 8 : licence AGPLv3 ou licence commerciale JUCE en cas de distribution.
