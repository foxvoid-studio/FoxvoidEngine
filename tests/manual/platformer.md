# Tests manuels — Platformer (ticket 2.24)

À faire en suivant `docs/tutorials/platformer.md`. Chaque test indique l'étape du tutoriel après laquelle le faire.
Résultat à noter : `[x]` réussi, `[!]` bug (avec une ligne d'explication), `[-]` non testé (avec la raison).

## Préparation

- [X] La CI est verte sur le dernier commit de `main`.
- [X] L'éditeur est compilé en Debug (`cmake -B build -DCMAKE_BUILD_TYPE=Debug`), pour que les `assert` soient actifs.
- [X] Il est lancé depuis un terminal, à la racine du dépôt : `./build/FoxvoidEngine 2>&1 | tee /tmp/platformer.log`

## Pendant le tutoriel

- [X] **2.5** — Étape 1 : après « Save » dans « Physics Settings », fermer et rouvrir l'éditeur. La gravité est toujours `0, 1400`, et `project.json` la contient.
- [X] Étape 2 : `make_assets.py` s'exécute sans erreur. Les images et les sons apparaissent dans le panneau Project.
- [X] **2.7** — Étape 4 : peindre les deux couches, enregistrer, rouvrir la scène. Les tuiles sont identiques et seule la couche `Ground` arrête le joueur.
- [X] Étape 4 : chaque coup de pinceau, rectangle et pot de peinture s'annule avec Ctrl+Z et revient avec Ctrl+Y.
- [X] **2.29** — Étape 5 : sauter en restant appuyé contre un mur, à gauche puis à droite. Le saut monte aussi haut qu'un saut libre.
- [X] **2.29** — Étape 5 : tomber en restant appuyé contre un mur. La chute n'est pas freinée et le joueur ne peut pas sauter pendant la chute.
- [X] Étape 6 : aucune ligne n'apparaît entre les tuiles quand la caméra bouge.
- [X] Étape 7 : pièces, pics et chute dans un trou fonctionnent.
- [X] **2.23** — Étape 8 : clic droit sur « Persistent » puis « Add Game Object », Ctrl+Z, Ctrl+Y. L'objet disparaît puis revient sous « Persistent ».
- [X] **2.23** — Étape 8 : glisser `Score` de la scène vers « Persistent », Ctrl+Z, Ctrl+Y. L'objet change de nœud à chaque fois, avec ses valeurs.
- [X] **2.23** — Étape 8 : les deux nœuds ont un astérisque. Ctrl+S les enlève, et `project.json` contient `persistent_scene`.
- [X] Étape 9 : une partie complète fonctionne, jusqu'au message de fin.

## Persistance entre les niveaux (après l'étape 9)

- [X] **2.22** — Passer du niveau 1 au niveau 2. La musique continue sans reprendre au début (elle monte à chaque phrase de 4 secondes).
- [X] **2.22** — Finir le niveau 2 et recommencer : même chose en revenant au niveau 1. Le score repart de zéro.
- [X] **2.22** — Dans les deux niveaux, le score reste visible au-dessus du décor.
- [X] **2.22** — Dans le niveau 1, ajouter un objet HUD temporaire au même endroit que le score (`RectTransform` et `ShapeRenderer` avec « Is HUD »). Pendant le Play, le score est dessiné par-dessus. Supprimer l'objet.
- [X] **2.22** — Ouvrir `level_2`, puis Play : la musique, le score et les sons fonctionnent.
- [X] Stop après un changement de niveau : la scène ouverte avant le Play revient, sans astérisque.

## Tests destructifs, sur une copie

Fermer l'éditeur, copier le dossier `Platformer` en `Platformer Test` et ouvrir la copie. L'original servira de référence au ticket 3.1.

### TileMap

- [X] **2.7** — Réduire « Grid Width » de 60 à 30 dans `level_1`, puis Ctrl+Z : les tuiles de droite reviennent, sur les deux couches. Ctrl+Y : elles disparaissent.
- [!] **Confirmé** — Changer la taille de la grille, cliquer sur « Add Layer », peindre sur la nouvelle couche, puis Ctrl+Z plusieurs fois et Ctrl+Y autant de fois. Noter si la couche et ses tuiles sont perdues. → La couche et ses tuiles sont perdues. Testé par Claude avec un programme lié au code de l'éditeur.
- [X] **2.16** — Dans `level_1`, le premier tileset est `terrain`. Fermer l'éditeur et déplacer `terrain.png` hors du projet, en laissant `terrain.png.meta`.
  - [X] Rouvrir la scène : une erreur s'affiche dans la console, et « terrain (missing) » dans l'inspecteur et dans la palette. Le décor s'affiche toujours correctement.
  - [X] Peindre une tuile de `decor`, enregistrer et fermer l'éditeur.
  - [X] Remettre l'image et rouvrir la scène : toutes les tuiles sont à leur place, avec la bonne image.

### Inspecteur

- [X] **2.11** — Sur `Player`, modifier la position du `Transform2d`, puis retirer le composant (clic droit, « Remove Component »). Ctrl+Z deux fois, puis Ctrl+Y deux fois, puis Ctrl+Z deux fois : tout revient, et l'éditeur ne plante pas.
- [X] **2.11** — Même chose avec le nombre de colonnes du `SpriteSheetRenderer`.
- [!] **Confirmé** — Sur `Game Manager`, ajouter un son avec « Add SFX », puis Ctrl+Z. Noter si le son reste dans la liste. → Il reste, et la scène reste marquée comme modifiée. Testé par Claude avec un programme lié au code de l'éditeur.
- [!] **Confirmé** — Hors Play, cliquer sur « Play BGM ». Noter si la musique se joue normalement. → La lecture reste à 0 s, donc aucun son. Testé par Claude avec un programme lié au code de l'éditeur, sur un périphérique audio virtuel.

### Hiérarchie

Faire Ctrl+Z, puis Ctrl+Y après chaque action.

- [X] **2.20** — Glisser une pièce sous `Goal`, puis dans le vide. Elle garde ses composants.
- [X] **2.20** — Remettre la pièce sous `Goal`, puis supprimer `Goal` : la pièce disparaît avec lui, et les deux reviennent avec Ctrl+Z.
- [X] **2.20** — Supprimer seulement la pièce enfant.
- [X] **2.20** — Déposer le prefab `Coin` dans le vide de la hiérarchie.
- [X] **2.23** — Déposer le prefab `Coin` sur le nœud « Persistent ».

### Scène persistante et enregistrement

- [X] **2.23** — Modifier un objet de la scène seulement, puis un objet persistant seulement : l'astérisque apparaît sur le bon nœud, et Ctrl+S n'écrit que le fichier concerné (voir la console).
- [X] **2.23** — Cliquer sur l'œil de « Persistent » : le HUD disparaît de la vue Scene, mais reste dans la vue Game.
- [X] **2.23** — Glisser une pièce vers « Persistent », puis « File > New Scene ». La question liste les deux scènes. « Cancel » : rien ne change.
- [X] **2.23** — Ouvrir le prefab `Coin`, modifier le rayon de son collider, puis fermer le prefab. La question s'affiche. « Cancel » le garde ouvert, « Save » l'enregistre.

## Fluidité (RelWithDebInfo)

Compiler dans un autre dossier, puis lancer l'éditeur depuis la racine du dépôt :

```bash
cmake -B build-release -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build-release -j
./build-release/FoxvoidEngine
```

Supprimer `build-release` à la fin.

- [X] **2.5** — Dans « Performance Profiler », choisir 144 FPS, sur un écran à 144 Hz. Courir dans le niveau 1 : le joueur et le décor bougent sans à-coups. Noter le FPS moyen. Le moteur tourne à 133 FPS moyen, en sachant qu'il me semble que le moteur ne tourne pas sur la rtx, mais sur le cpu. → Il tourne sur la puce graphique Intel intégrée, pas sur le processeur. Les 133 FPS ne sont pas reproduits par Claude : 144 FPS dans une fenêtre cachée, avec 1,8 ms de calcul par image.
- [X] **2.5** — Même test à 30 et à 60 FPS : la vitesse et la hauteur des sauts ne changent pas.
- [!] **2.23** — Dans la copie du projet, enregistrer `level_1` sous le nom `big`, passer la grille à 500×200 et remplir les deux couches au pot de peinture. Peindre, déplacer un objet et taper du texte dans l'inspecteur : noter les ralentissements, surtout quand on relâche la souris ou une touche. → 23 FPS en permanence, même sans rien faire. Peindre, annuler ou modifier un champ du joueur prend moins de 0,1 ms, et la comparaison au relâchement quelques ms. Mesuré par Claude, sans souris réelle.
- [X] **2.23** — Dans `big`, Ctrl+S : noter la durée, et vérifier que l'astérisque disparaît. → Environ 10 ms, l'astérisque disparaît. Mesuré par Claude.

## Documentation

- [X] `mkdocs serve` : « Platformer » est dans le menu « Tutorials », la page s'affiche bien et ses liens fonctionnent, y compris ceux vers une section.

## Bugs trouvés

| Test | Ce qui se passe | Suite (corrigé, ou ticket) |
|---|---|---|
| TileMap | « Add Layer », « Vis » et « Solid » ne s'annulent pas. Annuler un changement de taille plus ancien supprime la couche ajoutée et ses tuiles, et Ctrl+Y ne les rend pas. | Ticket 2.32 |
| Inspecteur | Ctrl+Z après « Add SFX » laisse le son dans la liste. | Ticket 2.32 |
| Inspecteur | « Play BGM » hors Play ne produit aucun son. | Ticket 2.32 |
| Console | Faux avertissement « No Transform2d found! » au chargement d'un `SpriteSheetRenderer` de HUD. | Ticket 2.32 |
| Fluidité | Une TileMap de 500×200 pleine fait tomber l'éditeur à 23 FPS. | Ticket 2.33 |
