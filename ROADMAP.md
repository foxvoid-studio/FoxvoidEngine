# ROADMAP — Foxvoid Engine

> Chaque ticket = une conversation (voir `CLAUDE.md`).
> Les constats ci-dessous ont été faits le 2026-12-22 et sont **à revérifier au début de chaque ticket** : le code fait foi.
> Statuts : `[ ]` à faire · `[~]` en cours · `[x]` terminé · `[-]` abandonné (avec la raison).

Ordre conseillé : **ticket 2.2 en premier** (décidé après le hotfix 0.1 : tant que les dépendances ne sont pas figées, un `cmake` peut casser le build et rendre invérifiable le critère « les deux cibles compilent »), **puis chantier 1, puis le reste du chantier 2, puis chantier 3**. Le chantier 2 prépare le 3, notamment avec les tickets 2.3, 2.4 et 2.6.

---

## Hors roadmap — correctifs urgents

### [x] 0.1 — Hotfix build : couleurs d'onglets ImGui renommées
- Un rebuild a récupéré imgui `docking` en 1.93.2 WIP (2026-12-16). Les alias `ImGuiCol_TabActive`, `TabUnfocused` et `TabUnfocusedActive`, renommés en 1.90.9, y ont été retirés.
- Correctif : passage à `TabSelected`, `TabDimmed` et `TabDimmedSelected` dans `Editor::ApplyModernTheme()`. Les deux cibles compilent.
- Deuxième casse, levée au lancement : `[imgui-error] AddFontDefault() font selection heuristic parameters changed`. rlImGui chargeait la police par défaut en 13 px, puis l'éditeur imposait Roboto en 28 px, et le choix entre police bitmap et vectorielle d'imgui ne concordait plus. Correctif : les polices de l'éditeur sont chargées dans un callback `rlImGuiSetLoadFontsCallback(LoadEditorFonts)`, ce qui empêche rlImGui d'appeler `AddFontDefault()`.
- Note : rlImGui fusionne toujours sa propre police Font Awesome après le callback. C'est redondant mais sans effet visible. On peut la retirer avec `NO_FONT_AWESOME` en 2.2.
- Vérifié en RDP le 2026-12-22 : l'éditeur démarre, charge un projet (TappyPlane) et le scripting Python 3.14 fonctionne.
- Point resté ouvert, à traiter en 2.2 : le build utilise le **Python 3.14** du système (Fedora 43) avec pybind11 v2.11.1. La compilation passe, mais le comportement à l'exécution n'a pas été vérifié.

---

## Chantier 1 — Rendre le moteur agnostique de la plateforme Foxvoid.com

**Objectif :** plus aucune dépendance à Foxvoid.com (API Django, login JWT, pubs, `window.FoxvoidConfig`). Le moteur garde son nom, **Foxvoid Engine**, ainsi que le module Python `foxvoid`.

**À conserver :** `HttpClient` et son binding Python. Il est générique, et chaque jeu pourra parler à son propre backend.

**Hors périmètre :** les URLs `github.com/foxvoid-studio/...` dans `CMakeLists.txt`, qui hébergent les dépendances Python Windows et WASM. C'est de l'hébergement de dépendances, pas la plateforme. On décidera en 2.2 s'il faut les déplacer.

### [ ] 1.0 — Sort des modifications non commitées
Au 2026-12-22, `ProjectSettings.*` (profils cloud dev/prod) et `PubManager.cpp` (pont JS pour les pubs) contiennent du travail non commité qui concerne exactement ce qui va être supprimé.
- Décision de l'utilisateur : archiver ce travail sur une branche (par exemple `archive/foxvoid-platform`) ou l'abandonner.
- Les opérations git sont faites par l'utilisateur. Claude ne propose que les commandes.
- **Fini quand :** `main` part d'un arbre propre.

### [ ] 1.1 — Supprimer `PubManager` (publicités récompensées)
- Fichiers concernés : `src/network/PubManager.*`, l'appel `PubManager::Initialize()` dans `src/core/Engine.cpp`, le binding dans `src/scripting/bindings/BindNetwork.cpp`, et les stubs (`PythonStubs.hpp` et `foxvoid/__init__.pyi`).
- Cette suppression fait aussi disparaître une injection de commande : `system("xdg-open ...")` est appelé avec un `placementId` non échappé.
- **Fini quand :** les deux cibles compilent et `grep -ri "PubManager\|RewardedAd\|showFoxvoidAd" src foxvoid docs` ne renvoie plus rien.

