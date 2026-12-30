# Tests manuels — Hot reload des scripts (ticket 2.27)

À faire avec le projet Tap Hopper, l'éditeur compilé en Debug et lancé depuis un terminal.
Les scripts peuvent être modifiés dans VS Code ou dans l'éditeur de code intégré.
Résultat à noter : `[x]` réussi, `[!]` bug (avec une ligne d'explication), `[-]` non testé (avec la raison).

Après chaque modification, la console affiche « Scripts reloaded. » en moins d'une seconde. Ne jamais relancer l'éditeur.

## Hors Play

- [X] `Player.py` : ajouter `Debug.log("start A")` au début de `start()`, puis Play. Le message s'affiche dès le premier Play.
- [X] `Obstacle.py` (utilisé seulement par le prefab) : même modification, puis Play. Le message s'affiche pour chaque obstacle.
- [X] `Player.py` : ajouter `self.test_value = 5` dans `__init__`, avec le joueur sélectionné. La variable apparaît dans l'inspecteur et la scène est marquée comme modifiée. La retirer du script : elle disparaît.
- [X] Changer `jump_speed` dans l'inspecteur, puis modifier `Player.py`. La valeur de l'inspecteur est conservée.
- [X] Ouvrir le prefab `Obstacle`, modifier `Obstacle.py` : le prefab reste ouvert et ses valeurs sont conservées.
- [X] Modifier une propriété dans l'inspecteur, modifier le script, puis Ctrl+Z et Ctrl+Y : l'undo marche toujours.

## Pendant le Play

- [X] `GameManager.py` : dans `on_obstacle_passed`, remplacer `+= 1` par `+= 10`. Le score change de 10 en 10, sans repartir de zéro.
- [X] `Player.py` : modifier `jump()`. Le nouveau saut s'applique, le joueur garde sa position.
- [X] Stop : la scène est revenue à son état d'avant Play. Au Play suivant, les modifications sont toujours là.

## Erreurs

- [X] Hors Play, ajouter une erreur de syntaxe dans `GameManager.py`. L'erreur s'affiche avec sa ligne, et Play utilise l'ancien code. La corriger : la console affiche « Scripts reloaded. ».
- [X] Même chose pendant le Play : le jeu continue avec l'ancien code.
- [X] Ouvrir l'éditeur alors que `Player.py` contient déjà une erreur de syntaxe, ouvrir la scène, puis corriger : le joueur fonctionne au premier Play, avec ses valeurs de l'inspecteur.

## Bugs trouvés

| Test | Ce qui se passe | Suite (corrigé, ou ticket) |
|---|---|---|
