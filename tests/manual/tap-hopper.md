# Tests manuels — Tap Hopper (ticket 2.17)

À faire en suivant `docs/tutorials/tap-hopper.md`. Chaque test indique l'étape du tutoriel après laquelle le faire.
Résultat à noter : `[x]` réussi, `[!]` bug (avec une ligne d'explication), `[-]` non testé (avec la raison).

## Préparation

- [X] La CI est verte sur le dernier commit de `main`.
- [X] L'éditeur est compilé en Debug (`cmake -B build -DCMAKE_BUILD_TYPE=Debug`), pour que les `assert` soient actifs.
- [X] Il est lancé depuis un terminal, à la racine du dépôt : `./build/FoxvoidEngine 2>&1 | tee /tmp/tap-hopper.log`

## Éditeur (étapes 1 à 8)

- [X] **2.2** — Étape 3 : déplacer, ancrer, détacher et redimensionner chaque panneau. L'éditeur ne s'arrête pas.
- [X] Étape 1 : la Game View est bien en portrait.
- [X] Étape 5 : le prefab enregistré contient les deux enfants (l'ouvrir par double-clic, puis le fermer).
- [X] Étape 7 : faire une partie complète, mourir, recommencer. Le meilleur score reste affiché.
- [X] Étape 7 : Stop, puis Play. Le meilleur score repart de zéro et la scène n'a pas changé.
- [X] Étape 8 : « Python 3.14.x (linux) » et trois `OK`.

## Export Linux et interruption (étape 9)

Dossier de sortie : `build_linux`.

- [X] **2.15** — Lancer l'export, cliquer sur « Cancel » pendant « Step 3/3 ». Le message est « Export cancelled », et « Close » ferme la fenêtre.
- [X] **2.15** — Relancer l'export dans le même dossier. Il réussit et le jeu se lance.
- [X] Échap ferme le jeu exporté.

## Export Windows (étape 9)

Dossier de sortie : `build_windows`.

- [X] **2.15** — Pendant l'export, fermer la fenêtre de l'éditeur. « Continue export » : l'export continue.
- [X] **2.21** — Déplacer un objet sans enregistrer, lancer l'export, fermer la fenêtre, puis « Interrupt and quit ». La question sur les modifications s'affiche.
  - [X] « Cancel » : l'éditeur reste ouvert et l'export est arrêté.
  - [X] Recommencer, puis « Save » : l'éditeur se ferme sans rester bloqué. À la réouverture, l'objet est à sa nouvelle place.
- [X] Après la fermeture, `pgrep -fa 'cmake|mingw'` n'affiche aucun processus de l'export.
- [X] Remettre l'objet à sa place et refaire l'export jusqu'au bout.
- [X] **2.9** — Copier **seulement** les fichiers listés dans `docs/building.md` sur un PC Windows sans Python, puis double-cliquer sur le `.exe`. Le jeu affiche « Python 3.11.9 (win32) » et trois `OK`.
- [X] Une partie complète fonctionne sous Windows.

## Export Web (étape 9)

Dossier de sortie : `build_web`.

- [X] **2.8** — Le jeu s'ouvre dans Firefox et dans un navigateur basé sur Chromium. Il affiche « Python 3.11.9 (emscripten) ».
- [X] Noter le résultat des trois modules. `asyncio` peut échouer : le noter, le jeu doit continuer. Les 3 sont ok.
- [X] Une partie complète fonctionne à la souris et au clavier.

## Export Android (étape 9)

Dossier de sortie : `build_android`, orientation « Portrait (Vertical) ». Journal : `adb logcat -s raylib`.

- [X] **2.15** — Cliquer sur « Cancel » pendant « Compiling APK with Gradle ». L'export s'arrête. Noter si `pgrep -fa GradleDaemon` affiche encore un processus.
- [X] Refaire l'export jusqu'au bout et installer l'APK.
- [X] **2.15** — Le jeu s'ouvre en portrait et y reste quand on tourne le téléphone.
- [X] **2.8** — Il affiche « Python 3.10.x » et trois `OK`.
- [X] Une partie complète fonctionne au doigt.
- [X] Mettre le jeu en arrière-plan, puis y revenir : il ne plante pas.

## Documentation

- [X] **2.14** — Dans Firefox, ouvrir le schéma d'architecture (`python3 tools/generate_architecture.py`, puis `mkdocs serve`) : il est lisible, en thème clair et en thème sombre, et un clic sur une carte affiche ses détails.
- [X] Le menu « Tutorials » s'affiche et ses liens fonctionnent.

## Bugs trouvés

| Test | Ce qui se passe | Suite (corrigé, ou ticket) |
|---|---|---|
| Export Web | Le lien échoue quand le chemin du projet contient un espace (« Tap Hopper »). | Corrigé dans `CMakeLists.txt`, export refait depuis l'éditeur |
| Export Web | L'image du jeu en portrait est étirée. | Corrigé dans `web/web_shell.html`, export refait depuis l'éditeur |
| Scripts | Un script modifié n'est pris en compte qu'après un redémarrage de l'éditeur. | Ticket 2.27 |