### [ ] 1.2 — Supprimer `CloudManager` et `CloudItem`
- Fichiers concernés : `src/cloud/` (le dossier entier), le glob `src/cloud/*.cpp` dans `CMakeLists.txt`, les bindings `CloudManager`/`CloudItem` dans `BindNetwork.cpp` (dont `push/pull_scriptable_object` et `pull_inventory`), et `CloudManager::Initialize` dans `src/main.cpp`.
- Dans l'éditeur, `ProjectPanel.cpp` contient le template de script « Cloud Item Class », `IsCloudItemFile` et `ScriptType::CloudItem`.
- Le code EM_JS qui lit `window.FoxvoidConfig` (JWT et game key) part aussi.
- `ScriptableObject` reste. Seule sa synchronisation cloud disparaît.
- **Fini quand :** les deux cibles compilent et il ne reste plus aucune référence à `Cloud` dans `src/`.

### [ ] 1.3 — Supprimer l'authentification dans l'éditeur
- Fichiers concernés : le menu « Cloud » et la popup « Cloud Login » dans `src/editor/MainMenuBar.cpp`, et l'auto-login par refresh du token dans `src/editor/Editor.cpp` (vers les lignes 178 à 220).
- Il faut aussi retirer `GetLocalAccessToken`, `GetLocalRefreshToken`, `SaveLocalAuth` et le fichier `.foxvoid_auth.json`.
- **Fini quand :** l'éditeur s'ouvre, charge un projet existant et n'émet plus aucune requête réseau au démarrage.

### [ ] 1.4 — Nettoyer `ProjectSettings` et le format `project.json`
- Retirer la section `cloud`, ainsi que `api_url`, `game_slug`, `game_key` et les fallbacks `https://foxvoid.com`.
- Compatibilité : un `project.json` existant qui contient une clé `cloud` doit continuer à se charger. Il faut décider si la clé est ignorée ou supprimée au prochain `Save()`.
- `CreateNewProject` ne doit plus générer de section `cloud`.
- **Fini quand :** un ancien projet et un nouveau projet s'ouvrent tous les deux sans erreur.

### [ ] 1.5 — Remplacer la sauvegarde cloud par une sauvegarde locale *(optionnel, à confirmer)*
Les scripts qui utilisaient `push_save`/`pull_save` n'ont plus d'équivalent.
- Proposition : un `SaveManager` local, en JSON dans un dossier utilisateur propre à chaque plateforme, avec IDBFS ou `localStorage` sur le Web et le stockage interne sur Android. Une API Python simple : `save(key, data)`, `load(key)`, `has(key)`.
- **Fini quand :** un `ScriptableObject` peut être sauvegardé puis relu sur desktop et sur le Web.

### [ ] 1.6 — Audit final et documentation
- Grep global : `foxvoid.com`, `Foxvoid Studio`, `jwt`, `token`, `game_key`, `ads`.
- Mettre à jour `README.md`, `docs/index.md`, `docs/scripting_api.md`, `mkdocs.yml` et les stubs.
- Vérifier `web/web_shell.html` et le template Android pour y chercher des restes éventuels.
- **Fini quand :** le grep est vide (hors nom du moteur et module `foxvoid`) et la documentation correspond au code.

---

## Chantier 2 — Corriger les fragilités du dépôt

**Objectif :** réduire la dette qui posera problème plus tard, en particulier pour la 3D. Chaque point a été repéré lors d'une première lecture et **doit être confirmé** au début du ticket.

### [ ] 2.1 — Hygiène du dépôt
- `imgui.ini` et `recent_projects.json` sont suivis par git alors que ce sont des états locaux. Il faut les sortir du suivi (`git rm --cached`) et compléter le `.gitignore`.
- Ajouter au `.gitignore` les fichiers d'auth résiduels s'il en reste après le chantier 1.
- Le `README.md` contient des erreurs : URL de clone factice, `cmake --build.` sans espace, « Custom AABB » alors que la physique fait du SAT avec des polygones, cercles et capsules, et « CMake 3.15 » alors que `CMakeLists.txt` exige la 3.20.
- `todo.md` est à intégrer à cette roadmap (voir 2.8), puis à supprimer.

