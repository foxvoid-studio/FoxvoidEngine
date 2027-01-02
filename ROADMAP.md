# ROADMAP — Foxvoid Engine

> Chaque ticket = une conversation (voir `CLAUDE.md`). Un ticket qui déborde est découpé, pas prolongé.
> Les constats ci-dessous ont été faits le 2026-12-22 et sont **à revérifier au début de chaque ticket** : le code fait foi.
> Statuts : `[ ]` à faire · `[~]` en cours · `[x]` terminé · `[-]` abandonné (avec la raison).

**Ordre des chantiers :**

| Chantier | Objet | Résultat attendu |
|---|---|---|
| 0 | Filet de sécurité | Builds figés et CI verte |
| 1 | Moteur agnostique | Plus aucune dépendance à Foxvoid.com |
| 2 | Fragilités du dépôt | Base 2D saine |
| 3 | Migration vers raylib 6 | Même moteur 2D, sur raylib 6 |
| 4 | 3D low poly stylisée | **v1.0** |

**Définition de la v1.0 :** une petite scène low poly avec un personnage animé, de la physique, des ombres, du brouillard, un HUD 2D et du son, scriptée entièrement en Python et exportée sur Linux, Windows, Web et Android.

Toute idée qui ne sert pas cette définition va dans la section « Après la v1 ».

### Règles valables pour tous les tickets
- La CI est verte avant de clore un ticket.
- **Aucune rétrocompatibilité avant la v1.0.** Le moteur n'est pas encore en v1.0 et aucun jeu important n'en dépend. L'API C++, l'API Python, `project.json` et les formats de scène et d'assets peuvent changer librement :
  - pas de lecture d'anciens formats, de migration, d'alias, de fonction dépréciée ni de double chemin de code ;
  - quand une API change, l'ancienne est **supprimée** dans le même ticket ;
  - les projets de test et d'exemple, les templates de scripts et le smoke test sont adaptés dans le même ticket.
- Les **fonctionnalités** 2D continuent de marcher, même si leur API ou leur format change.
- Les « quatre cibles » sont **Linux, Windows, Web et Android**.
- Toute modification de l'API Python met à jour les stubs et la documentation dans le même ticket.
- Les opérations git sont faites par l'utilisateur. Claude ne propose que les commandes.

---

## Chantier 0 — Filet de sécurité

**Objectif :** pouvoir supprimer et refactorer sans casser le moteur à l'aveugle.

### [x] 0.1 — Sort des modifications non commitées
Au 2026-12-22, `ProjectSettings.*` (profils cloud dev/prod) et `PubManager.cpp` (pont JS pour les pubs) contiennent du travail non commité qui concerne exactement ce qui va être supprimé. (`PubManager` n'existe plus depuis le 1.1 ; `ProjectSettings` est traité au 1.4.)
- Décision de l'utilisateur : archiver ce travail sur une branche (par exemple `archive/foxvoid-platform`) ou l'abandonner.
- Avant d'archiver sur le dépôt public, vérifier que ce travail ne contient ni token ni clé.
- **Fini quand :** `main` part d'un arbre propre.
- **Fait le 2026-12-22.** Le travail est **abandonné** (`git restore`), sans archive. Il ne contenait ni token ni clé. Il ajoutait une migration de l'ancien format `cloud`, qui de toute façon est interdite avant la v1.0.
- Une partie du 2.1 a été avancée ici : `imgui.ini` et `recent_projects.json` sont sortis du suivi (`git rm --cached`) et ajoutés au `.gitignore`. Sans ça, `imgui.ini` resalissait l'arbre à chaque lancement de l'éditeur.

### [x] 0.2 — Figer les dépendances
- Plusieurs dépendances FetchContent suivent des branches mouvantes : imgui `docking`, rlImGui `main`, ImGuizmo `master`, ImGuiColorTextEdit `master` et portable-file-dialogs `main`. Il faut les **figer sur des commits précis**.
- Figer aussi raylib sur sa version **actuelle**. La montée de version se fait au chantier 3, pas ici.
- **Fini quand :** plus aucune dépendance ne pointe vers une branche, et un build depuis zéro donne exactement les mêmes versions.
- **Fait le 2026-12-22.** Les huit dépendances Git sont figées sur un SHA complet, y compris celles qui étaient sur un tag (un tag peut être déplacé). Chaque SHA porte un commentaire avec son repère (tag et date) :
  - raylib `c1ab645` (5.5), json `9cca280` (v3.11.3), pybind11 `8a099e4` (v2.11.1) ;
  - imgui `59cd7cafc` (v1.93.1-docking+89), rlImGui `5c17e70`, ImGuizmo `5b473bc`, ImGuiColorTextEdit `ca2f9f1`, pfd `c12ea8c`.
- `FetchContent_Populate` (déprécié, CMP0169) est remplacé par `FetchContent_MakeAvailable`. Pour ImGuizmo, `SOURCE_SUBDIR` pointe vers un dossier qui n'existe pas, afin de ne pas ajouter son propre projet CMake.
- Les exports sont aussi couverts : chaque export relance FetchContent dans le dossier de build du projet (`Build.cpp:75`).
- Ajout de `docs/building.md` (versions des toolchains hors CMake : emsdk 5.0.7, NDK, MinGW, Python). Ce fichier n'est pas encore dans `mkdocs.yml` : à faire au 1.5.
- Vérification : configure et build depuis un dossier vide ; les deux cibles compilent et les SHA récupérés sont exactement ceux ci-dessus. Pas de CI à ce stade (elle arrive au 0.3).
- Décision : pybind11 reste en v2.11.1, qui fonctionne avec Python 3.14 à l'exécution. Le passage en 3.x devient le ticket 2.8.

### [x] 0.3 — CI de compilation et smoke test
- Aujourd'hui, la seule CI déploie la documentation MkDocs.
- Ajouter un workflow GitHub Actions qui compile `FoxvoidEngine` et `FoxvoidStandalone` sous Linux.
- Ajouter un **smoke test obligatoire** : le Standalone charge un projet minimal, exécute un script Python, tourne N frames et quitte avec le code 0. Prévoir un affichage virtuel (Xvfb, par exemple) sur le runner.
- Ajouter le build Web si son coût est raisonnable. À défaut, il doit être en place avant le chantier 3.
- **Fini quand :** la CI est verte sur `main` et devient rouge si le script Python de test échoue.
- **Fait le 2026-12-22.** `.github/workflows/ci.yml` (push et pull request sur `main`, `ubuntu-24.04`, environ 4 minutes sans cache) compile les deux cibles, puis lance le smoke test sous `xvfb-run`.
  - Les exceptions Python étaient affichées puis ignorées : le Standalone renvoyait toujours 0. Ajout de l'option **`--frames N`**, qui arrête la boucle après N frames et sort par l'arrêt normal du moteur, et de `ScriptEngine::ReportError`, qui compte les erreurs de script. Avec `--frames`, une erreur ou plus donne le code de sortie 1. Sans `--frames`, rien ne change.
  - `ReportError` est appelé dans les `catch` d'exécution de `ScriptComponent` (chargement, `Deserialize`, `start`, `update`, callbacks) et dans `ScriptEngine::Initialize`. Le hot reload, la restauration de propriétés, `ScriptableObject` et `DataManager` affichent toujours sans compter.
  - Le projet `tests/smoke/` est lu depuis le disque, sans `.pak`, et doit être lancé depuis son dossier, parce que les chemins `assets/...` sont relatifs au dossier courant. Ses `.meta` sont committés, avec des UUID fixes. La CI vérifie le code de sortie et le marqueur `[SmokeTest] OK`, qui détecte un script qui n'a jamais tourné.
  - Ajout hors plan : une **vérification négative**. Avec `FOXVOID_SMOKE_FAIL=1`, le script lève une exception et l'étape exige un code de sortie non nul. Le critère « rouge si le script échoue » est ainsi vérifié à chaque run.
  - Décisions : les actions GitHub sont figées sur un SHA complet (`actions/checkout` v7.0.1), comme FetchContent. Pas de cache pour l'instant. Le build Web devient le ticket 0.4.
  - Limite : le chemin réellement exporté (`.pak` et `VFSFinder`) n'est pas couvert par le smoke test. Voir le 0.4.

### [x] 0.4 — Build Web en CI
Découpé du 0.3. À faire avant le chantier 3.
- Ajouter un job qui compile `FoxvoidStandalone` avec Emscripten, sur la version d'emsdk de `docs/building.md` (5.0.7), avec ses actions figées sur un SHA.
- Obstacle : le lien fait un `--preload-file ${CMAKE_BINARY_DIR}/data.pak` (`CMakeLists.txt`), et ce fichier n'est produit que par l'exporteur de l'éditeur. Il faut choisir entre :
  - un `data.pak` factice, pour compiler seulement ;
  - un empaqueteur en ligne de commande, qui couvrirait aussi le chemin `.pak` du smoke test desktop.
- Facultatif : exécuter le build Web dans un navigateur headless.
- **Fini quand :** la CI compile la cible Web à chaque push et pull request sur `main`, et reste verte.
- **Fait le 2026-12-22.** C'est l'empaqueteur en ligne de commande qui a été retenu.
  - **Empaquetage** : l'écriture du pak sort de `Build::RunThread` et va dans `src/core/assets/PakWriter.*`, qui reçoit une fonction donnant l'UUID d'un asset.
    - L'éditeur lui passe `AssetRegistry::GetUUIDForPath`, qui crée toujours les `.meta` manquants.
    - La nouvelle cible **`FoxvoidPacker`** (`tools/packer/main.cpp`, desktop natif uniquement, dépend seulement de nlohmann) lit les `.meta` et échoue s'il en manque un. L'empaquetage ne modifie donc pas le projet.
    - Les fichiers sont triés, donc le pak est reproductible. Un chemin de plus de 255 caractères est une erreur au lieu d'une troncature silencieuse.
    - Un `static_assert(sizeof(PakEntry) == 280)` garantit le format entre l'hôte et le WASM.
    - Au passage, l'ancien `throw std::runtime_error`, que le `catch(filesystem_error&)` n'attrapait pas, ne peut plus faire planter l'éditeur.
  - **CI, job `linux`** : il empaquette `tests/smoke` avant tout run (le run génère `foxvoid/__init__.pyi`, sans `.meta`). Il relance ensuite le smoke test depuis un dossier qui ne contient que `data.pak`, sans argument de projet (VFS et `VFSFinder`), puis envoie le pak en artifact (`upload-artifact` v7.0.2, figé sur un SHA).
  - **CI, job `web`** (`needs: linux`) : emsdk cloné dans `vendor/emsdk` au commit du tag 5.0.7, puis `emsdk install/activate 5.0.7`. Il récupère le pak (`download-artifact` v8.0.2), configure avec les options du `WebBuilder`, compile `FoxvoidStandalone` et vérifie que `.html`, `.js`, `.wasm` et `.data` existent.
  - **CMake** : `LINK_DEPENDS` sur `data.pak`. Le jeu Web est relinké quand seuls les assets changent, ce qui n'arrivait pas avant (un export pouvait garder d'anciens assets), et un pak absent donne une erreur claire. Il n'y a pas de contrôle au configure, parce que l'éditeur configure avant d'empaqueter. Ajout de `URL_HASH SHA256` sur les zips Python Windows et WASM.
  - **Bug trouvé par le smoke test `.pak` et corrigé ici** (la correction est courte, donc pas de 0.5). `ScriptComponent::LoadScript` retrouvait la classe en lisant le `.py` sur le disque. En mode pak, il retombait sur le nom du fichier, donc **tout jeu exporté dont la classe ne portait pas le nom du fichier était cassé**. Il lit maintenant la source depuis le VFS quand le jeu est empaqueté.
  - `WebBuilder` n'exige plus `vendor/python_wasm`, que CMake télécharge lui-même.
  - Vérification en local : desktop (pack, smoke test disque, test négatif, smoke test `.pak`, `.meta` manquant qui donne une erreur) et build Web complet avec emsdk 5.0.7. La CI GitHub doit encore le confirmer au premier push.
  - À noter pour plus tard : `ScriptComponent::Deserialize` ignore le `className` de la scène, et la classe est toujours redétectée depuis la source (la première ligne `class `). Avec plusieurs classes dans un fichier, seule la première est trouvée. À revoir avec le format de scène (chantier 2).
  - Reporté : exécution du build Web dans un navigateur headless, et le cache de CI (deux builds complets à la suite).

---

## Chantier 1 — Rendre le moteur agnostique de la plateforme Foxvoid.com

**Objectif :** plus aucune dépendance à Foxvoid.com (API Django, login JWT, pubs, `window.FoxvoidConfig`). Le moteur garde son nom, **Foxvoid Engine**, ainsi que le module Python `foxvoid`.

**À conserver :** `HttpClient` et son binding Python. Il est générique, et chaque jeu pourra parler à son propre backend.

**Hors périmètre :** les URLs `github.com/foxvoid-studio/...` dans `CMakeLists.txt`, qui hébergent les dépendances Python Windows et WASM. C'est de l'hébergement de dépendances, pas la plateforme (voir 2.2).

**Principe d'ordre :** on retire d'abord le code qui *utilise* le cloud (éditeur), puis le code qui le *fournit*, puis sa configuration.

