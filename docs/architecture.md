# Architecture

An interactive map of the C++ classes of the engine and the editor, grouped by source folder.

[Open the diagram](architecture/viewer.html){ .md-button .md-button--primary target=_blank }

* **Drag** to pan, **scroll** to zoom and press **/** to search.
* **Click** a card to see its description, all its public members, its parents and its children.
* Use the left panel to show only some folders, or one inheritance tree.
* Arrows show inheritance only.

The diagram is generated from the headers in `src/`. To see it locally, run
`python3 tools/generate_architecture.py` first, then `mkdocs serve`.