### [ ] 2.2 — Builds reproductibles
- Plusieurs dépendances FetchContent suivent des branches mouvantes : imgui `docking`, rlImGui `main`, ImGuizmo `master`, ImGuiColorTextEdit `master` et portable-file-dialogs `main`. Un build peut casser du jour au lendemain. Il faut les **figer sur des commits précis**.
- `target_compile_definitions(FoxvoidEngine PRIVATE NDEBUG)` force NDEBUG même en Debug, ce qui désactive les `assert`. Il vaut mieux s'appuyer sur `CMAKE_BUILD_TYPE`.
- Décider de l'hébergement des archives Python Windows et WASM, aujourd'hui sur `github.com/foxvoid-studio`.
- **pybind11 et Python 3.14** : vérifier que pybind11 v2.11.1 fonctionne avec le Python 3.14 du système. Sinon, monter pybind11 à une version qui le gère, ou figer la version de Python recherchée par `find_package`. Attention à la cohérence avec les Python embarqués pour les exports (3.11 pour Windows et WASM, 3.10 pour Android).
- Partir des commits récupérés le 2026-12-22, qui compilent : imgui `59cd7cafc`, rlImGui `5c17e70`, ImGuizmo `5b473bc`, pfd `c12ea8c`, ImGuiColorTextEdit `ca2f9f1`.
- **Fini quand :** un build depuis zéro sur une machine propre donne exactement les mêmes versions.

### [ ] 2.3 — Performance de `GetComponent<T>()`
- `GetComponent` fait un parcours linéaire avec `dynamic_cast`. Il est appelé dans le comparateur de tri de `Scene::Render` (environ n·log n casts par frame) et plusieurs fois par objet et par frame dans `PhysicsEngine::Update`.
- Pistes :
  - un cache des composants par `std::type_index` dans `GameObject` ;
  - un tri sur une clé précalculée, par exemple un vecteur de paires (z, GameObject*) ;
  - plus tard, des listes de composants par type tenues par la `Scene`.
- **Fini quand :** le profiler de l'éditeur montre un gain sur une scène de test avec plus de 1000 objets, sans changer l'API publique ni l'API Python.

### [ ] 2.4 — Physique 2D : pas de temps fixe et gravité configurable
- `PhysicsEngine::Update` intègre avec le `deltaTime` variable de la frame. C'est non déterministe et ça favorise l'effet tunnel quand le framerate chute. Il faut passer à un **pas fixe avec accumulateur**, et éventuellement un `fixed_update` côté Python.
- La gravité est codée en dur (il y a un `TODO` dans `PhysicsEngine.cpp`). Elle doit aller dans `ProjectSettings`, avec un champ dans l'éditeur.
- La taille des cellules de la `SpatialHashGrid` est fixée à 100 px. On peut la rendre configurable, ou au minimum la documenter.
- Ce ticket prépare le 3.13, car Jolt suppose lui aussi un pas fixe.

### [ ] 2.5 — Cycle de vie de `HttpClient` et du GIL
- Sur desktop, chaque requête lance un `std::thread` détaché. Si le moteur s'arrête (ou si l'interpréteur Python est finalisé) pendant une requête, le callback peut viser un objet ou un interpréteur détruit, et le programme peut planter à la fermeture.
- Pistes : suivre les requêtes en vol, les annuler ou les attendre dans `Engine::~Engine`, avant `ScriptEngine::Shutdown()` ; ignorer les callbacks qui arrivent après l'arrêt.
- Vérifier la gestion du GIL dans les bindings (`SAFE_GIL_ACQUIRE`), puisque les callbacks repassent par `MainThreadDispatcher`.

### [ ] 2.6 — Découpler `Component` de la 2D
- L'interface de base `Component` contient `OnCollision(const Collision2D&)` et inclut donc `physics/colliders/Collision2D.hpp`. C'est un obstacle à la 3D.
- Pistes : un type de collision générique, ou deux hooks (`OnCollision2D` et `OnCollision3D`), ou un passage par `EventBus`. La décision se prend dans la conversation.
- `Scene::Render` trie par `Transform2d::zIndex`. Il faut prévoir comment un objet sans `Transform2d` (donc un objet 3D) sera traité.
- **Fini quand :** `Component.hpp` n'inclut plus rien de spécifique à la 2D et le comportement 2D reste identique.

### [ ] 2.7 — Source unique pour les stubs Python
- Les stubs existent en double : `src/scripting/PythonStubs.hpp` (une chaîne C++ écrite dans les projets) et `foxvoid/__init__.pyi`. Le risque de divergence est permanent, et la 3D va beaucoup élargir l'API.
- Piste : garder `foxvoid/__init__.pyi` comme source et générer `PythonStubs.hpp` au build (CMake `file(READ)` puis `configure_file`).

### [ ] 2.8 — TileMap : couches encodées en base64
Ce ticket reprend `todo.md`.
- Sérialiser les couches en base64 (ou en base64 compressé) au lieu de longues listes d'entiers dans le JSON.
- Garder le chargement de l'ancien format pour la compatibilité.