### [x] 1.1 — Supprimer `PubManager` (publicités récompensées)
- Fichiers concernés : `src/network/PubManager.*`, l'appel `PubManager::Initialize()` dans `src/core/Engine.cpp`, le binding dans `src/scripting/bindings/BindNetwork.cpp`, et les stubs (`PythonStubs.hpp` et `foxvoid/__init__.pyi`).
- Cette suppression fait aussi disparaître une injection de commande : `system("xdg-open ...")` est appelé avec un `placementId` non échappé.
- **Fini quand :** les deux cibles compilent et `grep -ri "PubManager\|RewardedAd\|showFoxvoidAd" src foxvoid docs` ne renvoie plus rien.
- **Fait le 2026-12-23.** Suppression sèche, sans stub de compatibilité : un script qui appelle `foxvoid.PubManager` lève désormais une `AttributeError`. Ce changement d'API est assumé avant la v1.0.
  - Il n'y avait rien à retirer dans `docs/scripting_api.md` ni dans `web/web_shell.html`. `window.showFoxvoidAd` était fourni par la page de la plateforme, pas par le shell.
  - Aucun changement CMake : le glob `src/network/*.cpp` utilise `CONFIGURE_DEPENDS`, et `httplib.h` reste, puisque `HttpClient.cpp` s'en sert.
  - La copie des stubs dans `tests/smoke/assets/scripts/foxvoid/` n'est pas suivie par git : le moteur la régénère depuis `PythonStubs.hpp` au chargement du projet.
  - `PyAsyncContext` et `EXECUTE_PYTHON_CALLBACK` restent dans `BindNetwork.cpp`, car le code Cloud s'en sert encore. Ils partent au 1.3 s'ils n'ont plus d'utilisateur. *(Corrigé au 1.3 : les bindings `HttpClient` s'en servent aussi, ils restent.)*

### [x] 1.2 — Supprimer l'authentification dans l'éditeur
- Fichiers concernés : le menu « Cloud » et la popup « Cloud Login » dans `src/editor/MainMenuBar.cpp`, et l'auto-login par refresh du token dans `src/editor/Editor.cpp` (vers les lignes 178 à 220).
- Retirer aussi `GetLocalAccessToken`, `GetLocalRefreshToken`, `SaveLocalAuth` et le fichier `.foxvoid_auth.json`. Si l'une de ces fonctions est encore appelée par `CloudManager`, sa suppression attend le 1.3.
- **Fini quand :** l'éditeur s'ouvre, charge un projet et n'émet plus aucune requête réseau au démarrage.
- **Fait le 2026-12-23.** `CloudManager` n'appelait aucune des trois fonctions d'auth : elles sont supprimées entièrement, avec la ligne `.foxvoid_auth.json` du `.gitignore` que génère `CreateNewProject`.
  - Le second appel à `CloudManager::Initialize` dans `Editor::OnProjectLoaded` est retiré aussi. Sans JWT sur desktop, il n'avait plus d'effet. `Editor.cpp` ne dépend plus ni de `cloud/` ni de `HttpClient`. Seul reste l'appel de `src/main.cpp`, qui part au 1.3.
  - `CloudManager::SetAuthData` n'a plus d'appelant. On la laisse dans `src/cloud/` pour le 1.3. Dans l'éditeur, `IsAuthenticated()` vaut désormais toujours `false`.
  - `MainMenuBar.cpp` inclut maintenant `<algorithm>` et `<cstring>` explicitement, à la place de `<thread>`, `<atomic>` et `<mutex>`, qui ont été retirés du header.
  - Les anciens projets peuvent contenir un `.foxvoid_auth.json` avec de vrais tokens. Le moteur ne le lit plus : il faut le supprimer à la main.

### [x] 1.3 — Supprimer `CloudManager` et `CloudItem`
- Fichiers concernés : `src/cloud/` (le dossier entier), le glob `src/cloud/*.cpp` dans `CMakeLists.txt`, les bindings `CloudManager`/`CloudItem` dans `BindNetwork.cpp` (dont `push/pull_scriptable_object` et `pull_inventory`), et `CloudManager::Initialize` dans `src/main.cpp`.
- Dans l'éditeur, `ProjectPanel.cpp` contient le template de script « Cloud Item Class », `IsCloudItemFile` et `ScriptType::CloudItem`.
- Le code EM_JS qui lit `window.FoxvoidConfig` (JWT et game key) part aussi.
- `ScriptableObject` reste. Seule sa synchronisation cloud disparaît.
- Conséquence assumée : `push_save`/`pull_save` n'ont plus d'équivalent tant que le `SaveManager` local n'existe pas (voir « Après la v1 »).
- **Fini quand :** les deux cibles compilent et `grep -r "CloudManager\|CloudItem\|FoxvoidConfig" src foxvoid` ne renvoie plus rien.
- **Fait le 2026-12-23.** Suppression sèche du dossier `src/cloud/`, sans stub de compatibilité : un script qui hérite de `CloudItem` ou appelle `CloudManager` lève désormais une erreur. C'est assumé avant la v1.0.
  - Contrairement à la note du 1.1, `PyAsyncContext`, `EXECUTE_PYTHON_CALLBACK` et `SAFE_GIL_ACQUIRE` **restent** : les bindings `HttpClient.get/post` s'en servent. Le champ `extra` de `PyAsyncContext` n'a plus d'utilisateur, mais il est gardé, car il ne coûte rien.
  - Sont partis avec le Cloud : `JsonToPyObject`, qui ne servait qu'à `pull_inventory`, et les includes `ScriptableObject.hpp` et `cloud/*` de `BindNetwork.cpp`.
  - Le code EM_JS `FoxvoidConfig` n'existait que dans `CloudManager.cpp`. `web/` n'en contenait aucune trace.
  - Après la suppression du glob, un dossier de build déjà configuré doit être reconfiguré (`cmake -B build`).
  - `ProjectSettings::GetApiUrl`, `GetGameSlug` et `GetGameKey` n'ont plus d'appelant. Ils partent au 1.4.

### [x] 1.4 — Nettoyer `ProjectSettings` et le format `project.json`
- Retirer la section `cloud`, ainsi que `api_url`, `game_slug`, `game_key` et les fallbacks `https://foxvoid.com`.
- Aucun code pour les anciens `project.json` : les projets de test qui contiennent une clé `cloud` sont nettoyés à la main.
- `CreateNewProject` ne doit plus générer de section `cloud`.
- **Fini quand :** un nouveau projet se crée, se sauvegarde et s'ouvre sans erreur, et `grep -rniw "cloud" src foxvoid` ne renvoie plus rien.
- **Fait le 2026-12-23.** Les six accesseurs `Get`/`Set` `ApiUrl`, `GameSlug` et `GameKey` sont supprimés, de même que la section `cloud` de `CreateNewProject`. `ProjectHubPanel` et `tests/smoke/project.json` n'avaient pas besoin de changer.
  - Ajout hors plan : l'exemple `https://foxvoid.com/...` d'un commentaire de `HttpClient.cpp` est remplacé par `example.com`. Il n'en reste plus aucune occurrence dans `src`.
  - Limite connue : `Save()` réécrit `s_config` tel quel. Un ancien projet qui a une section `cloud` la conserve donc jusqu'à ce qu'on la retire à la main. C'est voulu : pas de migration.
  - Vérification : création, sauvegarde et réouverture d'un projet dans l'éditeur ; le `project.json` généré n'a pas de clé `cloud`.

### [x] 1.5 — Audit final, secrets et documentation
- Grep global **par mot entier**, sinon `ads` trouve `loads` et `threads` :
  - `grep -rniw "jwt\|game_key\|game_slug\|ads" src foxvoid docs web`
  - `grep -rni "foxvoid\.com" .` (hors `.git` et dossiers de build)
  - relire à la main les résultats de `token`, car des parseurs peuvent utiliser ce mot légitimement.
- **Secrets :** vérifier que l'historique git public ne contient ni `.foxvoid_auth.json`, ni `game_key`, ni JWT, par exemple avec `git log --all --oneline -- .foxvoid_auth.json` et `git log --all --oneline -G"game_key"`. Un secret trouvé est **révoqué** ; le retirer de l'historique ne suffit pas.
- Mettre à jour `README.md`, `docs/index.md`, `docs/scripting_api.md`, `mkdocs.yml` et les stubs. Ajouter `docs/building.md` (créé au 0.2) à la navigation de `mkdocs.yml`.
- Vérifier `web/web_shell.html` et le template Android pour y chercher des restes éventuels.
- **Fini quand :** chaque résultat restant des greps est justifié, aucun secret actif n'est exposé et la documentation correspond au code.
- **Fait le 2026-12-23.** Le chantier 1 était déjà propre dans le code. Le ticket se limite à la navigation MkDocs et à la resynchronisation des stubs.
  - **Greps.** Le grep par mot entier ne renvoie rien. `foxvoid.com` n'apparaît que dans `CLAUDE.md` et `ROADMAP.md`, qui décrivent le chantier. Tous les résultats de `token` sont dans `src/network/httplib.h`, une bibliothèque tierce (parseurs HTTP, `set_bearer_token_auth`). Un grep plus large (`cloud`, `FoxvoidConfig`, `login`, `api_url`…) sur `src foxvoid docs web android tools tests .github cmake` ne trouve que `<cloud-backup>` dans `data_extraction_rules.xml` : c'est la règle de sauvegarde Android par défaut, sans rapport avec la plateforme.
  - **Secrets (`git log --all`, toutes les branches, dont `gh-pages` et `experimental-3d`).** `.foxvoid_auth.json` n'a jamais été commité. `game_key` n'apparaît que dans du code ou avec la valeur `""`. La seule valeur de `api_url` est `http://127.0.0.1:8000`. Il n'y a ni JWT (motif `eyJ…`), ni `access_token`/`refresh_token`, ni en-tête `Bearer` avec une valeur. **Rien à révoquer.** L'ancien `recent_projects.json` reste dans l'historique avec des chemins locaux : ce n'est pas un secret, et on le laisse.
  - **Web et Android.** `web/web_shell.html` ne contient que la configuration Emscripten standard. Le template Android n'a aucune trace de la plateforme. À noter : son `AndroidManifest.xml` ne déclare pas la permission `INTERNET`, donc `HttpClient` ne peut pas fonctionner sur Android (à traiter avec l'export Android).
  - **Documentation.** `building.md` est ajouté à la navigation de `mkdocs.yml`. `README.md`, `docs/index.md` et `docs/scripting_api.md` (`::: foxvoid`, généré depuis le `.pyi`) ne contenaient rien de la plateforme. Leurs erreurs factuelles restent au 2.1, dont la note a été corrigée.
  - **Stubs.** Le bloc `__readonly__` est recopié dans `PythonStubs.hpp`, qui est de nouveau identique au `.pyi`. `PersistentComponent` manque toujours dans les deux stubs : reporté au 2.3.
  - **Point à vérifier après le push :** la branche `gh-pages` locale (déployée le 2026-12-22 à 21:55) contient encore `CloudManager` dans `scripting_api/index.html`. Si le job `docs.yml` qui suit ce push ne régénère pas le site, c'est que le déploiement échoue, et il faut ouvrir un ticket. Hors périmètre : `docs.yml` utilise `actions/checkout@v4` et `setup-python@v5` sans SHA, contrairement à la règle du 0.3. À figer au 2.1.

---

## Chantier 2 — Corriger les fragilités du dépôt

**Objectif :** réduire la dette qui posera problème plus tard. Chaque point a été repéré lors d'une première lecture et **doit être confirmé** au début du ticket.

**Ce qui bloque le chantier 3 (décidé le 2027-01-01) :** un bug trouvé en route n'est corrigé ici que s'il cause une perte de données ou un plantage, s'il casse un export, ou s'il fausse la comparaison avant/après raylib 6. Les autres vont dans « Plus tard ». Exception décidée le 2027-01-02 : 2.35 et 2.30, remontés de « Plus tard ». Ordre restant : 2.35 et 2.30 ensemble, puis 2.25 en dernier.

