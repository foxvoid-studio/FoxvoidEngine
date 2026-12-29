# Tests manuels — Tap Hopper (ticket 2.17)

À faire en suivant `docs/tutorials/tap-hopper.md`. Chaque test indique l'étape du tutoriel après laquelle le faire.
Résultat à noter : `[x]` réussi, `[!]` bug (avec une ligne d'explication), `[-]` non testé (avec la raison).

## Préparation

- [ ] La CI est verte sur le dernier commit de `main`.
- [ ] L'éditeur est compilé en Debug (`cmake -B build -DCMAKE_BUILD_TYPE=Debug`), pour que les `assert` soient actifs.
- [ ] Il est lancé depuis un terminal, à la racine du dépôt : `./build/FoxvoidEngine 2>&1 | tee /tmp/tap-hopper.log`

## Éditeur (étapes 1 à 8)

- [ ] **2.2** — Étape 3 : déplacer, ancrer, détacher et redimensionner chaque panneau. L'éditeur ne s'arrête pas.
- [ ] Étape 1 : la Game View est bien en portrait.
- [ ] Étape 5 : le prefab enregistré contient les deux enfants (l'ouvrir par double-clic, puis le fermer).
- [ ] Étape 7 : faire une partie complète, mourir, recommencer. Le meilleur score reste affiché.
- [ ] Étape 7 : Stop, puis Play. Le meilleur score repart de zéro et la scène n'a pas changé.
- [ ] Étape 8 : « Python 3.14.x (linux) » et trois `OK`.

## Export Linux et interruption (étape 9)

Dossier de sortie : `build_linux`.

- [ ] **2.15** — Lancer l'export, cliquer sur « Cancel » pendant « Step 3/3 ». Le message est « Export cancelled », et « Close » ferme la fenêtre.
- [ ] **2.15** — Relancer l'export dans le même dossier. Il réussit et le jeu se lance.
- [ ] Échap ferme le jeu exporté.

## Export Windows (étape 9)

Dossier de sortie : `build_windows`.

- [ ] **2.15** — Pendant l'export, fermer la fenêtre de l'éditeur. « Continue export » : l'export continue.
- [ ] **2.21** — Déplacer un objet sans enregistrer, lancer l'export, fermer la fenêtre, puis « Interrupt and quit ». La question sur les modifications s'affiche.
  - [ ] « Cancel » : l'éditeur reste ouvert et l'export est arrêté.
  - [ ] Recommencer, puis « Save » : l'éditeur se ferme sans rester bloqué. À la réouverture, l'objet est à sa nouvelle place.
- [ ] Après la fermeture, `pgrep -fa 'cmake|mingw'` n'affiche aucun processus de l'export.
- [ ] Remettre l'objet à sa place et refaire l'export jusqu'au bout.
- [ ] **2.9** — Copier **seulement** les fichiers listés dans `docs/building.md` sur un PC Windows sans Python, puis double-cliquer sur le `.exe`. Le jeu affiche « Python 3.11.9 (win32) » et trois `OK`.
- [ ] Une partie complète fonctionne sous Windows.

## Export Web (étape 9)

Dossier de sortie : `build_web`.

- [ ] **2.8** — Le jeu s'ouvre dans Firefox et dans un navigateur basé sur Chromium. Il affiche « Python 3.11.9 (emscripten) ».
- [ ] Noter le résultat des trois modules. `asyncio` peut échouer : le noter, le jeu doit continuer.
- [ ] Une partie complète fonctionne à la souris et au clavier.

## Export Android (étape 9)

Dossier de sortie : `build_android`, orientation « Portrait (Vertical) ». Journal : `adb logcat -s raylib`.

- [ ] **2.15** — Cliquer sur « Cancel » pendant « Compiling APK with Gradle ». L'export s'arrête. Noter si `pgrep -fa GradleDaemon` affiche encore un processus.
- [ ] Refaire l'export jusqu'au bout et installer l'APK.
- [ ] **2.15** — Le jeu s'ouvre en portrait et y reste quand on tourne le téléphone.
- [ ] **2.8** — Il affiche « Python 3.10.x » et trois `OK`.
- [ ] Une partie complète fonctionne au doigt.
- [ ] Mettre le jeu en arrière-plan, puis y revenir : il ne plante pas.

## Documentation

- [ ] **2.14** — Dans Firefox, ouvrir le schéma d'architecture (`python3 tools/generate_architecture.py`, puis `mkdocs serve`) : il est lisible, en thème clair et en thème sombre, et un clic sur une carte affiche ses détails.
- [ ] Le menu « Tutorials » s'affiche et ses liens fonctionnent.

## Bugs trouvés

| Test | Ce qui se passe | Suite (corrigé, ou ticket) |
|---|---|---|
| | | |