### [ ] 2.10 — Échec propre quand la fenêtre ne s'ouvre pas
- Constaté le 2026-12-22 en lançant l'éditeur via SSH sans affichage : GLFW échoue (« DISPLAY missing ») et le programme part en **segfault** au lieu de s'arrêter proprement.
- Cause probable : `Engine::Engine` appelle `InitAudioDevice()`, `LoadRenderTexture()` et crée l'`Editor` (`Engine.cpp:65-77`) **avant** de vérifier `IsWindowReady()` à la ligne 81.
- **Ordre de fermeture :** à la fermeture de l'éditeur, des textures et des FBO (`Editor::m_sceneTexture`, texture ID 7) sont libérés **après** `CloseWindow()`, donc sans contexte OpenGL. Cause probable : le membre `m_editor` n'est détruit qu'après la fin du corps de `Engine::~Engine`. Il faut le réinitialiser explicitement (`m_editor.reset()`) avant `CloseWindow()`, et vérifier aussi les autres ressources GPU.
- **Audio absent :** si `InitAudioDevice()` échoue (session RDP sans sortie son, par exemple), le moteur continue, ce qui est bien, mais `CloseAudioDevice()` émet un warning. Il faut tester `IsAudioDeviceReady()`.
- **Fini quand :** sans affichage, l'éditeur et le Standalone affichent une erreur claire et quittent avec un code non nul. La fermeture normale ne libère plus aucune ressource GPU après `CloseWindow()`.

### [ ] 2.9 — CI de compilation
- Aujourd'hui, la seule CI déploie la documentation MkDocs.
- Ajouter un workflow GitHub Actions qui compile les cibles `FoxvoidEngine` et `FoxvoidStandalone` sous Linux, et ajouter le Web plus tard si le coût est raisonnable.
- Optionnel : un smoke test qui lance le Standalone sur un projet minimal et le quitte après N frames.

---

## Chantier 3 — Intégrer la 3D low poly stylisée

**Ligne directrice :** du **simple mais stylisé**. Raylib (OpenGL 3.3, GLES 2/3 et WebGL) plus le scripting Python ne visent pas le photoréalisme, et on ne le vise pas.

Les cibles visuelles :
- flat shading ou Lambert, couleurs par sommet et palettes ;
- brouillard, ombres simples ;
- toon, outline et pixellisation en option ;
- un rendu basse résolution façon « PS1 » est possible grâce à la render texture que le moteur utilise déjà.

**Ce qu'on ne fera pas :** PBR, GI, SSR, réflexions, LOD automatiques, streaming de monde. Le moteur doit pouvoir faire **des scènes 2D, 3D, ou 3D avec un HUD 2D**, et le HUD existant reste réutilisé tel quel.

**Contraintes transverses :**
- Shaders compatibles **GLSL 330** (desktop) **et GLSL 100/300 es** (Web et Android), selon le schéma `GLSL_VERSION` de raylib.
- Assets chargeables depuis le `.pak` en Standalone : vérifier le chargement des modèles glTF depuis la mémoire ou le VFS.
- Chaque composant 3D suit la checklist « nouveau composant natif » de `CLAUDE.md`.

### [ ] 3.0 — Document de conception 3D
- Claude rédige `docs/design/3d.md` dans la conversation, puisque c'est un fichier de contexte autorisé.
- Décisions à prendre :
  - **coexistence 2D/3D** : par scène ou dans une même scène ;
  - **ordre des passes** de rendu : 3D, puis 2D monde, puis HUD ;
  - **représentation de la rotation** : quaternion en interne, Euler dans l'inspecteur ;
  - **unités** (1 unité = 1 mètre) et **repère** (Y vers le haut, comme raylib) ;
  - **format d'asset** : glTF/GLB recommandé ;
  - **budget de lumières** ;
  - **physique** : Jolt ou alternative.
- **Fini quand :** le document est validé. Les tickets suivants s'y réfèrent.

### [ ] 3.1 — `Transform3d`
- Position en `Vector3`, rotation en `Quaternion`, échelle en `Vector3`. Hiérarchie parent/enfant avec matrices globales en cache, invalidées quand le transform change.
- Sérialisation, inspecteur (Euler en degrés), binding Python et stubs.
- Commande undo/redo `Transform3dCommand`.