### [x] 2.1 — Hygiène du dépôt
- ~~Sortir `imgui.ini` et `recent_projects.json` du suivi.~~ Fait au 0.1.
- Ajouter au `.gitignore` les fichiers d'auth résiduels s'il en reste après le chantier 1.
- Le `README.md` **et `docs/index.md`**, qui en est une copie, contiennent des erreurs : URL de clone factice, `cmake --build.` sans espace (seulement dans `docs/index.md`, vers la ligne 119 : le README est correct), « Custom AABB » alors que la physique fait du SAT avec des polygones, cercles et capsules, et « CMake 3.15 » alors que `CMakeLists.txt` exige la 3.20.
- Ajouter au `README.md` une phrase visible sur la philosophie de scripting : **le gameplay s'écrit en Python, le C++ est réservé aux systèmes du moteur**, avec un exemple court de composant Python.
- Supprimer `todo.md` : son contenu est repris dans le 2.7.
- Figer sur un SHA complet les actions de `.github/workflows/docs.yml` (`actions/checkout@v4`, `actions/setup-python@v5`), comme dans `ci.yml` (constaté au 1.5).
- Chercher le code de compatibilité **déjà présent** (`legacy`, `deprecated`, `compat`, `fallback`, lecture d'anciens formats) et le supprimer. Attention : un fallback lié à une plateforme n'est pas de la rétrocompatibilité.
- rlImGui fusionne sa propre police Font Awesome après le callback `LoadEditorFonts` (ajouté lors d'un hotfix, le 2026-12-22). C'est redondant : la retirer avec `target_compile_definitions(FoxvoidEngine PRIVATE NO_FONT_AWESOME)`, en vérifiant qu'aucune icône de l'éditeur ne s'en sert.
- **Fini quand :** les commandes du `README.md`, copiées telles quelles, compilent et lancent le moteur.
- **Fait le 2026-12-23.** Notes :
  - **README : l'erreur principale n'était pas listée.** L'ancien README compilait dans `build/` et lançait `./FoxvoidEngine` depuis `build/`. Or la racine du moteur est le dossier de lancement (`main.cpp`, `SetEngineRoot(current_path())`) et les polices sont chargées en relatif (`assets/fonts/`). Ça ne marchait que grâce à une vieille copie, `build/assets/fonts/`, que rien ne crée. Le README lance désormais depuis la racine, avec `./build/FoxvoidEngine`, et lance `FoxvoidStandalone` depuis le dossier du projet.
  - Autres corrections du README : arborescence (`input/`, `math/`, `network/`), liste des colliders, « ECS » remplacé par « component-based GameObject hierarchy », « zero overhead » retiré, prérequis système Linux. Il dit honnêtement que seul Linux est testé en CI et que les builds natifs Windows et macOS ne sont pas testés. L'URL publique est `github.com/foxvoid-studio/FoxvoidEngine` (`ikigami0513/FoxvoidEngine` pointe vers le même dépôt). `docs/index.md` reste une copie, qui ne diffère que par les chemins de `images/` et de `building.md`.
  - Fichiers d'auth : rien à ajouter au `.gitignore`. `.foxvoid_auth.json` vivait dans les projets de jeu, et le 1.2 l'avait déjà retiré. La ligne `todo` du `.gitignore` est supprimée avec `todo.md`.
  - `docs.yml` : checkout v7.0.1 (même SHA que `ci.yml`), setup-python **v7.1.0** (`6d4fd22b…`). La v7 était sortie, pas seulement la v6. Hors périmètre : `pip install mkdocs-material mkdocstrings[python]` ne fige aucune version.
  - `NO_FONT_AWESOME` : les 37 `ICON_FA_*` de l'éditeur sont tous présents dans `assets/fonts/fa-solid-900.ttf` (table cmap vérifiée), et les plages de caractères sont identiques à celles de rlImGui. **Pour le 2.2 :** la ligne `target_compile_definitions(FoxvoidEngine PRIVATE NDEBUG NO_FONT_AWESOME)` doit garder `NO_FONT_AWESOME` quand on retire `NDEBUG`.
  - Compatibilité supprimée, avec seulement le format actuel :
    - les chemins au lieu des UUID (`texturePath` dans Sprite, SpriteSheet et Image, `fontPath`, `musicPath`, `sfxPaths`, un `scriptName` sans `scriptUUID`) ;
    - un seul `tilesetUUID` au lieu de `tilesets` ;
    - le booléen `loop` au lieu de `loopMode` ;
    - les prefabs d'un seul objet (`Scene::Instantiate` journalise désormais une erreur et renvoie `nullptr`) ;
    - le rendu HUD via Transform2d sans RectTransform (Shape, SpriteSheet, Text, Image).
  - Gardé volontairement, parce que ce n'est pas un ancien format :
    - le rendu en monde via Transform2d ;
    - les boutons en monde de `Button` ;
    - le « constructeur legacy » `ScriptComponent(moduleName, className)`, encore utilisé par l'ajout automatique des composants requis (`ScriptComponent.cpp`, vers la ligne 464), qui suppose `assets/scripts/<module>.py`.
  - **Reste ouvert, sans ticket :** un `Button` avec `isHUD` à true mais sans RectTransform prend toujours sa hitbox depuis Transform2d en espace écran (`Button.cpp`, vers la ligne 41). C'est le même cas que les fallbacks HUD supprimés, mais il faut changer la condition, pas seulement supprimer du code. Le constructeur de `ScriptComponent` mériterait de résoudre le module par l'`AssetRegistry` plutôt que par un chemin supposé.
  - Vérification : build complet à partir d'un clone neuf, avec les sources des dépendances déjà téléchargées parce que le réseau était coupé dans l'environnement de test. L'éditeur, lancé depuis la racine, démarre sans erreur, et `FoxvoidStandalone` affiche `[SmokeTest] OK` dans `tests/smoke`.

### [x] 2.2 — Mode Debug et archives Python
- `target_compile_definitions(FoxvoidEngine PRIVATE NDEBUG)` force NDEBUG même en Debug, ce qui désactive les `assert`. Il vaut mieux s'appuyer sur `CMAKE_BUILD_TYPE`. Ajouter un type par défaut (RelWithDebInfo, décidé au 0.2) quand `CMAKE_BUILD_TYPE` est vide et que le générateur n'a qu'une configuration.
- Réactiver les `assert` peut révéler des bugs existants : les corriger ici s'ils sont petits, sinon ouvrir un ticket.
- Hébergement des archives Python Windows et WASM : **décidé au 0.2**, on les garde sur `github.com/foxvoid-studio` et on vérifie leur intégrité avec `URL_HASH`. Hashes vérifiés le 2026-12-22 (identiques aux copies de `vendor/`, Python 3.11.9) :
  - `python_win.zip` : `SHA256=88154d9d3065e470f87c201d67ea779696d4f6de1304d75a2c3e7181972a8dd4`
  - `python_wasm.zip` : `SHA256=2e10a55592b5e2431e26cbb40455071dff9682020524e1bfaa31414916ce7513`
- `WebBuilder.cpp` (vers la ligne 28) refuse l'export si `vendor/python_wasm` n'existe pas, alors que CMake télécharge sa propre copie : retirer ce contrôle, qui bloque une machine propre.
- `WindowsBuilder.cpp` a deux sources pour Python 3.11.9 : il télécharge le paquet NuGet dans `vendor/python_win` et passe des `-DPython3_*` que `CMakeLists.txt` écrase aussitôt avec l'archive FetchContent. Seules les DLL de `vendor/` servent. Vérifier que l'archive `foxvoid-studio` contient les DLL, les copier depuis là et supprimer le téléchargement NuGet ainsi que les `-D` inutiles. Si ça déborde, découper.
- **Fini quand :** un `assert(false)` arrête le programme en Debug et n'a aucun effet en Release, et les deux archives sont vérifiées par leur hash.
- **Fait le 2026-12-23.** Notes :
  - **Déjà fait au 0.4** (commit `3bd34cb`) : les `URL_HASH` et le retrait du contrôle `vendor/python_wasm` dans `WebBuilder.cpp`. Les deux archives, retéléchargées, ont bien les hashes ci-dessus.
  - Le type par défaut est défini **avant** le premier FetchContent : quand `CMAKE_BUILD_TYPE` est vide, raylib réécrit une valeur vide dans le cache.
  - `RelWithDebInfo` définit `NDEBUG` : les `assert` ne sont actifs qu'avec `-DCMAKE_BUILD_TYPE=Debug`. La CI Linux compile donc en Debug, sinon le smoke test aurait perdu les `assert` qu'il avait faute de type de build.
  - Le code du moteur n'a aucun `assert` : ceux qui se réactivent viennent d'ImGui, de pybind11 (contrôle du GIL) et de json. L'éditeur, lancé 12 à 15 s avec et sans projet, n'en déclenche aucun. Les panneaux n'ont pas été manipulés.
  - `python_win.zip` contient les trois DLL. Une commande post-build de `CMakeLists.txt` les copie à côté du `.exe`, et une DLL absente fait échouer le build. `WindowsBuilder` ne télécharge plus rien, et `vendor/python_win` n'est plus utilisé.
  - `/build-*/` est ajouté au `.gitignore`, pour `build-debug` et `build-web`.
  - Vérification : compilation MinGW complète avec les options de `WindowsBuilder` et DLL présentes. Le `.exe` n'a pas été lancé sous Windows (voir 2.9).

### [x] 2.2b — Schéma d'architecture dans la documentation
Ticket intermédiaire, ajouté le 2026-12-23.
- Publier sur le site de documentation un schéma interactif des classes du moteur, et empêcher qu'il diverge du code.
- **Fini quand :** le schéma est accessible depuis le menu de la documentation, et la CI échoue si une classe de `src/` n'y figure pas.
- **Fait le 2026-12-23.** Notes :
  - `docs/architecture/viewer.html` est le renderer, `docs/architecture/diagram-data.js` les données (111 classes), et `docs/architecture.md` la page du menu. `docs.yml` n'a pas changé : MkDocs copie ces fichiers tels quels.
  - La clé `row` des données ne sert qu'à la mise en page. Sans elle, toutes les classes sans parent se placent sur une seule ligne (environ 30 000 px de large).
  - `tools/check_architecture.py`, lancé au début du job Linux de la CI, compare les classes, les dossiers et les parents. Il **ne contrôle ni les membres ni les descriptions**, à vérifier à la relecture. Les types imbriqués sont ignorés, et ceux définis dans un `.cpp` sont facultatifs.
  - `docs.yml` n'attend pas la CI : un schéma périmé serait publié, avec une CI rouge.
  - **Reste ouvert, sans ticket :** le schéma ne montre que l'héritage. Des liens « utilise », affichés seulement au survol, montreraient aussi la composition.
  - Vérification : rendu dans Edge sans chevauchement de cartes ni lien traversant une carte, build MkDocs local, et script testé sur une copie avec une classe ajoutée, supprimée, déplacée et un parent changé.

### [x] 2.3 — Source unique pour les stubs Python
À faire avant les tickets qui élargissent l'API (2.5 et tout le chantier 4).
- Les stubs existent en double : `src/scripting/PythonStubs.hpp` (une chaîne C++ écrite dans les projets) et `foxvoid/__init__.pyi`. Le risque de divergence est permanent.
- Elles avaient **déjà divergé** (constaté au 1.3) : la doc de `__readonly__` n'existait que dans `foxvoid/__init__.pyi`. *(Resynchronisé au 1.5 : le corps de la chaîne de `PythonStubs.hpp` est identique au `.pyi`.)* Refaire un `diff` entre les deux sources avant de choisir laquelle sert de référence.
- `PersistentComponent` est exposé à Python (`BindCore.cpp`, vers la ligne 201) mais absent des deux stubs (constaté au 1.5). L'ajouter une fois la source unique en place.
- Piste : garder `foxvoid/__init__.pyi` comme source et générer `PythonStubs.hpp` au build (CMake `file(READ)` puis `configure_file`). Attention à la longueur maximale des littéraux de chaîne avec MSVC.
- **Fini quand :** modifier le `.pyi` suffit à mettre à jour les stubs écrits dans un nouveau projet.
- **Fait le 2026-12-24.** Notes :
  - `foxvoid/__init__.pyi` est la seule source. À la configuration, CMake génère `build/generated/PythonStubs.cpp` depuis `cmake/PythonStubs.cpp.in`. Le `.pyi` est une dépendance de configuration : `cmake --build` suffit après une modification.
  - Le contenu est un tableau d'octets, pas un littéral : le `.pyi` fait déjà 48 Ko et MSVC limite un littéral concaténé à 64 Ko.
  - `PythonStubs.hpp` ne contient plus qu'une déclaration `std::string_view`. `IGNORED_FILES` est retiré de `check_architecture.py`.
  - `CreateNewProject` n'écrit plus les stubs lui-même : `Load`, qu'il appelle, s'en charge.
  - `PersistentComponent` est ajouté au `.pyi`.
  - **Deux noms Python corrigés, sans alias :** `Component.on_animation_events` devient `on_animation_event` (le nom appelé par `ScriptComponent`), et `ButtonTransition.None`, une erreur de syntaxe en Python, devient `None_`.
  - Le contrôle entre bindings et stubs est reporté au 2.10.
  - Vérification, sur une copie du dépôt (Linux, Debug) : build complet, smoke test, stubs écrits identiques au `.pyi`, régénération après modification. L'éditeur n'a pas été lancé, et les builds Web, Windows et Android n'ont pas été testés.

### [x] 2.4 — Performance de `GetComponent<T>()`
- `GetComponent` fait un parcours linéaire avec `dynamic_cast`. Il est appelé dans le comparateur de tri de `Scene::Render` (environ n·log n casts par frame) et plusieurs fois par objet et par frame dans `PhysicsEngine::Update`.
- Pistes :
  - un tri sur une clé précalculée, par exemple un vecteur de paires (z, GameObject*), à faire en premier car c'est simple et sans risque ;
  - un cache des composants par `std::type_index` dans `GameObject` ;
  - plus tard, des listes de composants par type tenues par la `Scene`.
- **Piège :** `std::type_index` ne correspond qu'au type exact. Une recherche par **classe de base** (par exemple un collider générique) doit continuer à fonctionner, donc prévoir un repli sur `dynamic_cast` ou une mise en cache du résultat par type demandé.
- **Piège :** le cache doit être invalidé à l'ajout et au retrait d'un composant.
- **Fini quand :** le profiler de l'éditeur montre un gain sur une scène de test avec plus de 1000 objets, et la recherche par classe de base est vérifiée.
- **Fait le 2026-12-24.** Notes :
  - `GameObject` garde un petit vecteur (type demandé → résultat, y compris « absent »), rempli par `dynamic_cast` à la première recherche. La recherche par classe de base reste donc correcte. `std::unordered_map<std::type_index>` a été écarté : environ 9 fois plus lent que le vecteur dans un micro-benchmark.
  - Tout changement de la liste `components` doit appeler `InvalidateComponentCache()`. Au retrait, le composant est détaché **avant** d'être détruit, parce que le destructeur d'un script peut exécuter du Python qui appelle `GetComponent`.
  - `GetComponent` écrit dans le cache : il est réservé au thread principal.
  - `Scene::Render` et `Scene::PickObject` trient des paires (z, objet). `PhysicsEngine.cpp` n'a pas changé.
  - Mesure dans `FoxvoidStandalone` (`-O2`, Linux, copies instrumentées hors du dépôt, 2000 objets avec forme, `RigidBody2d` et `CircleCollider`, sans collision ni parent) : `Scene::Update` passe d'environ 14,3 à 4,1 ms, `Scene::Render` d'environ 0,84 à 0,50 ms.
  - Vérification : smoke test, et test jetable sous ASan/UBSan (classe de base, invalidation, recherche pendant une destruction). Le profiler de l'éditeur n'a pas été utilisé : il n'affiche que le temps de frame total.

### [x] 2.5 — Physique 2D : pas de temps fixe et gravité configurable
- `PhysicsEngine::Update` intègre avec le `deltaTime` variable de la frame. C'est non déterministe et ça favorise l'effet tunnel quand le framerate chute. Il faut passer à un **pas fixe avec accumulateur**.
- **Interpolation au rendu :** sans elle, le mouvement saccade quand la fréquence d'affichage n'est pas celle de la physique. Conserver l'état précédent et l'état courant, et afficher entre les deux. Une téléportation ne doit pas être interpolée.
- Plafonner le nombre de pas par frame, pour éviter la spirale où la physique prend toujours plus de retard.
- Exposer un `fixed_update` côté Python.
- La gravité est codée en dur (il y a un `TODO` dans `PhysicsEngine.cpp`). Elle doit aller dans `ProjectSettings`, avec un champ dans l'éditeur.
- La taille des cellules de la `SpatialHashGrid` est fixée à 100 px. On peut la rendre configurable, ou au minimum la documenter.
- **Coût des TileMap solides** (constaté au 2.4) : `TileMap::GetCollisionRects()` reconstruit toutes les tuiles à chaque appel, et `PhysicsEngine::Update` l'appelle pour chaque objet proche de la TileMap. Avec un pas fixe, ce coût est multiplié par le nombre de pas par frame. Au minimum, ne calculer les tuiles qu'une fois par pas.
- Ce ticket prépare l'intégration de Jolt (4.14), qui utilisera le même pas fixe.
- **Fini quand :** un saut atteint la même hauteur à 30, 60 et 144 FPS, et le mouvement reste fluide à 144 Hz.
- **Fait le 2026-12-25.** Notes :
  - Ordre d'une frame dans `Scene::Update` : `Update`, puis 0 à N pas (`FixedUpdate` et `PhysicsEngine::Step`), puis `LateUpdate`. Au plus 1/12 s est simulée par frame : sous 12 FPS, la physique ralentit. Jolt (4.14) se branchera dans `Scene::FixedUpdate`.
  - `RigidBody2d` garde la position locale avant et après le dernier pas. `InterpolationScope` (`Scene.cpp`) place les objets à leur position affichée pendant `LateUpdate` et `Render`, puis remet la vraie. Une position modifiée par un script depuis le dernier pas est une téléportation, donc non interpolée.
  - La rotation n'est pas interpolée. Un corps cinématique téléporté dans `fixed_update` glisse pendant un pas : il faut le téléporter dans `update`.
  - `Camera2d` utilise `LateUpdate`. Python reçoit `fixed_update` et `late_update`.
  - `project.json` a une section `physics` : `gravity_x`, `gravity_y`, `fixed_rate` (30 à 240, défaut 60) et `cell_size`, modifiables dans « Settings > Physics Settings ». `PhysicsEngine::GlobalGravity` est supprimé.
  - Les objets inactifs ou en attente de destruction sont exclus de la physique, de `raycast` et de l'affichage de débogage.
  - Les TileMap ne passent plus par la `SpatialHashGrid` : `TileMap::GetCollisionRectsNear` calcule les tuiles proches de chaque objet. Un pas passe d'environ 10,3 à 0,3 ms (Debug, carte de 80×24, 16 objets), avec des trajectoires identiques au bit près.
  - `diagram-data.js` n'a **pas** été mis à jour (décision de l'utilisateur) : les membres de `PhysicsEngine`, `Scene`, `Component`, etc. y sont périmés jusqu'au 2.12.
  - Vérification, sur une copie du dépôt (Linux, Debug) : build des deux cibles, smoke test, même saut de 123,2875 px à 30, 60 et 144 FPS, déplacement affiché régulier à moins de 0,001 px près. Le rendu à 144 Hz avec une caméra qui suit et le bouton « Save » de la fenêtre n'ont pas été vérifiés par Claude. Les builds Web, Windows et Android n'ont pas été testés.

### [x] 2.6 — Cycle de vie de `HttpClient` et du GIL
- Sur desktop, chaque requête lance un `std::thread` détaché. Si le moteur s'arrête (ou si l'interpréteur Python est finalisé) pendant une requête, le callback peut viser un objet ou un interpréteur détruit, et le programme peut planter à la fermeture.
- Pistes : suivre les requêtes en vol, les annuler ou les attendre (avec un délai maximum) dans `Engine::~Engine`, avant `ScriptEngine::Shutdown()` ; ignorer les callbacks qui arrivent après l'arrêt.
- Vérifier la gestion du GIL dans les bindings (`SAFE_GIL_ACQUIRE`), puisque les callbacks repassent par `MainThreadDispatcher`. La **destruction** d'un callback Python demande elle aussi le GIL.
- **L'éditeur plante à la fermeture** (constaté au 2.5, antérieur à ce ticket) : `./FoxvoidEngine --frames 30` finit en segfault. `m_editor` est détruit après `CloseWindow()`, donc sans contexte OpenGL. Un `m_editor.reset()` avant `CloseWindow()` a supprimé le plantage dans un essai.
- **Fini quand :** fermer le moteur pendant une requête lente ne provoque ni plantage ni blocage, vérifié plusieurs fois de suite, et l'éditeur se ferme sans segfault.
- **Fait le 2026-12-25.** Notes :
  - Les callbacks restent dans une table du thread principal (`HttpClient.cpp`). Le thread d'une requête ne connaît que son identifiant et renvoie le résultat par `MainThreadDispatcher`. Avant, des threads restaient bloqués à attendre le GIL pour détruire un callback, même en cours de partie.
  - `HttpClient::Shutdown()` n'attend pas les threads. `httplib::Client::stop()` a été écarté : il peut bloquer pendant toute la connexion. Une requête abandonnée peut donc encore aboutir côté serveur.
  - **Ordre de `Engine::~Engine`** : `HttpClient`, éditeur, scène (objets persistants compris), cache de `DataManager`, puis Python, puis les assets et la fenêtre. Tout ce qui possède un objet Python doit être détruit avant `ScriptEngine::Shutdown()`. Les objets persistants et le cache de `DataManager` faisaient aussi planter la fermeture.
  - Ajouté au ticket : paramètre `timeout` de `HttpClient.get` et `post` (30 s sans données reçues, connexion limitée à 10 s ; sur le Web, durée totale de la requête). Le bouton Stop de l'éditeur annule les callbacks en attente. La CI lance l'éditeur avec `--frames 30`.
  - Vérification, sur une copie du dépôt (Linux, Debug, ASan) : fermetures répétées avec requête lente, connexion sans réponse, réponses qui arrivent pendant la fermeture, objet persistant et asset en cache ; timeouts ; annulation ; éditeur ; smoke test. Le clic sur Stop et les builds Web, Windows et Android n'ont pas été testés par Claude.

### [x] 2.7 — TileMap : couches encodées en base64
Ce ticket reprend `todo.md`. Il est fait avant la v1 parce qu'il change le format de scène : après, il faudrait gérer l'ancien.
- Sérialiser les couches en base64 (ou en base64 compressé) au lieu de longues listes d'entiers dans le JSON.
- Le nouveau format **remplace** l'ancien. Les scènes de test sont recréées ou converties une fois, avec un script jetable non commité.
- **Fini quand :** une TileMap à plusieurs couches est identique après sauvegarde et rechargement, et le code de l'ancien format a disparu.
- **Fait le 2026-12-26.** Notes :
  - `data` est un tableau de `gridHeight` chaînes base64, une par ligne de la grille. Chacune contient `gridWidth` entiers de 32 bits en little-endian. Peindre une zone ne change que ses lignes dans le diff git. Une couche de 200×200 passe d'environ 1,4 Mo à 220 Ko (estimation).
  - Compression écartée : diffs illisibles, et `DecompressData` de raylib alloue 64 Mo par appel.
  - `src/core/utils/Base64` est un module maison : le décodeur de raylib 5.5 lit hors limites sur une entrée corrompue.
  - Lecture stricte : si les données ne correspondent pas à la grille, la couche reste vide et une erreur `[TileMap]` est journalisée. Enregistrer la scène ensuite écrase donc les tuiles d'origine.
  - Python : `grid_width` et `grid_height` sont en lecture seule, il faut passer par `resize()`.
  - Le smoke test vérifie une TileMap à deux couches, depuis le disque et depuis le `.pak`. Aucune scène n'était à convertir.
  - Vérification, sur une copie du dépôt (Linux, Debug) : build des trois exécutables, smoke tests, éditeur avec `--frames 30`, aller-retour par fichier identique jusqu'à 1000×1000 sur trois couches, données invalides. L'essai à la souris dans l'éditeur est reporté au 2.17. Les builds Web, Windows et Android n'ont pas été testés.

### [x] 2.8 — Monter pybind11 en 3.x
Ajouté au 0.2. À faire après le 0.3, pour que le smoke test valide la montée.
- Le moteur utilise pybind11 v2.11.1 (figé au 0.2) avec le Python 3.14 du système. Ça fonctionne à l'exécution, mais le support officiel de 3.13 arrive en 2.13 et celui de 3.14 en 3.0. La dernière version au 2026-12-22 est la v3.1.0.
- Relire les bindings (`src/scripting/bindings/`) pour les API retirées ou changées en 3.0.
- Vérifier la cohérence avec les Python embarqués des exports (3.11 pour Windows et Web, 3.10 pour Android), tous supportés par pybind11 3.x.
- Pour tester sans toucher au dépôt : `-DFETCHCONTENT_SOURCE_DIR_PYBIND11=<clone>` dans un dossier de build à part.
- **Fini quand :** pybind11 est figé sur un SHA de la série 3.x, les quatre cibles compilent et le smoke test passe.
- **Fait le 2026-12-26.** pybind11 est figé sur `97bf890` (v3.1.0). Notes :
  - Aucun binding à changer. Seul `get_type()`, déprécié, est remplacé par `py::type::handle_of()` dans `ScriptComponent` et `ScriptableObject`.
  - `PYBIND11_FINDPYTHON=OFF`, passé par les builders, était ignoré en 2.11.1 mais respecté en 3.x : l'export Windows prenait alors les en-têtes Python de l'hôte et ne compilait plus. `CMakeLists.txt` force maintenant `ON`, ce qui corrige aussi les dossiers de build existants, et l'option a disparu des builders, de la CI et de la documentation.
  - `py::enum_` est conservé, bien que déprécié : `py::native_enum` changerait l'API Python. `py::smart_holder` n'est pas utilisé.
  - Vérification : les quatre cibles compilent sur une copie du dépôt (Linux avec Python 3.12, MinGW, emsdk 5.0.7, NDK r27c). Smoke tests et éditeur avec `--frames 30` sous Linux. Un script de 22 contrôles donne le même résultat en 2.11.1 et en 3.1.0. Les exports Windows, Web et Android n'ont pas été exécutés, et Python 3.14 n'a pas été testé.

