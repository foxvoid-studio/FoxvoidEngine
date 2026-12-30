# Python Scripting API

Welcome to the Foxvoid Engine Python API reference. All components and systems exposed here can be accessed directly in your Python scripts.

## Keeping objects between scenes

`SceneManager.load_scene` destroys the objects of the current scene. To keep a music player, a score manager or a pause menu, put them in the **persistent scene**. In the editor, it is the **Persistent** node of the Hierarchy panel, always open next to the current scene. Right-click it to add an object, or drag an object onto it.

The first time you save it, the editor creates `assets/scenes/persistent.scene` and adds it to `project.json`:

```json
"build": {
    "start_scene": "assets/scenes/menu.scene",
    "persistent_scene": "assets/scenes/persistent.scene"
}
```

Its objects are loaded once, when the game begins, and live until it ends. In the editor, Play uses them whatever the open scene, and Stop restores them. The eye button of the node hides them in the Scene view only. Their `start()` is called once, before the one of the other objects.

- An object also survives if it is attached to a persistent object: `new_object.set_parent(self.game_object)`.
- Do not load the persistent scene with `load_scene`: it is refused.
- The HUD of the persistent scene is drawn above the one of the current scene.
- If the persistent scene has a main camera, it is used instead of the one of the current scene.

For simple values such as a score, `Globals` is enough: it also keeps its values between scenes.

### Event subscriptions

A method of a script stays subscribed as long as the script exists. Any other function is unsubscribed when the scene changes, unless you give its owner:

```python
EventBus.subscribe("coin_collected", self.on_coin_collected)
EventBus.subscribe("coin_collected", lambda payload: self.add(1), owner=self)
```

## Editing scripts while the editor is open

The editor reloads the scripts of `assets/scripts` when you save one of them, and always before Play. You never need to restart it.

- **Outside Play**, the scripts are created again with the values of the Inspector.
- **During Play**, the objects keep their variables and use the new methods at once. `start()` is not called again: a change in it applies to new objects, and to the next Play.
- **If a script cannot be imported**, for example because of a syntax error, the Console shows the error and all the scripts already loaded keep their old code until you fix it.
- The global variables of a script file go back to their initial value at each reload.

### Default values

The value of a public variable is saved in the scene or the prefab, and **this saved value wins** over the one in `__init__`:

    self.speed = 240.0   # only used the first time the script is added to an object
    self._timer = 0.0    # private: never saved, always comes from the script

To change the speed of an existing object, use the Inspector. For a prefab, open it and save it.

## Reference

::: foxvoid