### [ ] 3.2 — `Camera3d` et passe de rendu 3D
- Composant `Camera3d` : perspective ou orthographique, FOV, plans near et far, caméra principale.
- Dans `Engine::Render`, une passe `BeginMode3D` avant la passe 2D monde, puis le HUD.
- Un hook `Render3D()` séparé de `Render()`, ou une autre solution, selon le résultat de 2.6 et 3.0.
- Raycast écran vers monde exposé à Python, par exemple pour cliquer sur un objet.

### [ ] 3.3 — Assets 3D dans `AssetManager` et `AssetRegistry`
- Chargement et cache des `Model` et `ModelAnimation` (glTF/GLB, OBJ), libérés au shutdown.
- Fichiers `.meta`, inclusion dans le `.pak`, chargement en Standalone sur les quatre plateformes.
- Affichage des modèles dans le `ProjectPanel` de l'éditeur.

### [ ] 3.4 — `MeshRenderer` et primitives
- Afficher un `Model` d'asset, ou une primitive générée (`GenMeshCube`, `Plane`, `Sphere`, `Cylinder`).
- Matériau simple : couleur, texture optionnelle, couleurs par sommet, et un drapeau `unlit`.
- Binding Python : changer de mesh ou de couleur.

### [ ] 3.5 — Éclairage stylisé
- Shader « lit » maison : lumière directionnelle, lumière ambiante (ou hémisphérique : ciel et sol), quelques lumières ponctuelles en nombre limité, brouillard linéaire ou exponentiel.
- Un mode flat shading (normales par face) et un mode lissé.
- Composants `DirectionalLight` et `PointLight`, et réglages d'environnement (ambiance, brouillard, couleur du ciel) au niveau de la scène.

### [ ] 3.6 — Éditeur : vue de scène 3D
- `EditorCamera3d` : orbite, pan, zoom, et un mode vol libre façon WASD.
- Grille au sol, axes, icônes pour les lumières et les caméras.
- Sélection par rayon : AABB d'abord, puis précision au mesh.
- Bascule de la vue de scène entre 2D et 3D.

### [ ] 3.7 — Éditeur : gizmo 3D et undo/redo
- ImGuizmo en mode 3D (translation, rotation, échelle, espace local ou monde, snapping), branché sur `Transform3dCommand`.
- Création rapide d'objets 3D : primitives, lumières, caméra.

### [ ] 3.8 — Animation squelettique : `Animator3d`
- Lecture des animations glTF, avec un skinning GPU si raylib 5.5 le permet sur toutes les cibles et un fallback CPU sinon.
- États et clips, boucle, vitesse, fondu simple entre deux clips.
- Événements d'animation vers `OnAnimationEvent`, comme `Animator2d`.

### [ ] 3.9 — Ombres
- Une seule shadow map pour la lumière directionnelle, avec PCF léger. Vérifier le support des textures de profondeur en WebGL et GLES2, avec un fallback si besoin.
- Réglages : résolution, biais, distance.

### [ ] 3.10 — Post-process stylisé *(optionnel)*
- Pixellisation (rendu en basse résolution, puis upscale au plus proche voisin), outline (profondeur et normales), rampe toon, posterisation et dithering.
- Une pile d'effets configurable par caméra ou par scène.

### [ ] 3.11 — Physique 3D : intégration de Jolt
- Ajouter Jolt par FetchContent avec un commit figé, et vérifier qu'il compile pour les quatre cibles (Emscripten et Android compris).
- Monde physique à pas fixe (voir 2.4) et synchronisation Jolt ↔ `Transform3d`.

### [ ] 3.12 — Physique 3D : corps rigides et colliders
- `RigidBody3d` (statique, cinématique, dynamique).
- Colliders box, sphere, capsule, mesh (statique uniquement) et convex hull.
- Triggers et événements de collision vers les composants et Python (selon le résultat de 2.6).
- `raycast_3d` exposé à Python.

### [ ] 3.13 — `CharacterController3d`
- Basé sur `JPH::CharacterVirtual` : pentes, marches, état « au sol ».
- API Python proche de `RigidBody2d`, pour que le portage des contrôleurs de joueur reste naturel.

### [ ] 3.14 — Exports 3D
- Vérifier le rendu, les shaders et les assets 3D en Web (WebGL2) et sur Android (GLES3).
- Mesurer les performances sur une scène low poly de référence.

### [ ] 3.15 — Projet exemple et documentation
- Un petit projet low poly de démonstration : terrain, personnage animé, lumière, ombres, brouillard, HUD 2D.
- Mettre à jour `README.md` (le moteur n'est plus « 2D game engine ») et `docs/scripting_api.md`.
