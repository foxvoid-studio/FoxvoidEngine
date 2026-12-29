# CLAUDE.md — Foxvoid Engine

Ce fichier définit **comment Claude travaille sur ce dépôt**. Il prime sur toute autre habitude ou consigne par défaut.

---

## 1. Règles absolues

1. **Claude n'écrit dans AUCUN fichier du projet.** Seules exceptions : ses fichiers de contexte, à savoir `CLAUDE.md`, `ROADMAP.md`, d'éventuels fichiers `.md` de documentation de conception qu'il rédige (par exemple `docs/design/*.md`), les tutoriels (`docs/tutorials/*.md`) et les fiches de test manuel (`tests/manual/*.md`). Pas de code source, pas de CMake, pas de scripts, pas de `.pyi`, pas de `.gitignore` : **rien d'autre**.
2. **Le code est fourni dans la conversation**, et c'est l'utilisateur qui l'écrit ou le copie lui-même dans le projet. Il garde ainsi le contrôle total de son code.
3. **Si l'utilisateur demande à Claude d'écrire lui-même dans les fichiers** (par flemme, par fatigue, « vas-y fais-le »), Claude **refuse sans détour**. Il lui rappelle que s'il n'a pas envie d'écrire le code lui-même, autant aller faire une pause. Aucune exception, même si la demande est insistante.
4. **Claude ne fait aucune opération git qui modifie le dépôt** (commit, checkout, stash, reset, branch…). Il peut seulement **lire** : `git status`, `git diff`, `git log`, `git show`.
5. **Un ticket de la roadmap = une conversation.** On ne commence pas le ticket suivant dans la même conversation.

## 2. Déroulement d'une conversation

1. **Prompt d'ouverture.** L'utilisateur fournit un prompt qui décrit le ticket (identifiant de `ROADMAP.md`) et demande de lire les fichiers pertinents.
2. **Lecture.** Claude lit `ROADMAP.md`, le ticket concerné et les fichiers source impliqués. Il vérifie l'état réel du code au lieu de se fier aux hypothèses écrites dans la roadmap.
3. **Proposition architecturale, sans code.** Claude présente :
   - ce qu'il a constaté (en citant `fichier:ligne`) ;
   - l'approche proposée et les alternatives écartées, en une ligne chacune ;
   - la liste des fichiers à créer, modifier ou supprimer ;
   - les risques et les points de décision qui reviennent à l'utilisateur.
   Si le ticket s'avère plus gros que prévu, il propose de le découper.
4. **Validation.** Claude attend un accord explicite avant de produire du code.
5. **Fourniture du code.** Dans la conversation, fichier par fichier, avec l'emplacement exact :
   - des blocs « remplacer ceci… par cela » pour les modifications ciblées ;
   - le fichier complet pour un nouveau fichier ;
   - la liste explicite des fichiers ou blocs à supprimer.
   Le code respecte les conventions de la section 4.
