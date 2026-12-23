#!/usr/bin/env python3
"""Checks that docs/architecture/diagram-data.js matches the C++ classes in src/.

Every top-level class, struct and enum of a header must be in the diagram, with the
right folder and the right parents. Types defined in a .cpp file are optional.
Members and descriptions are not checked.
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"
DATA_FILE = ROOT / "docs" / "architecture" / "diagram-data.js"

# Contains Python code inside a C++ string
IGNORED_FILES = {"PythonStubs.hpp"}

# Top-level definitions only: nested types are indented, forward declarations have no "{"
TYPE_PATTERN = re.compile(
    r"^(?:enum\s+class|enum|class|struct)\s+(?:\[\[.*?\]\]\s*)?(\w+)\s*(?:final\s*)?(?::([^;{]*))?\{",
    re.MULTILINE,
)
COMMENT_PATTERN = re.compile(r"//[^\n]*|/\*.*?\*/", re.DOTALL)
ENTRY_PATTERN = re.compile(r'\bid: "(\w+)", namespace: "([^"]+)"([^\n]*)')
EXTENDS_PATTERN = re.compile(r'\bextends: (\[[^\]]*\]|"[^"]*")')


def parse_parents(clause):
    """Returns the engine classes of an inheritance clause (std:: and library bases are skipped)."""
    parents = re.findall(r"\b(?:public|protected|private)\s+([\w:]+)", clause or "")
    return {parent for parent in parents if "::" not in parent}


def read_source():
    """Returns {name: (folder, parents, is_header)}."""
    types = {}
    for path in sorted(SRC.rglob("*.[ch]pp")):
        if path.name in IGNORED_FILES:
            continue
        text = COMMENT_PATTERN.sub("", path.read_text(encoding="utf-8"))
        folder = path.parent.relative_to(SRC).as_posix()
        for name, clause in TYPE_PATTERN.findall(text):
            is_header = path.suffix == ".hpp"
            if is_header or name not in types:
                types[name] = (folder, parse_parents(clause), is_header)
    return types


def read_diagram(errors):
    """Returns {name: (folder, parents)}."""
    classes = {}
    for name, folder, rest in ENTRY_PATTERN.findall(DATA_FILE.read_text(encoding="utf-8")):
        if name in classes:
            errors.append(f"{name}: declared twice in the diagram")
        extends = EXTENDS_PATTERN.search(rest)
        parents = set(re.findall(r'"(\w+)"', extends[1])) if extends else set()
        classes[name] = (folder, parents)
    return classes


def describe(parents):
    return ", ".join(sorted(parents)) or "no parent"


def main():
    errors = []
    source = read_source()
    diagram = read_diagram(errors)

    if not source or not diagram:
        print("[Architecture] Nothing to compare: check the paths and the format of diagram-data.js")
        return 1

    for name, (folder, _, is_header) in source.items():
        if is_header and name not in diagram:
            errors.append(f"{name}: missing from the diagram (src/{folder})")

    for name, (folder, parents) in diagram.items():
        if name not in source:
            errors.append(f"{name}: no longer exists in src/")
            continue
        real_folder, real_parents, is_header = source[name]
        if parents != real_parents:
            errors.append(f"{name}: extends {describe(real_parents)}, the diagram says {describe(parents)}")
        if is_header and folder != real_folder:
            errors.append(f"{name}: is in src/{real_folder}, the diagram says {folder}")

    for error in sorted(errors):
        print(f"[Architecture] {error}")
    if errors:
        print(f"[Architecture] {len(errors)} error(s): update {DATA_FILE.relative_to(ROOT)}")
        return 1

    print(f"[Architecture] OK, {len(diagram)} classes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
