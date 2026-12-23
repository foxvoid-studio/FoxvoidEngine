// Data for the class hierarchy viewer (viewer.html).
//
// Class fields:
//   id           Exact C++ name.
//   namespace    Folder under src/, "/" separated.
//   kind         "base" | "abstract" | "interface" | "concrete".
//   stereotype   Label above the name ("static" = only static members).
//   extends      Parent id, or an array of ids. Only for classes of this file.
//   row          Minimum row in the layout (0 = top). Pure presentation: without it,
//                every class without a parent would sit on one endless line.
//   members      Main public members only, the headers remain the full reference.
//
// tools/check_architecture.py compares this file with src/ in the CI. It reads the text,
// so id, namespace and extends must stay on the same line, in this order.
const DIAGRAM_DATA = (() => {
    const fn = (returnType, name) => ({ vis: "+", returnType, name });
    const field = fn;
    const values = (...names) => names.map((name) => ({ name }));

    return {
        title: "Foxvoid Engine Architecture",

        namespaces: {
            "core": { theme: "blue" },
            "input": { theme: "teal" },
            "network": { theme: "teal" },
            "audio": { theme: "rose" },
            "math": { theme: "green" },
            "physics": { theme: "amber" },
            "scene": { theme: "violet" },
            "graphics": { theme: "green" },
            "ui": { theme: "rose" },
            "scripting": { theme: "amber" },
            "editor": { theme: "blue" }
        },

        classes: [
            // =================================================================
            // core
            // =================================================================
            {
                id: "Engine", namespace: "core", row: 0, kind: "concrete", stereotype: "singleton",
                description: "Owns the window, the main loop and the active Scene. Also owns the Editor, except in standalone builds.",
                members: [
                    fn("void", "Run()"),
                    fn("void", "MainLoopStep()"),
                    fn("Engine*", "Get()"),
                    fn("Scene&", "GetActiveScene()"),
                    fn("void", "LoadScene(path)"),
                    fn("void", "SetPlaying(playing)")
                ]
            },
            {
                id: "GameStateManager", namespace: "core", row: 1, kind: "concrete", stereotype: "static",
                description: "Global typed variables, stored in globals.json. Exposed to Python as Globals.",
                members: [
                    fn("void", "Load(path)"),
                    fn("void", "Save(path)"),
                    fn("void", "SetInt(key, value)"),
                    fn("int", "GetInt(key, default)")
                ]
            },
            {
                id: "AssetManager", namespace: "core/assets", row: 0, kind: "concrete", stereotype: "static",
                description: "Cache of loaded textures and fonts, indexed by path.",
                members: [
                    fn("Texture2D", "GetTexture(path)"),
                    fn("Font", "GetFont(path)"),
                    fn("void", "Clear()")
                ]
            },
            {
                id: "AssetRegistry", namespace: "core/assets", row: 1, kind: "concrete", stereotype: "static",
                description: "Maps UUIDs (.meta files) to paths, and reads files from disk or from data.pak.",
                members: [
                    fn("void", "Initialize(directory)"),
                    fn("void", "MountVFS(directory)"),
                    fn("path", "GetPathForUUID(uuid)"),
                    fn("UUID", "GetUUIDForPath(path)"),
                    fn("bool", "IsPacked()"),
                    fn("bytes", "GetFileData(path)")
                ]
            },
            {
                id: "PakWriter", namespace: "core/assets", row: 2, kind: "concrete", stereotype: "static",
                description: "Writes data.pak. Shared by the editor export and the command line packer.",
                members: [
                    fn("Result", "Write(root, pakPath, resolver)"),
                    fn("uint64_t", "ReadMetaUUID(assetPath)")
                ]
            },
            {
                id: "PakEntry", namespace: "core/assets", row: 3, kind: "concrete", stereotype: "struct",
                description: "One entry of the data.pak table of contents. Its size is fixed at 280 bytes.",
                members: [
                    field("uint64_t", "uuid"),
                    field("uint64_t", "offset"),
                    field("uint64_t", "size"),
                    field("char[256]", "path")
                ]
            },
            {
                id: "EventBus", namespace: "core/events", row: 0, kind: "concrete", stereotype: "static",
                description: "Publish / subscribe by event name, with JSON payloads. Cleared with the Scene.",
                members: [
                    fn("uint64_t", "Subscribe(event, callback)"),
                    fn("void", "Unsubscribe(event, id)"),
                    fn("void", "Publish(event, payload)")
                ]
            },
            {
                id: "ProjectSettings", namespace: "core/utils", row: 0, kind: "concrete", stereotype: "static",
                description: "Reads and writes project.json, and creates new projects.",
                members: [
                    fn("bool", "Load(path)"),
                    fn("bool", "Save()"),
                    fn("bool", "CreateNewProject(root, name)"),
                    fn("path", "GetProjectRoot()"),
                    fn("path", "GetAssetsPath()")
                ]
            },
            {
                id: "MainThreadDispatcher", namespace: "core/utils", row: 1, kind: "concrete", stereotype: "static",
                description: "Queue of callbacks sent by other threads and run at the start of Engine::Update.",
                members: [
                    fn("void", "RunOnMainThread(callback)"),
                    fn("void", "Update()")
                ]
            },
            {
                id: "UUID", namespace: "core/utils", row: 2, kind: "concrete",
                description: "64-bit identifier of an asset. The value 0 means no asset."
            },

            // =================================================================
            // input, network, audio, math
            // =================================================================
            {
                id: "InputManager", namespace: "input", row: 0, kind: "concrete", stereotype: "static",
                description: "Named actions bound to keys, mouse buttons and touches. Stored in inputs.json.",
                members: [
                    fn("void", "BindKey(action, key)"),
                    fn("bool", "IsActionDown(action)"),
                    fn("bool", "IsActionPressed(action)"),
                    fn("void", "Load(path)"),
                    fn("void", "Save(path)")
                ]
            },
            {
                id: "Mouse", namespace: "input", row: 1, kind: "concrete", stereotype: "static",
                description: "Mouse position in game resolution, whatever the size of the window or editor panel.",
                members: [
                    fn("Vector2", "GetPosition()"),
                    fn("void", "SetVirtualPosition(position)")
                ]
            },
            {
                id: "HttpClient", namespace: "network", row: 0, kind: "concrete", stereotype: "static",
                description: "Asynchronous HTTP: a thread on desktop, emscripten_fetch on the Web.",
                members: [
                    fn("void", "Get(url, headers, onSuccess, onError)"),
                    fn("void", "Post(url, headers, body, ...)")
                ]
            },
            {
                id: "HttpResponse", namespace: "network", row: 1, kind: "concrete", stereotype: "struct",
                members: [field("int", "statusCode"), field("string", "body")]
            },
            {
                id: "AudioSource", namespace: "audio", row: 1, kind: "concrete", stereotype: "component", extends: "Component",
                description: "Plays named sound effects and one streamed music.",
                members: [
                    field("bool", "playOnStart"),
                    fn("void", "LoadSFX(name, asset)"),
                    fn("void", "PlaySFX(name)"),
                    fn("void", "LoadMusic(asset)"),
                    fn("void", "PlayMusic()")
                ]
            },
            {
                id: "Transform2d", namespace: "math", row: 1, kind: "concrete", stereotype: "component", extends: "Component",
                description: "Local position, rotation, scale and z-index. Global values go through the parents.",
                members: [
                    field("Vector2", "position"),
                    field("float", "rotation"),
                    field("Vector2", "scale"),
                    field("int", "zIndex"),
                    fn("Vector2", "GetGlobalPosition()"),
                    fn("int", "GetGlobalZIndex()")
                ]
            },

            // =================================================================
            // physics
            // =================================================================
            {
                id: "PhysicsEngine", namespace: "physics", row: 0, kind: "concrete", stereotype: "static",
                description: "Custom SAT solver, called by Scene::Update. Exposed to Python as Physics.",
                members: [
                    field("Vector2", "GlobalGravity"),
                    fn("void", "Update(scene, deltaTime)"),
                    fn("RaycastHit", "Raycast(scene, origin, ...)"),
                    fn("void", "RenderDebug(scene)")
                ]
            },
            {
                id: "RigidBody2d", namespace: "physics", row: 1, kind: "concrete", stereotype: "component", extends: "Component",
                description: "Makes an object move under gravity and collisions.",
                members: [
                    field("Vector2", "velocity"),
                    field("float", "mass"),
                    field("float", "gravityScale"),
                    field("bool", "isKinematic"),
                    field("bool", "isGrounded")
                ]
            },
            {
                id: "SpatialHashGrid", namespace: "physics", row: 2, kind: "concrete",
                description: "Broad phase: only objects in nearby cells are tested against each other.",
                members: [
                    fn("void", "Insert(object, data)"),
                    fn("vector<GameObject*>", "GetNearby(data)")
                ]
            },
            {
                id: "PairHash", namespace: "physics", row: 3, kind: "concrete", stereotype: "struct",
                description: "Hash of the cell coordinates used by SpatialHashGrid."
            },
            {
                id: "RectCollider", namespace: "physics/colliders", row: 1, kind: "concrete", stereotype: "component", extends: "Component",
                members: [field("Vector2", "size"), field("Vector2", "offset"), field("bool", "isTrigger")]
            },
            {
                id: "ColliderData", namespace: "physics/colliders", row: 1, kind: "concrete", stereotype: "struct",
                description: "Any collider converted to world space, as used by the solver.",
                members: [
                    field("ColliderShape", "shapeType"),
                    field("vector<Vector2>", "vertices"),
                    field("Vector2", "center"),
                    field("float", "radius")
                ]
            },
            {
                id: "CircleCollider", namespace: "physics/colliders", row: 2, kind: "concrete", stereotype: "component", extends: "Component",
                members: [field("float", "radius"), field("Vector2", "offset"), field("bool", "isTrigger")]
            },
            {
                id: "ColliderShape", namespace: "physics/colliders", row: 2, kind: "concrete", stereotype: "enum",
                members: values("Polygon", "Circle", "Capsule")
            },
            {
                id: "CapsuleCollider", namespace: "physics/colliders", row: 3, kind: "concrete", stereotype: "component", extends: "Component",
                members: [field("float", "radius"), field("float", "height"), field("Vector2", "offset"), field("bool", "isTrigger")]
            },
            {
                id: "Collision2D", namespace: "physics/colliders", row: 3, kind: "concrete", stereotype: "struct",
                description: "Argument of Component::OnCollision.",
                members: [field("GameObject*", "other"), field("Vector2", "normal")]
            },
            {
                id: "PolygonCollider", namespace: "physics/colliders", row: 4, kind: "concrete", stereotype: "component", extends: "Component",
                description: "Convex polygon, vertices in clockwise order.",
                members: [field("vector<Vector2>", "localVertices"), field("Vector2", "offset"), field("bool", "isTrigger")]
            },
            {
                id: "RaycastHit", namespace: "physics/colliders", row: 4, kind: "concrete", stereotype: "struct",
                members: [
                    field("bool", "hit"),
                    field("GameObject*", "collider"),
                    field("Vector2", "point"),
                    field("Vector2", "normal"),
                    field("float", "distance")
                ]
            },

            // =================================================================
            // scene
            // =================================================================
            {
                id: "Scene", namespace: "scene", row: 0, kind: "concrete",
                description: "Owns every GameObject. Updates, sorts, renders and serializes them, and instantiates prefabs.",
                members: [
                    fn("GameObject*", "CreateGameObject(name)"),
                    fn("GameObject*", "Instantiate(prefabPath)"),
                    fn("void", "Update(deltaTime)"),
                    fn("void", "Flush()"),
                    fn("void", "Render()"),
                    fn("void", "RenderHUD()"),
                    fn("void", "LoadFromFile(path)")
                ]
            },
            {
                id: "Component", namespace: "scene", row: 0, kind: "base", stereotype: "base class",
                description: "Base of everything attached to a GameObject. OnInspector only exists in the editor build.",
                members: [
                    field("GameObject*", "owner"),
                    fn("void", "Start()"),
                    fn("void", "Update(deltaTime)"),
                    fn("void", "Render()"),
                    fn("void", "RenderHUD()"),
                    fn("void", "OnCollision(collision)"),
                    fn("json", "Serialize()"),
                    fn("void", "Deserialize(json)")
                ]
            },
            {
                id: "GameObject", namespace: "scene", row: 0, kind: "concrete",
                description: "Named and tagged node of the hierarchy. Owns its components and forwards events to them.",
                members: [
                    field("string", "name"),
                    field("string", "tag"),
                    field("bool", "isActive"),
                    fn("T*", "AddComponent<T>(args)"),
                    fn("T*", "GetComponent<T>()"),
                    fn("void", "SetParent(newParent)"),
                    fn("void", "Destroy()")
                ]
            },
            {
                id: "PersistentComponent", namespace: "scene", row: 1, kind: "concrete", stereotype: "component", extends: "Component",
                description: "Marker: the object survives a scene change."
            },
            {
                id: "ComponentRegistry", namespace: "scene", row: 2, kind: "concrete", stereotype: "static",
                description: "Factories by type name, for deserialization, the editor menu and Python. Filled by EngineSetup::RegisterNativeComponents().",
                members: [
                    fn("void", "Register<T>(typeName, adder)"),
                    fn("void", "RegisterCPP<T>(typeName, category)"),
                    fn("vector<string>", "GetFlatRegisteredTypes()")
                ]
            },

            // =================================================================
            // graphics
            // =================================================================
            {
                id: "Camera2d", namespace: "graphics", row: 1, kind: "concrete", stereotype: "component", extends: "Component",
                description: "Smooth follow, world bounds and screen shake.",
                members: [
                    field("float", "zoom"),
                    field("bool", "isMain"),
                    field("Color", "backgroundColor"),
                    field("float", "lerpFactor"),
                    fn("void", "Shake(intensity, duration)")
                ]
            },
            {
                id: "Camera2dAnchor", namespace: "graphics", row: 2, kind: "concrete", stereotype: "enum",
                members: values("TopLeft", "Center")
            },
            {
                id: "Graphics", namespace: "graphics", row: 3, kind: "concrete", stereotype: "static",
                description: "Loads textures with the filter that matches the pixel art setting.",
                members: [field("bool", "pixelArtMode"), fn("Texture2D", "LoadTextureFiltered(path)")]
            },
            {
                id: "SpriteRenderer", namespace: "graphics/renderers", row: 1, kind: "concrete", stereotype: "component", extends: "Component",
                description: "Draws one texture at the Transform2d.",
                members: [
                    fn("void", "SetTexture(asset)"),
                    fn("void", "SetTint(r, g, b, a)"),
                    fn("void", "SetOpacity(alpha)"),
                    fn("void", "SetVisible(visible)")
                ]
            },
            {
                id: "SpriteSheetRenderer", namespace: "graphics/renderers", row: 2, kind: "concrete", stereotype: "component", extends: "Component",
                description: "Draws one frame of a grid. Driven by Animation2d or Animator2d.",
                members: [
                    field("bool", "flipX"),
                    field("bool", "isHUD"),
                    fn("void", "SetFrame(index)"),
                    fn("int", "GetFrameCount()")
                ]
            },
            {
                id: "ShapeRenderer", namespace: "graphics/renderers", row: 3, kind: "concrete", stereotype: "component", extends: "Component",
                description: "Rectangle with optional rounded corners, in the world or in the HUD.",
                members: [
                    field("float", "width"),
                    field("float", "height"),
                    field("Color", "color"),
                    field("float", "roundness"),
                    field("bool", "isHUD")
                ]
            },
            {
                id: "TileMap", namespace: "graphics/renderers", row: 4, kind: "concrete", stereotype: "component", extends: "Component",
                description: "Tile layers and tilesets. Solid layers give collision rectangles to the physics.",
                members: [
                    field("Vector2", "tileSize"),
                    fn("void", "AddTileset(asset)"),
                    fn("void", "SetTile(layer, x, y, tileID)"),
                    fn("void", "FloodFill(layer, x, y, tileID)"),
                    fn("vector<Rectangle>", "GetCollisionRects()")
                ]
            },
            {
                id: "TileLayer", namespace: "graphics/renderers", row: 5, kind: "concrete", stereotype: "struct",
                members: [
                    field("string", "name"),
                    field("vector<int>", "data"),
                    field("bool", "isVisible"),
                    field("bool", "isSolid")
                ]
            },
            {
                id: "Tileset", namespace: "graphics/renderers", row: 6, kind: "concrete", stereotype: "struct",
                members: [
                    field("UUID", "uuid"),
                    field("Texture2D", "texture"),
                    field("int", "firstTileID"),
                    field("int", "tileCount")
                ]
            },
            {
                id: "Animation2d", namespace: "graphics/animation", row: 1, kind: "concrete", stereotype: "component", extends: "Component",
                description: "Plays a single list of frames on a SpriteSheetRenderer."
            },
            {
                id: "Animator2d", namespace: "graphics/animation", row: 2, kind: "concrete", stereotype: "component", extends: "Component",
                description: "Plays named animations and sends their frame events to the GameObject.",
                members: [
                    fn("void", "AddAnimation(name, frames, ...)"),
                    fn("void", "Play(name)"),
                    fn("void", "Pause()"),
                    fn("void", "Stop()"),
                    fn("bool", "IsFinished()")
                ]
            },
            {
                id: "AnimationData", namespace: "graphics/animation", row: 3, kind: "concrete", stereotype: "struct",
                members: [
                    field("vector<int>", "frames"),
                    field("float", "frameDuration"),
                    field("LoopMode", "loopMode"),
                    field("map", "events")
                ]
            },
            {
                id: "LoopMode", namespace: "graphics/animation", row: 4, kind: "concrete", stereotype: "enum",
                members: values("Once", "Loop", "PingPong")
            },
            {
                id: "PlayState", namespace: "graphics/animation", row: 5, kind: "concrete", stereotype: "enum",
                members: values("Playing", "Paused", "Stopped")
            },
            {
                id: "ParticleSystem2d", namespace: "graphics/particles", row: 1, kind: "concrete", stereotype: "component", extends: "Component",
                description: "Continuous emission or bursts, from a fixed pool of particles.",
                members: [
                    field("bool", "isEmitting"),
                    field("float", "emissionRate"),
                    field("float", "gravity"),
                    fn("void", "EmitBurst(count)")
                ]
            },
            {
                id: "Particle", namespace: "graphics/particles", row: 2, kind: "concrete", stereotype: "struct",
                members: [
                    field("Vector2", "position"),
                    field("Vector2", "velocity"),
                    field("float", "life"),
                    field("bool", "active")
                ]
            },

            // =================================================================
            // ui
            // =================================================================
            {
                id: "RectTransform", namespace: "ui/core", row: 1, kind: "concrete", stereotype: "component", extends: "Component",
                description: "Position of a HUD element, relative to an anchor of the screen or of its parent.",
                members: [
                    field("Vector2", "size"),
                    field("Vector2", "position"),
                    field("Vector2", "anchor"),
                    field("Vector2", "pivot"),
                    fn("Rectangle", "GetScreenRect()")
                ]
            },
            {
                id: "TextRenderer", namespace: "ui/core", row: 2, kind: "concrete", stereotype: "component", extends: "Component",
                members: [
                    field("string", "text"),
                    field("float", "fontSize"),
                    field("Color", "color"),
                    field("bool", "isHUD"),
                    fn("void", "SetFontPath(asset)")
                ]
            },
            {
                id: "ImageRenderer", namespace: "ui/core", row: 3, kind: "concrete", stereotype: "component", extends: "Component",
                members: [field("Color", "color"), field("bool", "isHUD"), fn("void", "SetTexture(asset)")]
            },
            {
                id: "Mask", namespace: "ui/core", row: 4, kind: "concrete", stereotype: "component", extends: "Component",
                description: "Clips the HUD children to its rectangle.",
                members: [field("bool", "isActive")]
            },
            {
                id: "VBoxContainer", namespace: "ui/containers", row: 1, kind: "concrete", stereotype: "component", extends: "Component",
                description: "Stacks its children vertically.",
                members: [field("float", "spacing"), field("float", "horizontalAlignment"), fn("void", "RebuildLayout()")]
            },
            {
                id: "HBoxContainer", namespace: "ui/containers", row: 2, kind: "concrete", stereotype: "component", extends: "Component",
                description: "Lines up its children horizontally.",
                members: [field("float", "spacing"), field("float", "verticalAlignment"), fn("void", "RebuildLayout()")]
            },
            {
                id: "Button", namespace: "ui/controls", row: 1, kind: "concrete", stereotype: "component", extends: "Component",
                description: "Clickable area, in the HUD or in the world. A click calls OnGUIClick on the GameObject.",
                members: [
                    field("bool", "isHUD"),
                    field("ButtonTransition", "transition"),
                    fn("bool", "IsClicked()"),
                    fn("ButtonState", "GetState()")
                ]
            },
            {
                id: "Checkbox", namespace: "ui/controls", row: 2, kind: "concrete", stereotype: "component", extends: "Component",
                members: [field("bool", "isOn"), field("bool", "useSprite")]
            },
            {
                id: "Slider", namespace: "ui/controls", row: 3, kind: "concrete", stereotype: "component", extends: "Component",
                members: [field("float", "value"), field("float", "minValue"), field("float", "maxValue")]
            },
            {
                id: "TextInput", namespace: "ui/controls", row: 4, kind: "concrete", stereotype: "component", extends: "Component",
                members: [field("string", "text"), field("int", "maxLength"), fn("bool", "IsFocused()")]
            },
            {
                id: "ButtonState", namespace: "ui/controls", row: 5, kind: "concrete", stereotype: "enum",
                members: values("Normal", "Hovered", "Pressed")
            },
            {
                id: "ButtonTransition", namespace: "ui/controls", row: 6, kind: "concrete", stereotype: "enum",
                members: values("None", "ColorTint", "SpriteSwap")
            },

            // =================================================================
            // scripting
            // =================================================================
            {
                id: "ScriptEngine", namespace: "scripting", row: 0, kind: "concrete", stereotype: "static",
                description: "Starts and stops the embedded Python interpreter, and counts script errors.",
                members: [
                    fn("void", "Initialize()"),
                    fn("void", "Shutdown()"),
                    fn("void", "AddScriptPath(path)"),
                    fn("void", "ReportError(message, e)")
                ]
            },
            {
                id: "ScriptComponent", namespace: "scripting", row: 1, kind: "concrete", stereotype: "component", extends: "Component",
                description: "Attaches a Python class to a GameObject, forwards engine events to it and hot-reloads it.",
                members: [
                    fn("void", "LoadScript(uuid, className)"),
                    fn("py::object", "GetInstance()"),
                    fn("void", "Update(deltaTime)"),
                    fn("void", "OnCollision(collision)")
                ]
            },
            {
                id: "ScriptableObject", namespace: "scripting", row: 2, kind: "base", stereotype: "base class",
                description: "Data asset defined in Python, edited in the Inspector and saved as JSON.",
                members: [
                    field("string", "assetId"),
                    field("string", "name"),
                    fn("json", "Serialize()"),
                    fn("void", "Deserialize(json)")
                ]
            },
            {
                id: "PyScriptableObject", namespace: "scripting", row: 3, kind: "concrete", stereotype: "pybind11 alias", extends: "ScriptableObject",
                description: "Lets Python classes inherit from ScriptableObject."
            },
            {
                id: "DataManager", namespace: "scripting", row: 4, kind: "concrete", stereotype: "static",
                description: "Loads, saves and caches ScriptableObject assets.",
                members: [
                    fn("py::object", "LoadAsset(path)"),
                    fn("void", "SaveAsset(asset, path)"),
                    fn("void", "ClearCache()")
                ]
            },
            {
                id: "VFSFinder", namespace: "scripting", row: 5, kind: "concrete",
                description: "Python import hook: finds the scripts inside data.pak.",
                members: [fn("py::object", "find_spec(fullname, ...)")]
            },
            {
                id: "VFSLoader", namespace: "scripting", row: 6, kind: "concrete",
                description: "Runs the source code found by VFSFinder.",
                members: [fn("py::object", "create_module(spec)"), fn("void", "exec_module(module)")]
            },
            {
                id: "Debug", namespace: "scripting", row: 6, kind: "concrete", stereotype: "static",
                description: "Python logging, defined in BindCore.cpp.",
                members: [fn("void", "Log(msg)"), fn("void", "Error(msg)")]
            },

            // =================================================================
            // editor (not compiled in standalone builds)
            // =================================================================
            {
                id: "Editor", namespace: "editor", row: 0, kind: "concrete",
                description: "Owns every panel, the selection and the scene view texture. Drawn by Engine::Render.",
                members: [fn("void", "Draw(activeScene, gameTexture, ...)")]
            },
            {
                id: "EditorViewMode", namespace: "editor", row: 0, kind: "concrete", stereotype: "enum",
                members: values("None", "Scene", "Game", "Code", "Prefab")
            },
            {
                id: "MainMenuBar", namespace: "editor", row: 1, kind: "concrete",
                description: "Main menu, with the save and build popups.",
                members: [fn("void", "Draw(activeScene, ...)")]
            },
            {
                id: "EditorCamera", namespace: "editor", row: 2, kind: "concrete",
                description: "Pan and zoom camera of the scene and prefab views.",
                members: [
                    fn("void", "Update(isWindowHovered)"),
                    fn("void", "DrawGrid(slices, spacing)"),
                    fn("Camera2D", "GetCamera()")
                ]
            },
            {
                id: "EditorUI", namespace: "editor", row: 3, kind: "concrete", stereotype: "static",
                description: "ImGui widgets that record their changes in the undo history.",
                members: [
                    fn("bool", "DragFloat(label, value, ...)"),
                    fn("bool", "Checkbox(label, value, ...)"),
                    fn("bool", "ColorEdit4(label, color, ...)")
                ]
            },
            {
                id: "EditorConsole", namespace: "editor", row: 4, kind: "concrete",
                description: "Log window, limited to the last 1000 messages.",
                members: [
                    fn("void", "AddLog(level, message)"),
                    fn("void", "Clear()"),
                    fn("void", "Draw(title)")
                ]
            },
            {
                id: "ConsoleSink", namespace: "editor", row: 5, kind: "concrete",
                description: "std::streambuf that copies std::cout and std::cerr to the EditorConsole."
            },
            {
                id: "LogEntry", namespace: "editor", row: 6, kind: "concrete", stereotype: "struct",
                members: [field("LogLevel", "level"), field("string", "message")]
            },
            {
                id: "LogLevel", namespace: "editor", row: 6, kind: "concrete", stereotype: "enum",
                members: values("Info", "Warning", "Error")
            },
            {
                id: "ProjectHubPanel", namespace: "editor/panels", row: 0, kind: "concrete",
                description: "First screen: create a project, open one or pick a recent one.",
                members: [fn("bool", "Draw()")]
            },
            {
                id: "ToolbarPanel", namespace: "editor/panels", row: 0, kind: "concrete",
                description: "Play and stop. The scene is backed up before playing."
            },
            {
                id: "SceneViewPanel", namespace: "editor/panels", row: 1, kind: "concrete",
                description: "Scene editing: selection, gizmos and tile painting."
            },
            {
                id: "GameViewPanel", namespace: "editor/panels", row: 1, kind: "concrete",
                description: "Shows the game texture and updates the virtual mouse."
            },
            {
                id: "HierarchyPanel", namespace: "editor/panels", row: 2, kind: "concrete",
                description: "Tree of the GameObjects, with drag and drop."
            },
            {
                id: "InspectorPanel", namespace: "editor/panels", row: 2, kind: "concrete",
                description: "Edits the selected GameObject or ScriptableObject."
            },
            {
                id: "ProjectPanel", namespace: "editor/panels", row: 3, kind: "concrete",
                description: "File browser for the assets folder, with thumbnails."
            },
            {
                id: "ScriptType", namespace: "editor/panels", row: 3, kind: "concrete", stereotype: "enum",
                members: values("Component", "ScriptableObject")
            },
            {
                id: "PrefabEditorPanel", namespace: "editor/panels", row: 4, kind: "concrete",
                description: "Edits a prefab in its own Scene.",
                members: [
                    fn("void", "OpenPrefab(path)"),
                    fn("Scene&", "GetPrefabScene()")
                ]
            },
            {
                id: "CodeEditorPanel", namespace: "editor/panels", row: 4, kind: "concrete",
                description: "Built-in script editor.",
                members: [fn("void", "OpenFile(path, ...)"), fn("void", "SaveFile()")]
            },
            {
                id: "TilePalettePanel", namespace: "editor/panels", row: 5, kind: "concrete",
                description: "Tile, layer and tool selection for the active TileMap."
            },
            {
                id: "TileTool", namespace: "editor/panels", row: 5, kind: "concrete", stereotype: "enum",
                members: values("Brush", "Eraser", "Bucket", "Eyedropper", "Rectangle", "Stamp")
            },
            {
                id: "InputSettingsPanel", namespace: "editor/panels", row: 6, kind: "concrete",
                description: "Edits the InputManager bindings."
            },
            {
                id: "GameStatePanel", namespace: "editor/panels", row: 6, kind: "concrete",
                description: "Edits the GameStateManager variables."
            },
            {
                id: "PerformancePanel", namespace: "editor/panels", row: 7, kind: "concrete",
                description: "FPS and frame time graphs."
            },
            {
                id: "ICommand", namespace: "editor/commands", row: 0, kind: "interface", stereotype: "interface",
                description: "One undoable action.",
                members: [fn("void", "Execute()"), fn("void", "Undo()")]
            },
            {
                id: "CommandHistory", namespace: "editor/commands", row: 0, kind: "concrete", stereotype: "static",
                description: "Undo and redo stacks, limited to 50 commands. Cleared with the Scene.",
                members: [
                    fn("void", "AddCommand(command)"),
                    fn("void", "Undo()"),
                    fn("void", "Redo()"),
                    fn("void", "Clear()")
                ]
            },
            {
                id: "CreateObjectCommand", namespace: "editor/commands", row: 1, kind: "concrete", extends: "ICommand",
                description: "Creates a GameObject."
            },
            {
                id: "DeleteObjectCommand", namespace: "editor/commands", row: 1, kind: "concrete", extends: "ICommand",
                description: "Deletes a GameObject, and keeps it in memory for undo."
            },
            {
                id: "ChangeNameCommand", namespace: "editor/commands", row: 2, kind: "concrete", extends: "ICommand",
                description: "Renames a GameObject."
            },
            {
                id: "ChangeTagCommand", namespace: "editor/commands", row: 2, kind: "concrete", extends: "ICommand",
                description: "Changes the tag of a GameObject."
            },
            {
                id: "ModifyComponentCommand", namespace: "editor/commands", row: 3, kind: "concrete", extends: "ICommand",
                description: "Restores a component from its JSON state before or after the change."
            },
            {
                id: "TileMapPaintCommand", namespace: "editor/commands", row: 3, kind: "concrete", extends: "ICommand",
                description: "Restores the data of one TileMap layer."
            },
            {
                id: "Transform2dCommand", namespace: "editor/commands", row: 4, kind: "concrete", extends: "ICommand",
                description: "Moves, rotates or scales a GameObject."
            },
            {
                id: "Transform2dState", namespace: "editor/commands", row: 4, kind: "concrete", stereotype: "struct",
                members: [field("Vector2", "position"), field("float", "rotation"), field("Vector2", "scale")]
            },
            {
                id: "IBuilder", namespace: "editor/build", row: 0, kind: "interface", stereotype: "interface",
                description: "Export steps of one platform.",
                members: [
                    fn("bool", "Configure(buildDir, engineRoot)"),
                    fn("bool", "Compile(buildDir)"),
                    fn("bool", "CopyDependencies(buildDir, ...)")
                ]
            },
            {
                id: "Build", namespace: "editor/build", row: 0, kind: "concrete", stereotype: "static",
                description: "Runs an export in a background thread, with its progress and logs.",
                members: [
                    fn("void", "Start(startScene, outputDir, ...)"),
                    fn("bool", "IsBuilding()"),
                    fn("int", "GetProgress()"),
                    fn("vector<string>", "GetLogs()")
                ]
            },
            {
                id: "LinuxBuilder", namespace: "editor/build", row: 1, kind: "concrete", extends: "IBuilder",
                description: "Native build."
            },
            {
                id: "WindowsBuilder", namespace: "editor/build", row: 1, kind: "concrete", extends: "IBuilder",
                description: "Cross-compilation with MinGW."
            },
            {
                id: "WebBuilder", namespace: "editor/build", row: 2, kind: "concrete", extends: "IBuilder",
                description: "WebAssembly with Emscripten."
            },
            {
                id: "AndroidBuilder", namespace: "editor/build", row: 2, kind: "concrete", extends: "IBuilder",
                description: "Shared library for the Android project template."
            },
            {
                id: "TargetOS", namespace: "editor/build", row: 3, kind: "concrete", stereotype: "enum",
                members: values("Linux", "Windows", "Android", "Web")
            },
            {
                id: "ScreenOrientation", namespace: "editor/build", row: 3, kind: "concrete", stereotype: "enum",
                members: values("Landscape", "Portrait")
            }
        ],

        notes: [
            {
                id: "note-assets", title: "Packed games",
                body: "PakWriter puts the project in data.pak. At runtime, AssetRegistry reads the files from it and VFSFinder imports the Python scripts from it.",
                targets: ["AssetRegistry", "PakWriter"]
            },
            {
                id: "note-frame", title: "One frame",
                body: "Engine runs the main thread callbacks, updates the Scene if the game is playing (physics included), then renders the world, the HUD and finally the editor.",
                targets: ["Scene"]
            },
            {
                id: "note-python", title: "Gameplay in Python",
                body: "Games never add C++ classes. The bindings in src/scripting/bindings expose the engine as the foxvoid module, and ScriptComponent connects a script to its GameObject.",
                targets: ["ScriptComponent", "ScriptEngine"]
            }
        ]
    };
})();