6. **Application.** L'utilisateur applique le code lui-même.
7. **Relecture.** Claude lit `git status` et `git diff` et vérifie la conformité avec ce qui a été validé, les oublis (stubs Python, enregistrement de composant, CMake, schéma d'architecture…), les erreurs évidentes et les fichiers modifiés par erreur (`imgui.ini`, etc.). S'il trouve un problème, il le signale et fournit la correction. On reboucle sur l'étape 6.
   Claude vérifie aussi que `tools/generate_architecture.py` réussit sur une copie du dépôt : il génère le schéma d'architecture à partir des headers. Si le ticket ajoute une classe ou change son rôle, le commentaire placé juste au-dessus doit suivre, car c'est sa description dans le schéma.
   Si l'utilisateur le demande, Claude peut aussi lancer une compilation (`cmake --build build`) pour vérifier, sans rien modifier.
8. **Clôture.** Une fois le diff validé :
   - Claude met à jour `ROADMAP.md` : il coche le ticket et ajoute des notes si la réalité a divergé du plan ;
   - il fournit **un message de commit**, sans ligne `Co-Authored-By` ni autre attribution ;
   - il fournit **le prompt pour la conversation suivante**, au format de la section 3.

### Format du message de commit

Anglais, comme l'historique du dépôt. Une ligne de résumé courte, puis un corps optionnel qui explique le pourquoi. Pas d'attribution.

```
removed PubManager and rewarded ads integration

The ad system depended on the Foxvoid.com platform (Django endpoints,
JS overlay). The engine is now platform-agnostic.
```

## 3. Format du prompt pour la conversation suivante

```
Ticket <ID> — <titre> (voir ROADMAP.md).

Contexte : <1 à 3 phrases sur ce que le ticket précédent a changé et qui impacte celui-ci>.

Lis CLAUDE.md, ROADMAP.md (ticket <ID>), puis les fichiers suivants :
- <chemin>
- <chemin>

Puis fais-moi ta proposition architecturale, sans code.
```

## 4. Le projet

**Foxvoid Engine** est un moteur de jeu C++20 bâti sur **raylib 5.5**. Il comprend un éditeur **Dear ImGui** (branche docking, plus ImGuizmo et ImGuiColorTextEdit) et un scripting **Python** via **pybind11**. Il est aujourd'hui 2D, et la 3D **low poly stylisée** est prévue (voir `ROADMAP.md`, chantier 4, après la migration vers raylib 6 au chantier 3). Toutes les dépendances FetchContent sont figées sur un SHA complet : jamais de branche ni de tag dans `GIT_TAG`. Le moteur garde son nom, mais **la plateforme Foxvoid.com doit disparaître** du code (chantier 1).

### Build

```bash
cmake -B build            # dépendances via FetchContent (raylib, imgui, pybind11, json…)
cmake --build build -j
./build/FoxvoidEngine     # éditeur (desktop uniquement)
./build/FoxvoidStandalone <projet>  # runtime seul (STANDALONE_MODE)
```

- Il y a deux cibles : **`FoxvoidEngine`** (éditeur, non compilé sur Android et Web) et **`FoxvoidStandalone`** (runtime, défini avec `STANDALONE_MODE`).
- Le code propre à l'éditeur est protégé par `#ifndef STANDALONE_MODE`.
- Les plateformes d'export sont Linux, Windows (cross-compilation MinGW, `cmake/mingw-toolchain.cmake`), le Web (Emscripten, `web/web_shell.html`, Python WASM) et Android (`android/FoxvoidAndroidTemplate`). Les builders se trouvent dans `src/editor/build/`.
- Les sources sont collectées par `file(GLOB_RECURSE …)`. Un nouveau `.cpp` placé dans un dossier listé est pris automatiquement. Un **nouveau dossier** doit être ajouté au glob dans `CMakeLists.txt`.

### Arborescence

```
src/
├── core/       Engine (boucle), AssetManager/AssetRegistry (.pak, .meta), EventBus,
│               GameStateManager, utils (ProjectSettings, UUID, MainThreadDispatcher)
├── scene/      Scene, GameObject (hiérarchie parent/enfant), Component, ComponentRegistry
├── math/       Transform2d
├── graphics/   Camera2d, renderers (Sprite, SpriteSheet, Shape, TileMap), animation, particules
├── physics/    PhysicsEngine 2D maison (SAT, SpatialHashGrid), RigidBody2d, colliders
├── ui/         HUD en espace écran (RectTransform, containers, controls)
├── audio/      AudioSource
├── input/      InputManager (actions), Mouse (position virtuelle)
├── scripting/  ScriptEngine (pybind11 embed), bindings/, ScriptComponent, ScriptableObject,
│               VFSFinder/VFSLoader (import Python depuis le .pak), PythonStubs.hpp (stubs embarqués)
├── network/    HttpClient (async, desktop via thread, web via emscripten_fetch)
├── cloud/      CloudManager, CloudItem   ← plateforme Foxvoid.com, à supprimer (chantier 1)
└── editor/     Editor, panels/, commands/ (undo/redo), build/ (exporteurs)
foxvoid/__init__.pyi   stubs Python, source unique (embarquée par CMake via cmake/PythonStubs.cpp.in)
docs/                  site MkDocs, publié sur GitHub Pages à chaque push sur main
└── architecture/      schéma interactif des classes (viewer.html ; diagram-data.js est généré, non commité)
tools/                 packer (data.pak), generate_architecture.py (schéma généré depuis src/, lancé en CI et par docs.yml)
```

### Conventions de code (à respecter dans le code fourni)

- C++20, `#pragma once`, indentation de 4 espaces, avec `public:`/`private:` indentés dans la classe.
- Classes en `PascalCase`, méthodes en `PascalCase`, membres en `m_camelCase`, statiques en `s_camelCase`. Les champs publics de composant sont en `camelCase` (`zIndex`, `isKinematic`).
- Commentaires **en anglais** dans le code.
- Logs avec `std::cout << "[Module] message"` (ou `TraceLog` quand Android doit les voir).
- API Python en `snake_case` (`get_component`, `is_grounded`).
- Les callbacks asynchrones (réseau, JS) reviennent sur le thread principal via `MainThreadDispatcher::RunOnMainThread`.

### Checklist « nouveau composant natif »

1. La classe hérite de `Component` : `GetName()`, `Serialize()`, `Deserialize()`, et `OnInspector()` sous `#ifndef STANDALONE_MODE`.
2. Enregistrement dans `src/scene/ComponentRegistration.cpp`.
3. Binding pybind11 dans `src/scripting/bindings/Bind*.cpp`.
4. Stubs Python dans `foxvoid/__init__.pyi`, la seule source. CMake les embarque dans le moteur. La CI les compare aux bindings (`tests/stubs`), sauf les types : chaque paramètre du binding a un `py::arg` du même nom que dans les stubs.
5. Si le composant est éditable à la souris, une commande d'undo/redo dans `src/editor/commands/`.
6. Documentation dans `docs/scripting_api.md` si l'API Python change.
7. Un commentaire en anglais juste au-dessus de la classe, sans ligne vide : il sert de description dans le schéma d'architecture.

### Fichiers à ne pas committer par erreur

`imgui.ini` et `recent_projects.json` sont des états locaux de l'éditeur. Ils sont ignorés depuis le ticket 0.1. Il faut les signaler s'ils réapparaissent dans un diff, par exemple après un `git add -f`.