### [x] 2.9 — Bibliothèque standard Python dans l'export Windows
Ajouté au 2.2. Hypothèse issue de la lecture du code, **à confirmer** en premier.
- L'export Windows ne livre que `python311.dll` et les DLL VCRuntime, pas la bibliothèque standard. `ScriptEngine` crée l'interpréteur sans lui indiquer de chemin (`ScriptEngine.cpp`, vers la ligne 23). Sur un PC sans Python 3.11, l'initialisation risque d'échouer (module `encodings` introuvable).
- Commencer par lancer un jeu exporté sur un Windows sans Python installé.
- Piste : livrer la bibliothèque standard depuis `tools/Lib` de `python_win.zip`, et configurer le chemin avant de créer l'interpréteur.
- **Fini quand :** un jeu exporté démarre et exécute un script Python sur un Windows sans Python.
- **Fait le 2026-12-26.** Hypothèse confirmée : avec les trois DLL seules, l'initialisation de Python échoue. Notes :
  - La commande post-build de `CMakeLists.txt` copie aussi `python311._pth` à côté du `.exe`, et crée `python/` : la bibliothèque standard en zip, les modules natifs (OpenSSL compris) et la licence, environ 13 Mo. Aucun changement en C++.
  - `cmake/python311._pth` donne à Python son chemin de recherche. Les variables d'environnement et le registre du PC du joueur sont ignorés, et le module `site` n'est pas chargé (`exit()` n'existe pas, `sys.exit()` oui).
  - Non livrés : `site-packages`, `ensurepip`, `venv`, `lib2to3`, `distutils` et `pydoc_data`.
  - Python recompile les modules du zip à chaque lancement. Sur un disque Windows : environ 25 ms pour l'initialisation, 0,15 s pour `typing`, 0,4 s pour `asyncio`.
  - **Tester sous Windows depuis WSL2 :** un `.exe` se lance directement depuis le shell Linux. Le Windows de l'utilisateur n'a pas de Python.
  - Vérification : `tests/smoke` compilé avec les options de `WindowsBuilder`, empaqueté puis lancé sous Windows 11 sans Python avec `--frames 120` : `[SmokeTest] OK`, code 0. Un script en échec donne le code 1. Le parcours complet depuis le menu d'export de l'éditeur n'a pas été testé (voir 2.17).
  - **Reste ouvert, sans ticket :** l'export lancé depuis un hôte Windows utilise le Python installé et ne copie ni DLL ni bibliothèque standard.

### [x] 2.10 — Contrôle en CI entre les bindings et les stubs
Ajouté au 2.3. À faire de préférence avant le chantier 4, qui élargit l'API.
- La source unique n'empêche pas d'oublier un binding dans `foxvoid/__init__.pyi` : `PersistentComponent`, `on_animation_event` et `ButtonTransition.None_` étaient faux sans que rien ne le signale.
- Piste : comparer le module `foxvoid` réel, chargé dans l'interpréteur embarqué (projet de test lancé par `FoxvoidStandalone`), au `.pyi` lu avec `ast`. Une lecture des `Bind*.cpp` par expressions régulières serait plus fragile.
- Exceptions à prévoir : `VFSLoader` et `VFSFinder` sont internes, donc absents des stubs. Les attributs de configuration de `Component` (`__readonly__`, `__ranges__`, `__tooltips__`…) n'existent que dans les stubs.
- **Fini quand :** la CI échoue si une classe, une méthode ou une valeur d'enum existe d'un seul côté.
- **Fait le 2026-12-26.** Notes :
  - `tests/stubs/` est un projet de test lancé par `FoxvoidStandalone --frames 5`. `check_stubs.py` compare le vrai module au `.pyi` que le moteur écrit au chargement, liste tous les écarts, puis lève une exception. Voir `docs/building.md`.
  - Ajouté au ticket : le contrôle porte aussi sur les parents, la lecture seule des attributs, et le nom, l'ordre et le caractère facultatif des paramètres. Tout paramètre d'un binding doit donc avoir un `py::arg`, sauf ceux des opérateurs.
  - **Les types ne sont pas comparés** : à vérifier à la relecture.
  - 52 écarts corrigés, dont `get_child_by_name` sans paramètre dans les stubs, les constantes `Keys.MOUSE_*` et `Keys.INPUT_TOUCH_*` absentes, et des `py::arg` manquants. Deux types faux aussi, trouvés à la main : `add_animation` (`loop` est un `LoopMode`, pas un `bool`) et `Globals.set_bool`.
  - `Vector2` et `Rectangle` ont un seul constructeur à valeurs par défaut : `Vector2(1.0)` est accepté.
  - Les signatures sont lues dans les docstrings de pybind11. Une signature illisible fait échouer le contrôle : à surveiller lors d'une mise à jour de pybind11.
  - `CheckStubs` doit rester la première classe de son fichier, à cause du bug décrit au 2.13 (contrainte levée par le 2.13).
  - Vérification, sur une copie du dépôt (Linux, Debug, Python 3.12) : contrôle et smoke test réussis, et 7 stubs faussés exprès tous détectés. L'éditeur n'a pas été compilé et l'étape de CI n'a pas encore tourné sur GitHub.

### [x] 2.11 — Pointeurs bruts entre composants voisins
Ajouté au 2.4.
- `SpriteRenderer` et `SpriteSheetRenderer` (`m_transform`), `Animation2d` (`m_sprite`) et `Animator2d` (`m_spriteRenderer`) gardent un pointeur brut vers un composant du même objet. Si ce composant est retiré dans l'inspecteur, le pointeur devient invalide et l'éditeur peut planter.
- Piste : supprimer ces membres et appeler `GetComponent` à chaque utilisation, ce qui est peu coûteux depuis le 2.4.
- **Fini quand :** retirer un `Transform2d` ou un `SpriteSheetRenderer` dans l'inspecteur ne provoque aucun accès invalide, vérifié avec ASan.
- **Fait le 2026-12-27.** Notes :
  - Les quatre membres ont disparu, `GetComponent` est appelé à chaque utilisation. Un `Transform2d` ajouté après le renderer est donc pris en compte sans passer par le Play, et `Animator2d::Play()` affiche sa première frame immédiatement.
  - Ajouté au ticket : l'historique d'undo gardait aussi un pointeur brut vers le composant retiré (`ModifyComponentCommand`, `TileMapPaintCommand`). Le retrait passe maintenant par `RemoveComponentCommand`, qui conserve le composant : il est annulable, et les commandes plus anciennes restent valides.
  - `GameObject::RemoveComponent` est remplacé par `ExtractComponent` et `InsertComponent`. La réinsertion garde la position et ne rappelle pas `Start()`.
  - `Animation2d::Update` et `Animator2d::UpdateSprite` acceptent un `owner` nul : un script Python peut créer ces composants sans objet.
  - La case « Is HUD » en double dans l'inspecteur de `SpriteSheetRenderer` est retirée.
  - Vérification : test jetable sous ASan (retrait d'un `Transform2d` et d'un `SpriteSheetRenderer`, undo, redo), qui échoue sur l'ancien code et passe sur le nouveau. Smoke test et contrôle des stubs sous ASan, sans détection de fuites. Le clic dans l'inspecteur n'a pas été testé (voir 2.17).

### [x] 2.12 — Générer `diagram-data.js` automatiquement
Ajouté au 2.5. **À faire juste après le 2.5, avant le 2.6** : le schéma publié est périmé en attendant.
- Aujourd'hui, `docs/architecture/diagram-data.js` est écrit à la main. `tools/check_architecture.py` le compare à `src/` mais n'écrit rien, et ne contrôle ni les membres ni les descriptions.
- Écrire un script Python qui produit ce fichier à partir des headers : classes, dossiers, parents, type et membres publics.
- **À décider :** les descriptions, les `row`, les thèmes et les `notes` ne se déduisent pas tels quels du code. Les lire dans les commentaires des headers, les garder dans un petit fichier annexe, ou s'en passer.
- **À décider :** où le script tourne (`docs.yml` avant `mkdocs gh-deploy`, ou un fichier généré puis commité), et ce que devient `check_architecture.py`.
- Le schéma ne montre aujourd'hui que les membres principaux. Tout afficher peut le rendre illisible : prévoir une règle de sélection.
- Mettre à jour `CLAUDE.md` (étape 7 et point 7 de la checklist), qui demande encore une mise à jour manuelle.
- **Fini quand :** modifier un header puis pousser sur `main` suffit à mettre à jour le schéma publié, sans toucher à `diagram-data.js`.
- **Fait le 2026-12-25.** Notes :
  - `tools/generate_architecture.py` (sans dépendance) lit les `.hpp` et écrit `diagram-data.js`, qui n'est plus commité. `docs.yml` le lance avant `mkdocs gh-deploy`, et la CI le lance à la place de `check_architecture.py`, supprimé. En local, il faut le lancer avant d'ouvrir le schéma.
  - Le script échoue sur un header illisible, un nom en double, un parent inconnu ou une note qui vise une classe disparue. Ce n'est pas un compilateur C++ : une syntaxe inhabituelle peut le tromper.
  - Les descriptions viennent du commentaire placé juste au-dessus de la classe (67 ajoutés). Elles sont facultatives. Le titre, les thèmes et les notes sont des constantes du script, et `row` a disparu.
  - Tous les membres publics sont générés, sauf constructeurs, destructeurs, `= delete` et `override`. Les cartes en montrent 8 au plus, l'inspecteur les montre tous.
  - Le schéma contient 109 classes : `Debug` et `PyScriptableObject`, définis dans des `.cpp`, n'y sont plus.
  - Ajouté au ticket : `viewer.html` est remplacé par une nouvelle version (recherche, filtres, inspecteur). Son placement faisait chevaucher des dossiers voisins, c'est corrigé.
  - Vérification : rendu dans Edge sans chevauchement en modes Compact et Detailed. Le build MkDocs et les workflows n'ont pas été lancés.

### [x] 2.14 — Schéma d'architecture lisible à l'ouverture
Ajouté au 2.12. Pas urgent.
- Le schéma complet fait environ 11 500 px de large et s'ouvre à environ 11 % de zoom. Allonger les colonnes ne suffit pas (12,5 % au mieux dans un essai).
- Piste : placer sur une deuxième rangée les dossiers sans lien d'héritage avec les autres (`core`, `input`, `network`, `editor`).
- **Fini quand :** le schéma s'ouvre à un zoom nettement plus élevé, sans chevauchement de cartes ni de dossiers.
- **Fait le 2026-12-29.** Seul `viewer.html` a changé. Notes :
  - Le schéma s'ouvre à 29,7 % de zoom au lieu de 13,5 % en 1920×1080 (19,4 % au lieu de 8,8 % en 1366×768). Le mode Detailed passe de 13,1 % à 18,9 %.
  - Les dossiers racine liés par héritage forment un groupe, calculé sur les classes visibles : aucune liste de dossiers à tenir à jour. Les groupes sont rangés sur plusieurs rangées, dans l'ordre des dossiers, avec la largeur qui donne le meilleur zoom. Redimensionner la fenêtre ne recalcule pas les rangées.
  - En vue éloignée, les noms des classes et des dossiers racine sont agrandis. Ceux des sous-dossiers restent trop petits pour être lus.
  - Ajoutés au ticket : la note « One frame » ne cache plus la ligne d'héritage de `Component` ; le code qui plaçait des classes sans dossier est supprimé, car le générateur donne toujours un dossier.
  - Vérification, sur une copie du dépôt : Chromium headless, trois tailles de fenêtre et six affichages (modes et filtres), sans chevauchement de cartes, de notes ni de dossiers. N'ont pas été testés : Firefox, le thème clair, les clics et le build MkDocs.

### [x] 2.15 — Fermer l'éditeur pendant un export
Ajouté au 2.6. Hypothèse issue de la lecture du code, **à confirmer** en premier.
- `Build::Start` lance l'export dans un `std::thread` détaché, qui utilise des variables statiques de `Build`. Fermer l'éditeur pendant un export peut donc planter ou laisser un export incomplet.
- Piste : demander confirmation à la fermeture tant que `Build::IsBuilding()` est vrai.
- **Fini quand :** fermer l'éditeur pendant un export ne plante pas, et l'utilisateur sait que l'export est interrompu.
- **Fait le 2026-12-29.** Hypothèse confirmée en partie : aucun plantage en 27 fermetures, mais l'éditeur restait bloqué sans fenêtre, parfois plus de 20 s. `exit()` attendait un verrou tenu par le `fgets` du thread d'export. Notes :
  - Fermer la fenêtre pendant un export affiche une question en haut de « Build Progress » : « Interrupt and quit » ou « Continue export ».
  - `Editor::~Editor` appelle `Build::Shutdown()`, qui interrompt l'export et attend son thread. Le dossier d'export incomplet est conservé : l'export suivant reprend dessus.
  - `ChildProcess` remplace `popen` : la commande a son propre groupe de processus, arrêté par `SIGTERM`, puis `SIGKILL` après 2 s. Sous Windows, `popen` reste, donc l'arrêt attend la fin de la commande en cours.
  - Ajoutés au ticket : un bouton « Cancel » pendant l'export ; une exception dans le thread d'export ne ferme plus l'éditeur ; l'orientation Android choisie, jusque-là ignorée, est appliquée.
  - Un échec de l'empaquetage (Gradle par exemple) est maintenant un échec de l'export. Avant, l'éditeur affichait « SUCCESS! ».
  - Vérification, sur une copie du dépôt (Linux, Debug) : fermetures et annulations à toutes les étapes jusqu'à la compilation, aussi sous ASan sans détection de fuites ; aucun processus restant ; export repris après une annulation, puis jeu exporté lancé ; question testée avec des clics simulés ; orientation vérifiée dans le manifeste avec des outils Android factices. N'ont pas été testés : le clic sur « Cancel », les vrais exports Android, Web et Windows, l'arrêt du daemon Gradle et l'éditeur sous Windows.

### [x] 2.21 — Fermer l'éditeur sans perdre la scène
Ajouté au 2.15.
- Fermer l'éditeur perd les modifications non enregistrées, sans avertir. Échap suffit : c'est la touche de sortie par défaut de raylib, et rien ne la change (`SetExitKey`).
- L'éditeur ne sait pas si la scène a été modifiée. « New Scene » la vide aussi sans avertir ; vérifier l'ouverture d'une autre scène, les prefabs et l'éditeur de code.
- Piste : retirer Échap comme touche de sortie dans l'éditeur (pas dans les jeux exportés), puis demander confirmation dans `Editor::RequestQuit`, créé au 2.15.
- **À décider :** comment détecter une modification (historique d'undo, qui ne couvre pas tout, ou comparaison avec le fichier enregistré).
- **Fini quand :** Échap ne ferme plus l'éditeur, et fermer la fenêtre avec une scène modifiée propose d'enregistrer, de quitter sans enregistrer ou d'annuler.
- **Fait le 2026-12-29.** Notes :
  - La détection compare la scène sérialisée à son état au dernier chargement ou enregistrement (`SceneDocument`), seulement au moment de poser la question. L'historique d'undo ne voit ni « Add Component » ni le bouton œil.
  - `UnsavedChangesDialog` propose « Save », « Don't Save » ou « Cancel ». Il couvre la scène, le prefab et le script, à la fermeture de l'éditeur et avant « New Scene », l'ouverture d'un autre document et la fermeture d'un prefab. Si un enregistrement échoue, rien n'est perdu et la question reste affichée.
  - Les panneaux n'ouvrent et ne ferment plus eux-mêmes ces documents : ils déposent une demande, traitée par `Editor::HandleRequests` en fin de frame. **Toute nouvelle action de l'éditeur qui remplace un document doit passer par là.**
  - Pendant le Play, la question porte sur la scène éditée, et « Save » arrête d'abord le jeu. Enregistrer, « New Scene » et l'ouverture d'une scène sont désactivés : Ctrl+S écrivait l'état du jeu en cours dans le fichier.
  - Ajoutés au ticket : « Save As » avertit si la scène existe déjà ; ouvrir une scène illisible ne change plus le chemin courant ; un `load_scene` demandé juste avant Stop ne remplace plus la scène éditée ; « New Scene » et l'éditeur de prefabs ne gardent plus les objets persistants du document précédent.
  - Ajouté au ticket : dans l'éditeur de code, Ctrl+S enregistrait la scène au lieu du script, et Ctrl+Z annulait aussi dans la scène. L'astérisque du titre reste maintenant affiché tant que le script est modifié.
  - **Limites connues :** en éditant un prefab, Ctrl+S enregistre toujours la scène. Rien n'indique en permanence que la scène est modifiée. Renommer ou supprimer la scène ouverte dans le panneau Project ne met pas à jour son chemin (lu dans le code, non testé).
  - Vérification, sur une copie du dépôt (Linux, Debug) : test jetable de 16 scénarios sous ASan sans détection de fuites, avec souris et clavier simulés ; Échap testé avec une vraie touche dans l'éditeur (reste ouvert) et dans le jeu (se ferme). Trois cibles compilées, smoke test (disque), contrôle des stubs, éditeur avec `--frames 30`, schéma d'architecture. N'ont pas été testés : le double-clic dans le panneau Project, un vrai export interrompu avec une scène modifiée, `data.pak` et les builds Windows, Web et Android.

### [x] 2.22 — Persistance entre les scènes
Ajouté au 2.21, à la demande de l'utilisateur, qui trouve `PersistentComponent` dangereux et complexe à utiliser. Les points ci-dessous viennent de la lecture du code, **à confirmer** en premier.
- Au changement de scène, un objet qui a un `PersistentComponent` est conservé. Si la nouvelle scène contient un objet du même nom, celui-ci n'est pas créé : l'identité repose sur le nom seul, donc deux objets sans rapport peuvent se remplacer.
- La persistance ne suit pas la hiérarchie : les enfants d'un objet persistant sont détruits s'ils n'ont pas eux-mêmes le composant, et un enfant persistant perd son parent.
- `Scene::Clear` vide aussi `EventBus`, donc un objet persistant perd ses abonnements. `Engine::Update` rappelle ensuite `Scene::Start`, qui relance `start()` sur les objets persistants à chaque scène.
- `keepPersistent` vaut `true` par défaut dans `Clear`, `LoadFromFile` et `Deserialize`. L'éditeur l'oubliait à deux endroits (corrigé au 2.21).
- **À décider :** remplacer le composant ou l'améliorer. Pistes :
  - conserver des données plutôt que des objets (`GameState` existe déjà), chaque scène recréant ses objets ;
  - des objets globaux chargés au démarrage du jeu, hors des scènes (scène ou prefabs déclarés dans `project.json`) ;
  - garder le composant, avec une identité stable, toute la descendance conservée et un `start()` appelé une seule fois.
- **Fini quand :** la solution retenue garde un score et une musique en changeant de scène, puis en revenant à la première, sans doublon, sans abonnement perdu et sans `start()` inattendu. Les stubs et `docs/scripting_api.md` sont à jour. Si `PersistentComponent` est retiré, il n'en reste aucune trace.
- **Fait le 2026-12-29.** Tous les défauts étaient confirmés. `PersistentComponent` est remplacé par une scène persistante, `build.persistent_scene` dans `project.json`. Notes :
  - C'est une scène ordinaire, chargée une seule fois au début du jeu ou au Play, avant les autres objets. Le chemin s'écrivait à la main dans `project.json` jusqu'au 2.23.
  - Un objet survit s'il vient de cette scène ou s'il est attaché à un objet qui en vient (`GameObject::IsPersistentInHierarchy`). Le marqueur `isPersistent` n'est pas enregistré.
  - `Scene::Clear`, `LoadFromFile` et `Deserialize` remplacent toujours tout. Seul `Scene::ChangeScene` garde les objets persistants.
  - `GameObject::Start` ne s'exécute qu'une fois. Un objet créé dans un `start()` au chargement était démarré deux fois.
  - Un abonnement à l'`EventBus` appartient à un script : `self.methode`, ou le nouveau paramètre `owner`. Il se termine avec ce script. Les autres sont retirés au changement de scène. Avant, un script détruit recevait encore les événements.
  - `Scene::Clear` ne vide plus l'`EventBus` : ouvrir un prefab pendant le Play coupait les abonnements du jeu (lu dans le code).
  - `load_scene` vers un fichier illisible garde la scène courante au lieu de la vider. Vers la scène persistante, il est refusé.
  - Le HUD persistant est dessiné au-dessus de celui de la scène. Une caméra principale persistante l'emporte sur celle de la scène.
  - `tests/smoke` fait l'aller-retour entre deux scènes avec une scène persistante : la CI le vérifie.
  - **Limite connue :** une scène qui contient encore un `PersistentComponent` affiche un avertissement, et l'objet ne survit plus. Il faut le déplacer dans la scène persistante.
  - Vérification, sur une copie du dépôt (Linux, Debug, clang, ASan sans détection de fuites) : trois cibles compilées, smoke test (disque et `data.pak`), contrôle des stubs, éditeur avec `--frames 30`, schéma d'architecture, et test jetable dans l'éditeur (Play/Stop, prefab ouvert en jeu, scène introuvable, Play sur la scène persistante, musique qui continue). N'ont pas été testés : l'ordre d'affichage du HUD et les builds Windows, Web et Android.

### [x] 2.23 — Scène persistante toujours ouverte dans l'éditeur
Ajouté au 2.22, qui crée la scène persistante côté moteur (`build.persistent_scene` dans `project.json`). Comportement validé avec l'utilisateur le 2026-12-29.
- Le panneau Hierarchy affiche deux nœuds racines : la scène ouverte et « Persistent », avec un astérisque si l'une ou l'autre est modifiée. En édition de prefab, seul le prefab s'affiche.
- Ajout par clic droit sur un nœud. Le bouton du haut ajoute dans la scène de l'objet sélectionné, sinon dans la scène ouverte.
- Glisser un objet d'un nœud à l'autre le change de scène avec ses enfants, avec undo/redo.
- Ctrl+S enregistre les deux scènes si elles sont modifiées, et `UnsavedChangesDialog` les liste séparément. « New Scene » et l'ouverture d'une scène ne remplacent que la première. Stop restaure les deux.
- Au premier enregistrement d'un nœud non vide, l'éditeur crée `assets/scenes/persistent.scene` et remplit `project.json`. Ouvrir ce fichier depuis le panneau Project signale qu'il est déjà ouvert.
- Un bouton sur le nœud masque les objets persistants dans la vue Scene seulement (rendu et clic), sans toucher à `isActive`, qui est enregistré.
- Piste : garder ces objets dans la scène active avec le marqueur `isPersistent`, et réutiliser `Scene::ChangeScene`. Le chargement au Play dans `ToolbarPanel` disparaît alors.
- **Fini quand :** on peut remplir la scène persistante, la modifier et l'enregistrer sans quitter la scène ouverte, et Play/Stop laisse les deux intactes.
- **Fait le 2026-12-29.** La piste est retenue : les objets persistants restent dans la scène active. Notes :
  - `PersistentSceneDocument` charge et enregistre ces objets dans l'éditeur. `Engine::LoadPersistentScene` ne sert plus qu'au jeu exporté.
  - `Scene::Serialize` et `SaveToFile` ne contiennent plus que la scène ouverte. Les objets persistants passent par `SerializePersistent` et `SavePersistentToFile`.
  - Deux fichiers de scène peuvent contenir les mêmes ID : un objet déplacé reçoit un nouvel ID en cas de collision, et l'undo remet l'ancien.
  - Si `assets/scenes/persistent.scene` existe sans être déclaré dans `project.json`, le premier enregistrement crée `persistent_2.scene`.
  - Ctrl+S n'écrit que ce qui est modifié. Une nouvelle scène vide s'enregistre avec « Save Scene as... ».
  - « New Scene » et l'ouverture d'une scène ne proposent d'enregistrer la scène persistante que si un objet est passé d'une scène à l'autre.
  - Un fichier persistant illisible verrouille le nœud, pour ne pas l'écraser. Une fois le fichier réparé, un double-clic dans le panneau Project le recharge.
  - « Auto-Calculate from Scene » de `Camera2d` ignore les objets persistants.
  - **Limites connues :**
    - « New Scene » et l'ouverture d'une scène vident tout l'historique d'undo, objets persistants compris.
    - N'enregistrer qu'une des deux scènes après un déplacement peut perdre ou dupliquer l'objet dans les fichiers.
    - Si l'ID de l'objet déplacé a changé, « New Scene » ne propose pas d'enregistrer la scène persistante.
    - Renommer le fichier persistant dans le panneau Project ne met pas `project.json` à jour.
    - Si le fichier est absent à l'ouverture du projet puis remis, il faut rouvrir le projet.
  - Vérification, sur une copie du dépôt (Linux, Debug, clang, ASan sans détection de fuites) : trois cibles compilées, smoke test (disque et `data.pak`), contrôle des stubs, éditeur avec `--frames 30`, schéma d'architecture, et test jetable (déplacements avec undo/redo, Play/Stop, enregistrement, vrai panneau avec souris et clavier simulés). N'ont pas été testés : le dépôt d'un prefab à la souris, les clics dans `UnsavedChangesDialog`, le rendu des objets masqués, le coût de l'astérisque sur une grosse scène (voir 2.17), et les builds Windows, Web et Android.

### [x] 2.13 — Classe chargée par `ScriptComponent`
Ajouté au 2.5.
- `ScriptComponent::Deserialize` appelle `LoadScript` sans avoir lu `className` dans le JSON. Le moteur prend alors la première classe du fichier : un `.py` qui en contient plusieurs charge toujours la première, quel que soit le choix enregistré dans la scène.
- **Fini quand :** deux objets qui utilisent deux classes différentes du même fichier gardent chacun la leur après sauvegarde et rechargement.
- **Fait le 2026-12-27.** Hypothèse confirmée. Enregistrer la scène ou faire Play/Stop écrasait aussi le choix. Notes :
  - `Deserialize` lit `className`. S'il est vide, la première classe du fichier est choisie. Le format `scriptName` n'est plus lu.
  - Une classe introuvable, ou qui n'hérite pas de `Component` (ce qui arrêtait le moteur), est une erreur signalée, sans repli sur la première classe. Le composant reste alors sans instance.
  - Ajouté au ticket : les propriétés d'un script qui ne se charge pas sont conservées, réenregistrées telles quelles, puis réappliquées quand il se charge.
  - Ajouté au ticket : le champ « Class » de l'inspecteur est toujours visible. Changer de classe garde les propriétés communes.
  - Undo et redo restaurent le script et la classe. Si les deux sont inchangés, l'instance Python est conservée, avec ses variables privées.
  - `get_component` faisait planter le moteur sur un objet dont le script n'avait pas pu être chargé : corrigé dans `BindCore.cpp`.
  - `tests/smoke` contient un second objet, `SecondaryObject`, qui utilise une autre classe de `smoke.py`.
  - **Reste ouvert, sans ticket :** une classe manquante ajoutée dans le `.py` n'est pas toujours vue sans relancer l'éditeur, car Python garde le module en mémoire.
  - Vérification, sur une copie du dépôt (Linux, Debug) : trois cibles compilées, smoke test (disque et `data.pak`), contrôle des stubs, et test jetable sous ASan sans détection de fuites (sauvegarde, undo, redo, retrait). La saisie dans l'inspecteur n'a pas été testée (voir 2.17), ni les builds Windows, Web et Android.

### [x] 2.16 — Tileset introuvable dans une TileMap
Ajouté au 2.7.
- Si la texture d'un tileset est introuvable au chargement, `TileMap::AddTileset` l'ignore sans message. Les identifiants des tilesets suivants se décalent, et l'enregistrement de la scène perd la référence.
- Piste : garder l'entrée avec son UUID et enregistrer son nombre de tuiles dans la scène, pour conserver les plages d'identifiants, puis journaliser une erreur.
- **Fini quand :** ouvrir puis enregistrer une scène dont une texture manque ne change ni ses tilesets ni ses tuiles, et l'erreur est visible.
- **Fait le 2026-12-28.** Hypothèse confirmée. Play/Stop et undo/redo perdaient aussi le tileset. Notes :
  - Dans la scène, chaque élément de `tilesets` est un objet `{ uuid, name, tileCount }`. L'ancien format (un simple UUID) n'est plus lu : l'entrée est signalée et ignorée.
  - Un tileset dont la texture manque ou est illisible reste dans la liste et réserve sa plage d'identifiants. Une erreur `[TileMap]` donne son nom et son UUID. Ses tuiles sont conservées mais pas dessinées. L'inspecteur et la palette affichent « (missing) ».
  - Réparation : remettre l'image avec son `.meta`, puis recharger la scène.
  - Un nouveau tileset dont la texture ne se charge pas n'est pas ajouté, et l'erreur est journalisée.
  - `tests/smoke` contient un tileset manquant, volontairement, suivi d'un vrai (`tiles.png`). La CI vérifie aussi que l'erreur est dans le log.
  - **Limites connues :** une image remplacée par une autre de taille différente décale toujours les tilesets suivants. Si la taille de tuile change pendant qu'une texture manque, la plage réservée garde l'ancien nombre de tuiles.
  - **Écarté, sans ticket :** déposer une image sur un tileset manquant pour le remplacer. Ce serait utile quand le `.meta` est perdu, notamment après une suppression depuis l'éditeur.
  - Vérification, sur une copie du dépôt (Linux, Debug, ASan) : trois cibles compilées, smoke test (disque et `data.pak`), contrôle des stubs, éditeur avec `--frames 30`, et test jetable (aller-retour par fichier, undo, redo, texture absente, corrompue puis remise). L'affichage dans l'inspecteur et la palette n'a pas été testé (voir 2.17), ni les builds Windows, Web et Android.

### [x] 2.19 — Undo sur un objet détruit pendant le Play
Ajouté au 2.11. Hypothèse issue de la lecture du code, **à confirmer** en premier.
- Les commandes d'undo gardent un pointeur brut vers leur `GameObject` ou leur composant. Si un script détruit l'objet pendant le Play, les commandes qui le visent restent dans l'historique, et Ctrl+Z accède à de la mémoire libérée.
- Pistes : retrouver l'objet par son identifiant au moment de l'undo, ou désactiver l'historique pendant le Play.
- **Fini quand :** modifier un objet pendant le Play, le détruire par script, puis faire Ctrl+Z ne provoque aucun accès invalide, vérifié avec ASan.
- **Fait le 2026-12-28.** Hypothèse confirmée, y compris pour un objet modifié avant le Play. Notes :
  - L'historique est vidé et désactivé pendant le Play (`CommandHistory::SetEnabled`, appelé par `ToolbarPanel`). Les commandes s'exécutent sans être conservées. Rien n'est perdu côté scène : Stop la restaure et vidait déjà l'historique.
  - Ajouté au ticket : la sélection avait le même défaut, et l'éditeur plantait dès la frame suivante, sans Ctrl+Z. Il plantait aussi hors Play, après l'annulation d'une création. `Editor` désélectionne maintenant un objet qui n'est plus dans la scène ni dans le prefab ouvert (`Scene::Contains`, plus une comparaison d'identifiant).
  - Même correction pour la peinture d'une TileMap et le glisser-déposer dans la hiérarchie, si l'objet est détruit pendant le geste. Le glissement du gizmo est annulé dans ce cas.
  - **Limites acceptées :** l'historique est commun à la scène et à l'éditeur de prefabs, donc modifier un prefab pendant le Play n'est pas annulable. Un objet ou un composant supprimé à la main pendant le Play est détruit immédiatement.
  - Vérification, sur une copie du dépôt (Linux, Debug, ASan) : test jetable de 14 scénarios, avec une souris simulée. Neuf provoquaient un accès invalide sur l'ancien code, tous passent sur le nouveau. Toutes les cibles compilées, smoke test, contrôle des stubs, éditeur avec `--frames 30`. N'ont pas été testés : `data.pak`, les builds Windows, Web et Android, et la sélection dans l'éditeur de prefabs.

### [x] 2.20 — Supprimer un parent dans la hiérarchie
Ajouté au 2.19. Hypothèse issue de la lecture du code, **à confirmer** en premier.
- « Delete Game Object » ne retire que l'objet visé (`Scene::ExtractGameObject`). Ses enfants restent dans la scène, avec un parent qui n'y est plus : ils sont toujours affichés dans la vue, mais disparaissent du panneau Hierarchy, qui part des objets sans parent. L'annulation d'une création a le même défaut si l'objet a reçu des enfants.
- Si la scène est enregistrée dans cet état, le `parentId` des enfants vise un objet absent. Au chargement, ils redeviennent des racines, avec un avertissement.
- Piste : retirer et réinsérer toute la descendance avec l'objet, comme `GameObject::Destroy`, qui détruit déjà les enfants. Conserver aussi la position dans la liste, qui décide de l'ordre d'affichage : la réinsertion se fait aujourd'hui à la fin.
- **Fini quand :** supprimer un parent retire ses enfants de la scène, et Ctrl+Z rétablit la hiérarchie et l'ordre d'affichage, vérifié avec ASan.
- **Fait le 2026-12-28.** Hypothèse confirmée. Supprimer un enfant avait aussi un défaut : il restait affiché dans le panneau, car son parent le gardait dans sa liste. Notes :
  - `Scene::ExtractHierarchy` et `InjectHierarchy` remplacent `ExtractGameObject` et `InjectGameObject`. Elles retirent et remettent l'objet avec sa descendance, à la même position dans la scène et au même rang parmi les enfants de son parent.
  - Ajouté au ticket : le glisser-déposer dans la hiérarchie est annulable (`ReparentCommand`). C'était nécessaire : sans cela, retirer la descendance provoquait un accès invalide dans l'historique, vérifié sur un prototype. **Hors Play, tout nouveau code de l'éditeur qui change un parent doit donc passer par `ReparentCommand`**, sauf juste après la création de l'objet.
  - Ajouté au ticket : déposer un prefab dans le vide du panneau Hierarchy est annulable.
  - Supprimer un parent désélectionne aussi ses descendants. Pendant le Play, ils sont détruits immédiatement.
  - **Reste ouvert, sans ticket :** le bouton œil (`isActive`) n'est pas annulable. C'est sans danger.
  - Vérification, sur une copie du dépôt (Linux, Debug, ASan sans détection de fuites) : test jetable de 7 scénarios, dont le glisser-déposer et la suppression dans le vrai panneau avec une souris simulée. Toutes les cibles compilées, smoke test (disque et `data.pak`), contrôle des stubs, éditeur avec `--frames 30`, schéma d'architecture. N'ont pas été testés : le dépôt d'un prefab à la souris (voir 2.17) et les builds Windows, Web et Android.

### [x] 2.18 — Build Windows en CI
Ajouté au 2.8, dont la montée de pybind11 cassait l'export Windows sans que la CI puisse le voir. À faire avant le chantier 3.
- Ajouter un job qui compile `FoxvoidStandalone` avec MinGW-w64 et `cmake/mingw-toolchain.cmake`, avec les mêmes options que `WindowsBuilder`.
- Vérifier que l'exécutable, les DLL Python, `python311._pth` et `python/python311.zip` sont présents (2.9).
- Étudier l'exécution du smoke test sous Windows en CI, si OpenGL 3.3 y est disponible (ajouté au 2.9).
- **Fini quand :** la CI compile la cible Windows à chaque push et pull request sur `main`, et reste verte.
- **Fait le 2026-12-28.** Aucune erreur de compilation Windows à corriger après les derniers tickets. Notes :
  - Le job `windows` compile sous Ubuntu 24.04, copie dans un dossier vide les seuls fichiers livrés (liste dans `docs/building.md`), puis lance le smoke test sous **Wine** avec le `data.pak` du job `linux`. Un fichier absent fait échouer le job.
  - Wine plutôt qu'un runner Windows : ces runners n'ont pas de GPU, il aurait fallu y ajouter une archive Mesa tierce. Wine utilise le rendu logiciel de Mesa (OpenGL 4.5).
  - Wine a ses propres versions de certaines DLL système : le vrai Windows reste à tester au 2.17.
  - Sous Wine, Python ne démarre pas si la sortie est redirigée vers un fichier : garder le pipe (`| tee`).
  - Vérification : commandes du job exécutées dans un conteneur Ubuntu 24.04 (GCC 13), `[SmokeTest] OK`. Un script en échec donne le code 1. Compilé aussi avec GCC 15 (Fedora). Le job n'a pas encore tourné sur GitHub : le premier push le confirmera.

### [x] 2.17 — Tutoriel Tap Hopper, exports et organisation des tests manuels
Ajouté au 2.7, à la demande de l'utilisateur. **Les tickets 2.17, 2.24 et 2.25 se font en dernier dans le chantier 2.**
- L'utilisateur ne fait pas de test manuel pendant les autres tickets du chantier 2. Claude rédige à la fin des tutoriels de petits jeux 2D, que l'utilisateur suit pour tout tester.
- **Décidé le 2026-12-29 :**
  - trois jeux, un ticket chacun : Tap Hopper (2.17), Platformer (2.24) et Wave Arena (2.25) ;
  - les tutoriels sont dans `docs/tutorials/`, en anglais, publiés sur le site ;
  - les fiches de test sont dans `tests/manual/`, en français. Elles resserviront après la migration vers raylib 6 (3.2 et 3.3) ;
  - les projets de jeu restent hors du dépôt. Il faut les garder : ils serviront d'état de référence au 3.1.
- Tap Hopper couvre :
  - 2.2 : manipuler les panneaux de l'éditeur en Debug, sans déclencher d'`assert` ;
  - 2.9 : export Windows depuis l'éditeur, copié sans le reste du dossier de build (liste dans `docs/building.md`), lancé par double-clic, avec un script qui importe `json`, `random` et `asyncio` ;
  - 2.15 : pendant un export, « Cancel », puis un nouvel export dans le même dossier ; fermer la fenêtre pendant un export (« Continue export », puis « Interrupt and quit ») ; export Android en « Portrait » ;
  - 2.21 : modifier une scène, puis fermer la fenêtre pendant un export ;
  - 2.14 : schéma d'architecture dans Firefox, thème clair et clics ;
  - exports Web, Windows et Android, avec des scripts Python qui s'exécutent (2.8).
- **Fait le 2026-12-29 :** tous les points de la fiche sont validés, sur Linux, Windows, le Web et Android.
- **Bugs trouvés :** l'export Web échouait si le chemin du projet contenait un espace, et la page Web étirait l'image des jeux qui ne sont pas en 16:9 (corrigés ici) ; hot reload (2.27).
- **Fini quand :** la fiche `tests/manual/tap-hopper.md` est remplie, et chaque bug trouvé est corrigé ou a son ticket.

### [x] 2.27 — Hot reload des scripts Python
Ajouté au 2.17, **à faire avant le 2.24** : les tutoriels suivants modifient beaucoup de scripts. Pendant Tap Hopper, l'utilisateur a dû relancer l'éditeur à chaque modification de script.
- **Confirmé par un test :**
  - une méthode modifiée pendant le Play est rechargée si une instance du script est vivante ;
  - un script modifié sans instance vivante (`Obstacle.py`, utilisé seulement par un prefab) garde son ancien code. `ScriptComponent::LoadScript` importe le module resté dans `sys.modules`, puis note la nouvelle date du fichier : la modification n'est plus jamais détectée ;
  - une valeur changée dans `__init__` ne remplace pas celle de l'instance, ni celle enregistrée dans la scène ou le prefab. C'est voulu, mais ce n'est pas documenté.
- **Lu dans le code, à confirmer :**
  - hors Play, seul l'objet sélectionné est surveillé (`OnInspector`). Les autres sont rechargés au premier `Update`, donc après un `start()` exécuté avec l'ancien code ;
  - un script qui échoue au chargement n'a pas d'instance, donc il n'est pas rechargé une fois corrigé.
- **À faire en premier :** reproduire dans l'éditeur le cas de l'utilisateur (« jamais fonctionné »). Les causes ci-dessus ne l'expliquent peut-être pas entièrement.
- **Piste :** noter la date de chargement par module, et non par composant, et recharger les modules modifiés avant `LoadScript` et avant le Play.
- **Fini quand :** un script modifié hors Play ou pendant le Play est pris en compte sans relancer l'éditeur, y compris pour un prefab, dans `start()` et après une erreur de syntaxe corrigée ; la règle sur les valeurs de `__init__` est documentée.
- **Fait le 2026-12-30.** Le cas de l'utilisateur est reproduit : au premier Play après une modification, `start()`, les méthodes abonnées à l'EventBus, les prefabs et les modules importés gardaient l'ancien code. Les deux derniers le gardaient jusqu'au redémarrage de l'éditeur. Notes :
  - Piste abandonnée : `ScriptEngine` surveille le dossier `assets/scripts` au lieu de noter une date par module. Une date par module ne couvrait ni les modules importés, ni un script dont l'import a échoué.
  - À chaque changement, **tous** les scripts du projet sont réimportés ensemble, pour que tous partagent les mêmes classes. Si l'import de l'un d'eux échoue, tous gardent leur ancien code jusqu'à la correction.
  - Hors Play, l'instance est recréée avec les valeurs de l'inspecteur. Pendant le Play, elle garde son état et change seulement de classe ; `start()` n'est pas rejoué.
  - Décidé : la valeur enregistrée dans la scène ou le prefab gagne sur celle de `__init__` (documenté dans `docs/scripting_api.md`).
  - Corrigé au passage : un rechargement pendant le Play supprimait les attributs créés dans `start()`.
  - Le hot reload n'existe plus que dans l'éditeur : `FoxvoidStandalone` ne vérifie plus la date des scripts à chaque frame.
  - Vérification, sur une copie du dépôt (Linux, Debug) : quatre sessions dans le vrai éditeur avec une souris simulée, smoke test (disque, `data.pak` et échec volontaire), contrôle des stubs, schéma d'architecture. Fiche `tests/manual/hot-reload.md` remplie par l'utilisateur, sans bug. Les builds Windows, Web et Android n'ont pas été lancés : la CI couvre Windows et le Web.

### [x] 2.29 — Saut freiné contre un mur de tuiles
Ajouté au 2.24, **à faire avant lui** : le tutoriel Platformer est construit autour de ce cas.
- **Confirmé par un test** (`FoxvoidStandalone`, projet jetable, tuiles de 32 px, vitesse horizontale de 300 px/s maintenue vers le mur, saut à 560 px/s, soit environ 160 px attendus) : le joueur ne monte que de 84 px avec un `RectCollider` de 24×44, et de 24 px avec un `CapsuleCollider` de même taille. Sa vitesse verticale est remise à zéro pendant la montée. Sur un sol plat, `is_grounded` reste stable.
- **Cause probable, à confirmer :** `PhysicsEngine::ResolveTileCollision` traite chaque tuile séparément. Le bord entre deux tuiles du mur, qui est à l'intérieur du mur, compte comme un plafond.
- **Piste :** ne pas pousser un objet par une face de tuile couverte par une tuile solide voisine. Vérifier aussi l'inverse : un objet qui tombe le long d'un mur ne doit pas être considéré comme posé au sol.
- **À vérifier aussi :** `Physics.raycast` semble toucher le `RectCollider` de l'objet qui lance le rayon (constaté pendant le même test, cause non isolée). Corriger ici si c'est simple, sinon ouvrir un ticket.
- **Fini quand :** avec un rectangle, un cercle et une capsule, un saut contre un mur de tuiles monte aussi haut qu'un saut libre, les vrais plafonds, sols et coins arrêtent toujours l'objet, et la CI vérifie le saut contre un mur (test séparé `tests/physics`, voir les notes).
- **Fait le 2026-12-30.** Cause confirmée. Le cercle était le plus touché (7 px au lieu de 155), et la chute le long d'un mur était freinée aussi, sans faux sol. Notes :
  - `TileMap::GetSolidTilesNear` remplace `GetCollisionRectsNear` et indique les faces couvertes par une tuile solide voisine, toutes couches solides confondues. `PhysicsEngine::ResolveTileCollisions` ne pousse jamais un objet par une face couverte.
  - La piste seule ne suffisait pas : dans un angle mur/plafond, l'objet était éjecté à travers un mur d'une tuile. Le contact **le moins profond** est donc résolu en premier, puis les autres sont réévalués.
  - La vitesse n'est annulée que si elle va vers la surface. Avant, un saut par-dessus un mur s'arrêtait net à son sommet. L'objet peut y être remonté de quelques pixels.
  - `on_collision` est appelé une fois par contact résolu avec les tuiles, et non plus une fois par tuile touchée.
  - `Physics.raycast` ignore un `RectCollider` qui contient l'origine du rayon.
  - Limites : un objet entièrement enfoui dans des tuiles n'est pas repoussé ; le joint entre deux TileMap n'est pas traité (lu dans le code).
  - Décidé : le test est un projet séparé, `tests/physics`, lancé par la CI Linux. Il ne tourne ni sous Wine ni depuis `data.pak`.
  - Vérification, sur une copie du dépôt (Linux, Debug) : `tests/physics` (il échoue avec l'ancienne physique), 60 grottes aléatoires sans sortie ni enfoncement, smoke test, contrôle des stubs, schéma d'architecture, démarrage de l'éditeur. Un pas de physique coûte environ 9 % de plus (une seule mesure, sur le prototype). Build et `tests/physics` relancés par l'utilisateur dans le projet. Le smoke test depuis `data.pak` et les builds Windows, Web et Android n'ont pas été lancés.

### [x] 2.24 — Tutoriel Platformer
Découpé du 2.17, qui fixe l'organisation. Deux niveaux, caméra qui suit, musique et HUD persistants. Images et sons générés par un script Python fourni dans le tutoriel. Points à couvrir, en Debug sauf les mesures de fluidité (RelWithDebInfo) :
  - 2.5 : fluidité à 144 Hz avec une caméra qui suit, bouton « Save » de « Physics Settings » ;
  - 2.7 : TileMap à deux couches (peindre, enregistrer, recharger), undo après un changement de taille de la grille, collisions avec une couche solide ;
  - 2.11 : dans l'inspecteur, modifier puis retirer un `Transform2d` et un `SpriteSheetRenderer`, puis Ctrl+Z et Ctrl+Y ;
  - 2.16 : TileMap à deux tilesets, retirer l'image du premier hors de l'éditeur (en gardant son `.meta`), rouvrir la scène (erreur dans la console, « (missing) » dans l'inspecteur et la palette), enregistrer, remettre l'image, puis rouvrir la scène ;
  - 2.20 : dans la hiérarchie, supprimer un parent puis un enfant, glisser un objet sous un autre puis vers le vide, déposer un prefab dans le vide, avec Ctrl+Z et Ctrl+Y à chaque fois ;
  - 2.22 : musique, score et HUD dans la scène persistante, aller-retour entre deux niveaux (la musique ne reprend pas au début, le HUD reste au-dessus), puis Play en ouvrant directement le second niveau ;
  - 2.23 : remplir la scène persistante depuis la hiérarchie (clic droit, objet glissé d'un nœud à l'autre, prefab déposé sur le nœud), avec Ctrl+Z et Ctrl+Y ; Ctrl+S et les astérisques, aussi sur une grosse scène (fluidité) ; masquer les objets persistants dans la vue Scene ; déplacer un objet puis « New Scene » (la question liste les deux scènes) ; fermer un prefab modifié.
- **Fini quand :** la fiche `tests/manual/platformer.md` est remplie, et chaque bug trouvé est corrigé ou a son ticket.
- **Fait le 2027-01-01.** Notes :
  - Décidé : pas d'ennemis ni d'export dans ce tutoriel ; le saut mural est seulement dans « Going further ».
  - Fiche remplie par l'utilisateur, sur Linux. Claude a testé les cinq points restants avec un programme jetable lié au code de l'éditeur (vrais boutons de l'inspecteur, copie du projet).
  - Bugs trouvés : 2.32 et 2.33. Aucun n'est corrigé ici.
  - Fluidité, mesurée par l'utilisateur dans l'éditeur (RelWithDebInfo, écran 2560×1600 à 240 Hz) : la puce Intel intégrée n'atteint pas 144 FPS (133 en moyenne), la RTX 4070 les atteint, avec 160 FPS sans limite. Dans une fenêtre cachée, le même niveau tourne à environ 600 FPS sur les deux cartes : le coût vient donc surtout de l'affichage de la fenêtre. Cause exacte non isolée, à mesurer au 3.1.
  - VSCode masque la RTX sur ce portable. Pour l'utiliser : `__NV_PRIME_RENDER_OFFLOAD=1 __GLX_VENDOR_LIBRARY_NAME=nvidia` devant la commande.

### [ ] 2.35 — `Physics.raycast` : coût lié à la taille de la carte
Ajouté au 2.33. **À faire avant le 2.25, dans la même conversation que le 2.30** (décidé le 2027-01-02) : les deux touchent la même fonction.
- **Mesuré** (RelWithDebInfo, TileMap pleine et solide) : un rayon de 200 px prend 2,3 ms sur une carte de 500×200 et 24 ms sur une carte de 1000×1000, y compris dans un jeu exporté.
- **Cause :** `PhysicsEngine::Raycast` demande tous les rectangles solides de la carte avec `TileMap::GetCollisionRects`.
- **Piste :** ne tester que les tuiles autour du rayon, avec `GetSolidTilesNear`. `GetCollisionRects` n'aurait alors plus d'appelant et serait à supprimer. Un long rayon en diagonale couvre encore beaucoup de tuiles : avancer case par case si cela ne suffit pas.
- **Fini quand :** le coût d'un rayon ne dépend plus de la taille de la carte, et `tests/physics` passe toujours.

### [ ] 2.30 — `Physics.raycast` : autres formes et rotation
Ajouté au 2.29. **À faire avant le 2.25, dans la même conversation que le 2.35** (décidé le 2027-01-02).
- **Confirmé par un test :** un rayon traverse les `CircleCollider` et les `CapsuleCollider`.
- **Lu dans le code, à confirmer :** les `PolygonCollider` sont ignorés aussi. Pour un `RectCollider`, `PhysicsEngine::Raycast` ne tient pas compte de la rotation, ni de l'échelle appliquée à `offset`.
- **Piste :** partir de `GetObjectColliderData`, qui donne déjà la géométrie réelle de chaque collider. Garder la règle du 2.29 : un collider qui contient l'origine est ignoré.
- **Fini quand :** un rayon touche les quatre colliders, tournés ou non, et `tests/physics` le vérifie.

### [ ] 2.25 — Tutoriel Wave Arena et bilan du chantier 2
Découpé du 2.17. Vue de dessus au clavier (Python n'a pas accès à la position de la souris), ennemis de plusieurs types, classement sur un serveur HTTP local lent. Points à couvrir, en Debug :
  - 2.6 : bouton Stop pendant une requête HTTP lente ;
  - 2.8 : dans l'inspecteur, une variable enum, une variable d'un type non géré (affichée `nom : [Type]`) et un `ScriptableObject` ; modifier un script pendant le Play (hot reload) ;
  - 2.13 : dans l'inspecteur, changer la classe d'un script dont le fichier en contient plusieurs, puis Ctrl+Z et Ctrl+Y ;
  - 2.19 : pendant le Play, sélectionner et modifier un objet qu'un script détruit (il est désélectionné, Undo et Redo sont grisés), puis Stop et vérifier que l'undo remarche ; ouvrir un prefab, sélectionner un de ses objets et le modifier ;
  - 2.21 : modifier une scène, un prefab et un script, puis fermer la fenêtre (« Cancel », puis « Save ») ; même question en ouvrant un autre fichier par double-clic dans le panneau Project, et pendant un export ; Échap ne ferme pas l'éditeur ; « Save As » sur un nom existant ; Ctrl+S et Ctrl+Z dans l'éditeur de code ;
  - 2.21 : renommer, puis supprimer la scène ouverte dans le panneau Project (limite connue, non testée) ;
  - 2.34 : dans l'inspecteur d'un `ScriptableObject`, une référence introuvable (« (missing) »), seule et dans une liste, puis déposer un asset dessus et enregistrer ; un entier de plus de 32 bits (« too large to edit here »), aussi dans un script ;
  - 2.33 : dans la vue Scene, se déplacer et zoomer sur une grande TileMap solide : aucune tuile ni aucun contour ne manque aux bords.
  - 2.30 et 2.35 : un script utilise `Physics.raycast` pour viser ou détecter des ennemis de formes différentes.
- **À confirmer :** `HttpClient` ne marche sans doute pas sur Android, car le manifeste du template n'a pas la permission `INTERNET` (lu dans le code au 2.17).
- **Fini quand :** la fiche `tests/manual/wave-arena.md` est remplie, et tous les points du chantier 2 sont vérifiés, corrigés ou ont leur ticket (au chantier 2 ou dans « Plus tard », selon la règle du chantier).

### [x] 2.26 — Police perdue dans les jeux exportés, ancre de caméra non enregistrée
Ajouté au 2.17. Deux bugs indépendants, à corriger avant le chantier 3.
- **Police (confirmé) :** un `TextRenderer` avec une police personnalisée utilise la police par défaut dans un jeu lancé depuis `data.pak`. `TextRenderer::SetFontPath` teste l'existence du fichier avec `std::filesystem::exists`, qui ne voit pas le contenu du `.pak`. Chercher le même test dans les autres composants.
- **Caméra (lu dans le code) :** `Camera2d::Serialize` n'enregistre pas `anchor`. Le choix « Top Left » est donc perdu à l'enregistrement et au Stop, et son undo est sans effet.
- **Fini quand :** les deux réglages sont conservés dans un jeu exporté, et le smoke test vérifie la police depuis `data.pak`.
- **Fait le 2027-01-02.** Les deux causes étaient les bonnes. Notes :
  - Police : `TextRenderer` laisse `AssetManager::GetFont` lire le disque ou `data.pak`. Aucun autre composant n'avait ce test. L'inspecteur affiche « Using Default Font » si le chargement échoue.
  - Ajouté au ticket : une police illisible n'est plus prise pour un succès. Avant, `GetFont` mettait en cache la police par défaut de raylib et changeait son filtre.
  - Caméra : `anchor` est enregistré sous forme d'entier. Absent ou invalide, il vaut `Center`, comme avant. Un choix « Top Left » déjà perdu dans une scène est à refaire.
  - Smoke test : le script vérifie le chargement de l'ancre. La CI cherche le chargement de la police dans le log (disque, `data.pak`, Windows), car un script ne peut pas le voir.
  - Vérification, sur une copie du dépôt (Linux, Debug) : smoke test depuis le disque et `data.pak`, échec volontaire, police illisible, aller-retour JSON et undo de l'ancre, stubs, physique, démarrage de l'éditeur, schéma d'architecture. Enregistrement, Stop et undo de l'ancre vérifiés à la main dans l'éditeur. Les builds Windows, Web et Android n'ont pas été lancés.

### [x] 2.28 — Valeurs perdues au chargement d'un `ScriptableObject`
Ajouté au 2.27. À corriger avant le 2.25, qui utilise un `ScriptableObject`.
- **Lu dans le code, à confirmer :** dans `ScriptableObject::Deserialize`, un seul `try` entoure toute la boucle. Si un `.asset` contient une variable retirée du script, le chargement s'arrête à cette variable et les suivantes gardent leur valeur par défaut. Enregistrer ensuite l'asset perd les vraies valeurs.
- **Piste :** ignorer la variable inconnue avec un message, comme `ScriptComponent::ApplySavedProperties` depuis le 2.27.
- **Fini quand :** un `.asset` qui contient une variable inconnue garde toutes ses autres valeurs.
- **Fait le 2027-01-01.** Cause confirmée par un test. Notes :
  - Un `try` par variable, au chargement comme à l'enregistrement. Une variable inconnue, liste ou référence comprise, est ignorée avec un message. Une valeur d'enum disparue laisse la valeur par défaut, sans arrêter les suivantes.
  - Ajouté au ticket : les listes de nombres, textes et booléens sont enregistrées et relues (avant, « Save Asset » les remplaçait par des `null`). L'inspecteur les affiche en lecture seule (`nom : [list]`). Une liste imbriquée ou d'enums n'est pas enregistrée, avec un message.
  - Ajouté au ticket : `DataManager.load_asset` lit `data.pak`. Avant, aucun `ScriptableObject` ne se chargeait dans un jeu exporté.
  - Limites : une variable renommée perd sa valeur à l'enregistrement suivant ; un entier de plus de 32 bits n'est plus enregistré, avec un message (voir 2.34).
  - Vérification, sur une copie du dépôt (Linux, Debug) : smoke test depuis le disque et `data.pak` (il échoue avec l'ancien moteur), échec volontaire, stubs, physique, démarrage de l'éditeur, schéma d'architecture. L'affichage `[list]` n'a pas été vu à l'écran : à regarder au 2.25. Les builds Windows, Web et Android n'ont pas été lancés.

### [x] 2.32 — Undo des couches et des sons dans l'inspecteur
Ajouté au 2.24. À corriger avant le chantier 3.
- **Confirmé par un test :**
  - dans l'inspecteur d'une `TileMap`, « Add Layer », « Vis » et « Solid » ne créent aucune commande d'undo. Annuler un changement de taille plus ancien restaure un état sans la nouvelle couche : elle est perdue avec ses tuiles, et Ctrl+Y ne les rend pas ;
  - Ctrl+Z après « Add SFX » laisse le son dans la liste : `AudioSource::Deserialize` ajoute les sons enregistrés sans vider la liste ;
  - « Play BGM » hors Play ne produit aucun son : seul `AudioSource::Update`, appelé pendant le Play, alimente le flux ;
  - au chargement, un `SpriteSheetRenderer` de HUD affiche un faux avertissement « No Transform2d found! », car il démarre avant la lecture de `isHUD`.
- **Lu dans le code, à confirmer :** renommer une couche ne s'annule pas non plus ; Ctrl+Y après la suppression d'un son ne le supprime pas.
- **Fini quand :** chaque action de l'inspecteur sur une couche ou un son s'annule et se rétablit, la musique s'écoute hors Play, et l'avertissement n'apparaît plus à tort.
- **Fait le 2027-01-02.** Les deux hypothèses étaient justes. Notes :
  - `Deserialize` applique seulement les différences : `AudioSource` garde les sons et la musique déjà chargés, `TileMap` garde ses textures. Un undo ne recharge donc plus l'image d'un tileset modifiée sur le disque : il faut rouvrir la scène.
  - « Show Tile Grid » s'annule aussi. `EditorUI::Checkbox` ne sérialise le composant qu'au clic, et non plus à chaque image.
  - Écoute hors Play : une seule musique à la fois. Elle s'arrête quand l'inspecteur n'affiche plus le composant, et au clic sur PLAY (`AudioSource::UpdatePreview` et `StopPreview`).
  - Le faux avertissement venait de `GameObject` : `AddComponent` démarrait chaque composant chargé avant la lecture de ses données. Un composant chargé démarre maintenant une seule fois, avec son objet.
  - Ajouté au ticket : un son introuvable garde son UUID et s'affiche « (missing) ». Avant, l'enregistrement suivant l'effaçait de la scène.
  - Ajouté au ticket : « Tint Color » des deux renderers de sprites s'annule. Dans le sélecteur de couleur, Ctrl+Z rend la couleur exacte, pour tous les composants.
  - Ajouté au ticket : cliquer sur un autre objet pendant la saisie de « Name » renommait aussi cet autre objet. L'inspecteur affiche maintenant l'ancien objet une image de plus, pour valider la saisie.
  - Vérification, sur une copie du dépôt (Linux, Debug) : suite de la CI Linux et schéma d'architecture, plus des tests jetables avec des clics simulés dans l'inspecteur et l'éditeur complet. L'écoute n'a été testée que sur un périphérique audio factice : à écouter au 2.25. Les builds Windows, Web et Android n'ont pas été lancés.

### [x] 2.33 — Grandes TileMap lentes à afficher
Ajouté au 2.24. À corriger avant le 3.1, qui fixe l'état de référence des performances.
- **Mesuré** (RelWithDebInfo, puce Intel, TileMap de 500×200, deux couches pleines) : 23 FPS dans l'éditeur, 19 avec la RTX. C'est donc le processeur qui limite. Un `Scene::Render` prend 11 à 15 ms, et l'éditeur en fait deux par image (vues Scene et Game). `PhysicsEngine::RenderDebug`, réservé à l'éditeur, prend 27 ms.
- **Lu dans le code :** `TileMap::Render` parcourt toutes les cellules, une fois par tileset et par couche, même hors de l'écran. Les jeux exportés sont donc concernés aussi.
- **Piste :** ne parcourir que les cellules visibles par la caméra, pour l'affichage comme pour les contours de collision. Attention à la rotation et à l'échelle négative. Une vue dézoomée sur toute la carte restera lente pour les contours.
- **Fini quand :** à un zoom normal, le coût d'affichage d'une TileMap ne dépend plus de sa taille.
- **Fait le 2027-01-02.** La piste était la bonne. Notes :
  - `Graphics::GetVisibleWorldArea` donne la zone du monde visible, à partir de la matrice de vue de raylib. Elle vaut pour les vues Game, Scene et Prefab, rotation et secousse de caméra comprises. `TileMap::Render` et `PhysicsEngine::RenderDebug` ne parcourent plus que cette zone.
  - Mesuré (RelWithDebInfo, temps CPU, deux couches pleines de tuiles de 32 px, zoom 1) : sur 500×200, `Render` passe de 11 à 0,13 ms et `RenderDebug` de 21 à 0,26 ms. Les temps sont les mêmes sur 1000×1000 (110 et 214 ms avant).
  - **Limite connue :** au zoom 0,1, le minimum de l'éditeur, `Render` prend encore environ 11 ms et `RenderDebug` 22 ms, quelle que soit la taille de la carte.
  - Bugs trouvés : 2.35 et 2.36.
  - Vérification, sur une copie du dépôt (Linux) : 810 images identiques au pixel près à l'ancien rendu (échelles négatives, rotations, zooms), suite de la CI Linux en RelWithDebInfo et en Debug, schéma d'architecture. Les FPS de l'éditeur complet n'ont pas été remesurés : à faire au 3.1. Les builds Windows, Web et Android n'ont pas été lancés.

### [x] 2.34 — Références et grands entiers dans un `ScriptableObject`
Ajouté au 2.28. À corriger avant le chantier 3, et de préférence avant le 2.25.
- **Confirmé par un test :**
  - deux assets qui se référencent l'un l'autre font planter le moteur : `DataManager::LoadAsset` ne met l'asset en cache qu'après son chargement complet ;
  - si l'asset référencé est introuvable, la variable reste à `None` et l'enregistrement efface la référence. Le 2.16 a déjà réglé ce cas pour les tilesets ;
  - un entier de plus de 32 bits est tronqué au chargement, et perdu à l'enregistrement.
- **Lu dans le code, à confirmer :**
  - un asset chargé par un script avec `load_asset` n'a pas de `__asset_uuid__`. Sa référence est enregistrée avec un UUID nul, donc impossible à recharger ;
  - `LoadReference` accepte encore un champ `path` que rien n'écrit : à supprimer ;
  - dans l'inspecteur, un entier de plus de 32 bits lève une exception que rien n'attrape. `ScriptComponent` a sans doute les mêmes limites sur les entiers.
- **Fini quand :** deux assets qui se référencent se chargent, une référence introuvable survit à un enregistrement, un grand entier est conservé ou refusé sans perte, et le smoke test le vérifie.
- **Fait le 2027-01-02.** Hypothèses confirmées, sauf l'exception dans l'inspecteur, lue dans le code mais pas reproduite avant correction. Notes :
  - Un asset entre dans le cache avant la lecture de ses variables. La clé est le chemin absolu : avant, `load_asset` et une référence donnaient deux objets différents pour le même fichier.
  - Une référence introuvable vaut `None` pour le script, même si `__init__` donne une autre valeur. Elle est réécrite à l'enregistrement tant que la valeur reste `None`. L'inspecteur affiche « (missing) ».
  - L'UUID est un membre C++ (`assetUUID`), rempli au chargement et à l'enregistrement. L'attribut Python `__asset_uuid__` et le champ `path` sont supprimés. Un fichier hors du dossier d'assets n'a ni UUID ni `.meta`.
  - Nombres en 64 bits (entiers et décimaux), pour `ScriptableObject` et `ScriptComponent`, avec un code commun : `PythonJson`. Au-delà, l'entier est refusé avec un message et les autres variables sont enregistrées. L'inspecteur affiche en lecture seule un entier de plus de 32 bits, et modifie toujours les décimaux en 32 bits.
  - Ajouté au ticket : un asset créé par un script est enregistré avec `scriptName` et `className`. Avant, il ne pouvait pas être rechargé.
  - **Limites connues :** si un script réordonne une liste, une référence introuvable peut être réécrite à la mauvaise place. Un script ne peut pas l'effacer avec `None`. Après avoir remis le fichier, il faut relancer l'éditeur ou redéposer l'asset. Les références déjà enregistrées avec un UUID nul sont à redéposer. Deux assets créés par script qui se référencent demandent d'enregistrer le premier une seconde fois.
  - Vérification, sur une copie du dépôt (Linux, Debug) : smoke test depuis le disque et `data.pak`, échec volontaire, stubs, physique, démarrage de l'éditeur, schéma d'architecture, et un test jetable dans l'éditeur (retrait d'un élément de liste, entier trop grand, assets créés par script). Les libellés de l'inspecteur et le glisser-déposer sur une référence introuvable n'ont pas été vus : à regarder au 2.25. Les builds Windows, Web et Android n'ont pas été lancés.

---

## Chantier 3 — Migration vers raylib 6

**Objectif :** exactement le même moteur 2D, sur raylib 6. **Aucune fonctionnalité 3D n'est ajoutée au moteur ici** : une régression doit pouvoir être attribuée à la migration sans hésiter.

**Pourquoi maintenant :** raylib 6.0 a revu ses structures de modèles et d'animation (`Model`, `ModelSkeleton`, `ModelAnimation`). Écrire la 3D sur l'ancienne version obligerait à la reprendre.

### [ ] 3.1 — Inventaire et état de référence
- Choisir la dernière version stable de la série 6 au moment du ticket, et lire ses notes de version et son `CHANGELOG`.
- Lister les fonctions, structures, options de build et éventuels patchs raylib utilisés par le moteur, puis repérer ceux qui changent. Zones à surveiller : modes de fenêtre et plein écran, système de configuration du build, callbacks de chargement de fichiers (VFS), rlgl (dont `rlGetMatrixModelview` et `rlGetFramebufferWidth`, utilisés par `Graphics::GetVisibleWorldArea` depuis le 2.33).
- Trouver une version de **rlImGui** compatible avec raylib 6, ainsi que la version d'imgui qui va avec.
- **Avant de migrer**, enregistrer un état de référence sur l'ancienne version : captures de scènes 2D, temps de frame, taille des exports.
- **Fini quand :** la liste des changements à faire et l'état de référence existent.

### [ ] 3.2 — Migration desktop
- Mettre à jour raylib et rlImGui, figés sur des versions précises, et adapter le code.
- Vérifier l'éditeur (docking, gizmos, render textures, redimensionnement, plein écran, écran haute densité), l'audio, les polices, les entrées clavier/souris/manette et le chargement depuis le `.pak`.
- **Fini quand :** l'éditeur et le Standalone tournent sous Linux et Windows, avec un rendu 2D identique aux captures de référence.

### [ ] 3.3 — Migration Web et Android, et choix GLES
- Porter les deux exports sur raylib 6.
- **Décision proposée : WebGL2 / GLES3 uniquement**, donc abandon de WebGL1 / GLES2. Les shaders et les ombres du chantier 4 en seront plus simples. Vérifier que raylib 6 permet GLES3 sur Android, et relever les options de build exactes dans sa documentation.
- Porter les shaders 2D existants vers **GLSL 330** (desktop) et **GLSL 300 es** (Web et Android).
- Si GLES3 pose problème sur Android, consigner la raison ici et prévoir GLSL 100 pour cette cible.
- **Fini quand :** le même projet 2D tourne sur les quatre cibles et le choix GLES est écrit dans `CLAUDE.md`.

### [ ] 3.4 — Prototype jetable : personnage animé sur les quatre cibles
Ce code n'entre **pas** dans le moteur. Il sert à découvrir les mauvaises surprises avant de concevoir la 3D.
- Charger depuis le `.pak` un GLB animé, exporté du logiciel réellement utilisé (Blockbench ou Blender), et l'afficher avec skinning GPU sur les quatre cibles.
- Afficher **deux instances du même modèle avec deux animations différentes**.
- Noter ce qui bloque : matériaux, textures intégrées, hiérarchie de nœuds, nombre d'os, performances, mémoire.
- **Fini quand :** les résultats sont notés et prêts à servir au 4.0.

---

## Chantier 4 — Intégrer la 3D low poly stylisée

**Ligne directrice :** du **simple mais stylisé**. Le photoréalisme n'est pas visé.

Les cibles visuelles :
- flat shading ou Lambert, couleurs par sommet et palettes ;
- brouillard, ombres simples ;
- toon, outline, pixellisation et rendu façon « PS1 » : après la v1.

**Ce qu'on ne fera pas :** PBR, GI, SSR, réflexions, LOD automatiques, streaming de monde. Le moteur doit pouvoir faire **des scènes 2D, 3D, ou 3D avec un HUD 2D**, et le HUD existant reste réutilisé tel quel.

**Contraintes transverses :**
- **Web et Android ne sont pas une étape finale.** Tout ticket qui touche au rendu, aux assets ou à la physique est vérifié sur les quatre cibles avant d'être clos.
- **La scène de démo grandit à chaque ticket.** Elle commence au 4.3 et devient le projet exemple du 4.19.
- Shaders selon le choix du 3.3 (GLSL 330 et GLSL 300 es).
- Assets chargeables depuis le `.pak` en Standalone.
- Chaque composant 3D suit la checklist « nouveau composant natif » de `CLAUDE.md` : sérialisation, inspecteur, undo/redo, binding Python, stubs, documentation.

### [ ] 4.0 — Document de conception 3D
- Claude rédige `docs/design/3d.md` dans la conversation, puisque c'est un fichier de contexte autorisé. S'appuyer sur les résultats du 3.4.
- Décisions à prendre :
  - **coexistence 2D/3D** : par scène ou dans une même scène ;
  - **ordre des passes** de rendu : ombres, 3D opaque, 3D transparente, 2D monde, HUD ;
  - **collisions** : hooks `OnCollision2D`/`OnCollision3D`, type générique ou `EventBus` ;
  - **représentation de la rotation** : quaternion en interne, Euler dans l'inspecteur ;
  - **unités** (1 unité = 1 mètre) et **repère** (Y vers le haut, comme raylib) ;
  - **format d'asset** : GLB recommandé (un seul fichier, textures intégrées) ;
  - **budgets** : lumières, os par squelette, triangles et draw calls de la scène de référence ;
  - **physique** : Jolt, isolé derrière une interface `PhysicsWorld3d`.
- **Fini quand :** le document est validé. Les tickets suivants s'y réfèrent.

### [ ] 4.1 — Découpler `Component` de la 2D
- L'interface de base `Component` contient `OnCollision(const Collision2D&)` et inclut donc `physics/colliders/Collision2D.hpp`. Appliquer la solution choisie au 4.0.
- `Scene::Render` trie par `Transform2d::zIndex`. Un objet sans `Transform2d` (donc un objet 3D) doit être traité proprement.
- **Pas de compatibilité avec les scripts Python 2D existants.** Choisir les noms de hooks les plus clairs pour la 2D et la 3D, supprimer les anciens, et adapter les scripts de test et les templates.
- **Fini quand :** `Component.hpp` n'inclut plus rien de spécifique à la 2D, aucun ancien hook ne subsiste, et les collisions et le tri 2D fonctionnent avec la nouvelle API.

### [ ] 4.2 — `Transform3d`
- Position en `Vector3`, rotation en `Quaternion`, échelle en `Vector3`. Hiérarchie parent/enfant avec matrices globales en cache, invalidées quand le transform change.
- Sérialisation, inspecteur (Euler en degrés), binding Python et stubs.
- Commande undo/redo `Transform3dCommand`.
- **Fini quand :** une hiérarchie de trois niveaux suit correctement son parent, survit à une sauvegarde et un rechargement, et ses modifications s'annulent.

### [ ] 4.3 — `Camera3d` et passe de rendu 3D
- Composant `Camera3d` : perspective ou orthographique, FOV, plans near et far, caméra principale.
- Dans `Engine::Render`, une passe `BeginMode3D` avant la passe 2D monde, puis le HUD.
- Un hook `Render3D()` séparé de `Render()`, ou une autre solution, selon le 4.0.
- Raycast écran vers monde exposé à Python, par exemple pour cliquer sur un objet.
- **Créer la scène de démo** : pour l'instant, une caméra, une grille et un HUD 2D.
- **Fini quand :** la scène de démo s'affiche sur les quatre cibles, avec le HUD par-dessus la 3D.

### [ ] 4.4 — Assets 3D dans `AssetManager` et `AssetRegistry`
- Chargement et cache des `Model` et `ModelAnimation` (GLB en priorité, OBJ pour le statique), libérés au shutdown.
- Fichiers `.meta`, inclusion dans le `.pak`, chargement en Standalone sur les quatre cibles.
- Affichage des modèles dans le `ProjectPanel` de l'éditeur, avec rechargement quand le fichier change.
- Message d'erreur clair pour un fichier non pris en charge.
- **Fini quand :** un GLB texturé, chargé depuis le `.pak`, s'affiche sur les quatre cibles.

### [ ] 4.5 — `MeshRenderer` et primitives
- Afficher un `Model` d'asset, ou une primitive générée (`GenMeshCube`, `Plane`, `Sphere`, `Cylinder`).
- Matériau simple : couleur, texture optionnelle, couleurs par sommet, et un drapeau `unlit`. La couleur est propre à l'instance, pas au modèle partagé.
- **Tri des objets transparents** de l'arrière vers l'avant, après les opaques.
- **Frustum culling** simple par boîte englobante.
- Binding Python : changer de mesh ou de couleur.
- Garder la soumission des meshes séparée du composant, pour permettre plus tard l'instancing.
- **Fini quand :** deux instances du même modèle ont deux couleurs différentes, un objet transparent s'affiche correctement devant un opaque, et le profiler montre que les objets hors champ ne sont pas dessinés.

### [ ] 4.6 — Éclairage stylisé
- Shader « lit » maison : lumière directionnelle, lumière ambiante (ou hémisphérique : ciel et sol), quelques lumières ponctuelles en nombre limité, brouillard linéaire ou exponentiel.
- Un mode flat shading (normales par face) et un mode lissé.
- Composants `DirectionalLight` et `PointLight`, et réglages d'environnement (ambiance, brouillard, couleur du ciel) au niveau de la scène.
- **Fini quand :** la scène de démo est éclairée et embrumée de la même façon sur les quatre cibles, en flat et en lissé.

### [ ] 4.7 — Éditeur : caméra et vue de scène 3D
- `EditorCamera3d` : orbite, pan, zoom, et un mode vol libre façon WASD.
- Grille au sol et axes.
- Bascule de la vue de scène entre 2D et 3D.
- **Fini quand :** on navigue librement dans la scène de démo, et la vue 2D fonctionne comme avant.

### [ ] 4.8 — Éditeur : sélection et icônes 3D
- Sélection par rayon : AABB d'abord, puis précision au mesh.
- Icônes cliquables pour les lumières et les caméras, contour ou boîte autour de l'objet sélectionné.
- **Fini quand :** cliquer sélectionne l'objet visible le plus proche, y compris quand des boîtes englobantes se chevauchent.

### [ ] 4.9 — Éditeur : gizmo 3D et undo/redo
- ImGuizmo en mode 3D (translation, rotation, échelle, espace local ou monde, snapping), branché sur `Transform3dCommand`.
- Création rapide d'objets 3D : primitives, lumières, caméra.
- **Fini quand :** un glissement complet du gizmo donne une seule entrée d'undo, y compris sur un objet enfant.

### [ ] 4.10 — `Animator3d` : lecture
- Lecture des animations glTF avec le skinning GPU de raylib 6, et un fallback CPU si une cible l'exige.
- **Pose par instance :** deux objets qui partagent un modèle ne doivent pas partager leur pose.
- Clips, boucle, vitesse, lecture et arrêt depuis Python.
- **Fini quand :** deux personnages issus du même GLB jouent deux animations différentes en même temps, sur les quatre cibles.

### [ ] 4.11 — `Animator3d` : états, fondus et événements
- États et transitions, fondu simple entre deux clips.
- Événements d'animation vers `OnAnimationEvent`, comme `Animator2d`.
- **Fini quand :** le personnage de démo passe du repos à la marche sans à-coup, et un événement de pas déclenche un son.

### [ ] 4.12 — Ombres : shadow map de base
- Une seule shadow map pour la lumière directionnelle, sans filtrage.
- Prendre en compte les objets animés dans la passe d'ombre.
- Composants : un objet peut projeter et recevoir, ou non.
- **Fini quand :** le personnage animé projette une ombre correcte sur les quatre cibles.

### [ ] 4.13 — Ombres : qualité et réglages
- PCF léger, réglages de résolution, de biais et de distance.
- Stabiliser l'ombre quand la caméra bouge.
- Option pour désactiver les ombres, notamment sur Android.
- **Fini quand :** l'ombre ne scintille pas quand la caméra bouge et ne présente ni acné ni décollement visible sur la scène de démo.

### [ ] 4.14 — Physique 3D : intégration de Jolt
- Ajouter Jolt par FetchContent avec un commit figé, derrière une **option CMake** pour qu'un jeu 2D ne l'embarque pas.
- Interface `PhysicsWorld3d` : **aucun type Jolt** dans les composants ni dans les bindings Python.
- Compiler Jolt et le moteur avec les mêmes définitions `JPH_*` et des options cohérentes (RTTI, exceptions, SIMD).
- Vérifier les quatre cibles, avec un job system **mono-thread sur le Web**.
- Pas fixe et interpolation partagés avec la 2D (voir 2.5), synchronisation Jolt ↔ `Transform3d`.
- **Fini quand :** un cube tombe et s'immobilise sur un sol statique sur les quatre cibles, et un build sans Jolt compile toujours.

### [ ] 4.15 — Physique 3D : corps rigides et colliders simples
- `RigidBody3d` (statique, cinématique, dynamique), avec une API Python cohérente avec `RigidBody2d`. Si l'API 2D est maladroite, la corriger ici plutôt que de copier ses défauts.
- Colliders box, sphere et capsule.
- **Affichage debug des colliders** dans l'éditeur et en jeu.
- **Fini quand :** une pile de cinq cubes reste stable, et les colliders affichés correspondent aux objets.

### [ ] 4.16 — Physique 3D : meshes, triggers et requêtes
- Colliders mesh (statique uniquement) et convex hull.
- Triggers et événements de collision vers les composants et Python (selon 4.0 et 4.1). Les callbacks Jolt peuvent arriver pendant le pas de simulation : mettre les événements en file et les distribuer après.
- Couches de collision simples et `raycast_3d` exposé à Python.
- **Fini quand :** un script Python reçoit les entrées et sorties d'un trigger, et un raycast touche un décor en triangles.

### [ ] 4.17 — `CharacterController3d`
- Basé sur `JPH::CharacterVirtual`, sans l'exposer : pentes, marches, état « au sol ».
- API Python proche de `RigidBody2d` : mêmes noms pour les mêmes notions.
- **Fini quand :** un contrôleur écrit uniquement en Python fait marcher et sauter le personnage sur des pentes et des marches, sur les quatre cibles.

### [ ] 4.18 — Validation finale des exports et performances
Les exports ont été vérifiés à chaque ticket. Ici, on mesure et on corrige.
- Mesurer la scène de démo sur les quatre cibles : temps de frame, mémoire, taille du téléchargement Web, temps de démarrage.
- Comparer aux budgets du 4.0 et mesurer le coût des appels C++/Python avec quelques centaines de scripts actifs.
- Tester au moins un appareil Android modeste et plusieurs navigateurs.
- **Fini quand :** les mesures sont documentées et les dépassements de budget corrigés ou acceptés explicitement.

### [ ] 4.19 — Projet exemple, documentation et v1.0
- **Dernier nettoyage :** relire l'API Python et les formats de fichiers dans leur ensemble. C'est la dernière occasion de renommer ou de supprimer sans contrainte.
- Vérifier qu'il ne reste ni code de compatibilité, ni API dépréciée, ni code mort.
- Ajouter un champ `format_version: 1` à `project.json`, aux scènes et aux prefabs. Un fichier sans ce champ, ou avec une autre version, est refusé avec un message clair. La question de la compatibilité ne se posera qu'à partir d'ici.
- Finaliser la scène de démo : terrain, personnage animé, lumière, ombres, brouillard, physique, son, HUD 2D, le tout scripté en Python.
- Mettre à jour `README.md` (le moteur n'est plus « 2D game engine ») et `docs/scripting_api.md`, et ajouter un guide « premier projet 3D ».
- **Fini quand :** une personne extérieure peut cloner, compiler et lancer la démo en suivant uniquement la documentation. Taguer la **v1.0**.

---

## Plus tard

Bugs confirmés qui ne bloquent pas le chantier 3 (règle au début du chantier 2). Ils gardent leur numéro et peuvent être pris à tout moment.

### [ ] 2.31 — Saut freiné contre des `RectCollider` empilés
Ajouté au 2.29. Non bloquant pour le 2.24, dont les murs sont en tuiles.
- **Confirmé par un test :** un mur fait d'objets `RectCollider` empilés freine le saut comme les tuiles avant le 2.29 (84 px avec un rectangle, 7 px avec un cercle, 24 px avec une capsule, au lieu de 155). En attendant, utiliser un seul grand collider.
- `ResolveCollision` traite chaque paire d'objets séparément et ne connaît pas les voisins : la solution des tuiles ne s'applique pas telle quelle.
- **Piste :** pour chaque objet, réunir ses contacts avec les objets fixes et résoudre le moins profond en premier. À prototyper : rien ne dit que cela suffit sans la notion de face couverte.
- **Fini quand :** un saut contre des `RectCollider` empilés monte aussi haut qu'un saut libre, ou la limite est documentée si la correction coûte trop cher.

### [ ] 2.36 — TileMap à l'échelle négative décalée de ses collisions
Ajouté au 2.33.
- **Lu dans le code, à confirmer :** avec une échelle négative, `TileMap::Render` dessine chaque tuile une case trop à droite (ou trop bas) par rapport à ses collisions. `DrawTexturePro` prend la valeur absolue de la taille, alors que `GetCellRect` décale la case. Les tuiles ne sont pas non plus retournées.
- **Fini quand :** l'image et les contours de collision se superposent pour toute échelle.

---

## Après la v1

Idées notées pour ne pas les perdre. **Rien ici ne bloque la v1**, et aucun de ces points n'est commencé avant son tag.

- **HUD décrit en XML.** Un langage de balises qui crée directement les composants UI existants. Le parsing est la partie facile ; le vrai sujet est la **mise en page** (ancrages, tailles relatives, conteneurs). Ne pas viser la compatibilité HTML/CSS.
- **TileMap 3D.** Demande de l'instancing ou de la fusion de meshes, ainsi que des colliders fusionnés.
- **`SaveManager` local.** JSON dans un dossier utilisateur propre à chaque plateforme, avec IDBFS ou `localStorage` sur le Web et le stockage interne sur Android. API Python : `save(key, data)`, `load(key)`, `has(key)`. À avancer si un jeu en a besoin plus tôt.
- **Post-process stylisé.** Pixellisation (rendu basse résolution puis upscale au plus proche voisin), rendu façon « PS1 », outline (profondeur et normales), rampe toon, posterisation, dithering, avec une pile d'effets par caméra ou par scène.
- **Modules C++ optionnels côté jeu**, compilés statiquement avec le jeu. Pas de plugins DLL.

---

## Annexe — Correspondance avec l'ancienne numérotation

| Ancien | Nouveau | | Ancien | Nouveau |
|---|---|---|---|---|
| 1.0 | 0.1 | | 3.0 | 4.0 |
| 1.1 | 1.1 | | 3.1 | 4.2 |
| 1.2 | 1.3 | | 3.2 | 4.3 |
| 1.3 | 1.2 | | 3.3 | 4.4 |
| 1.4 | 1.4 | | 3.4 | 4.5 |
| 1.5 | Après la v1 | | 3.5 | 4.6 |
| 1.6 | 1.5 | | 3.6 | 4.7 et 4.8 |
| 2.1 | 2.1 | | 3.7 | 4.9 |
| 2.2 | 0.2 et 2.2 | | 3.8 | 4.10 et 4.11 |
| 2.3 | 2.4 | | 3.9 | 4.12 et 4.13 |
| 2.4 | 2.5 | | 3.10 | Après la v1 |
| 2.5 | 2.6 | | 3.11 | 4.14 |
| 2.6 | 4.1 | | 3.12 | 4.15 et 4.16 |
| 2.7 | 2.3 | | 3.13 | 4.17 |
| 2.8 | 2.7 | | 3.14 | 4.18 et règle transverse |
| 2.9 | 0.3 | | 3.15 | 4.3 (début) et 4.19 |

Nouveaux tickets : 3.1 à 3.4 (raylib 6), 2.8 (pybind11 3.x, ajouté au 0.2), 2.12 et 2.13 (ajoutés au 2.5), 2.14 (ajouté au 2.12), 2.15 (ajouté au 2.6), 2.16 et 2.17 (ajoutés au 2.7), 2.18 (build Windows en CI, ajouté au 2.8), 2.19 (ajouté au 2.11), 2.20 (ajouté au 2.19), 2.21 (ajouté au 2.15), 2.22 (ajouté au 2.21), 2.23 (ajouté au 2.22), 2.24 et 2.25 (découpés du 2.17), 2.26 et 2.27 (ajoutés au 2.17), 2.28 (ajouté au 2.27), 2.29 (ajouté au 2.24), 2.30 et 2.31 (ajoutés au 2.29), 2.32 et 2.33 (ajoutés au 2.24), 2.34 (ajouté au 2.28), 2.35 et 2.36 (ajoutés au 2.33), 0.4 (build Web en CI, découpé du 0.3 ; fait, avec l'empaqueteur `FoxvoidPacker`).
