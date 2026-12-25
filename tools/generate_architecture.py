#!/usr/bin/env python3
"""Generates docs/architecture/diagram-data.js from the C++ headers in src/.

Every top-level class, struct and enum of a header becomes a card of the diagram.
Its description is the comment block placed right above it, without a blank line.
Types defined in a .cpp file and nested types are left out.

This is not a C++ compiler: a declaration must start at the beginning of its line.
"""

import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"
OUTPUT = ROOT / "docs" / "architecture" / "diagram-data.js"

TITLE = "Foxvoid Engine Architecture"

# Color of each top-level folder. The order is also the order of the folders in the layout.
# A folder that is not listed here goes last, with a default color.
THEMES = {
    "core": "blue",
    "input": "teal",
    "network": "teal",
    "audio": "rose",
    "math": "green",
    "physics": "amber",
    "scene": "violet",
    "graphics": "green",
    "ui": "rose",
    "scripting": "amber",
    "editor": "blue",
}

NOTES = [
    {
        "id": "note-assets",
        "title": "Packed games",
        "body": "PakWriter puts the project in data.pak. At runtime, AssetRegistry reads the files "
                "from it and VFSFinder imports the Python scripts from it.",
        "targets": ["AssetRegistry", "PakWriter"],
    },
    {
        "id": "note-frame",
        "title": "One frame",
        "body": "Engine runs the main thread callbacks, updates the Scene if the game is playing "
                "(physics included), then renders the world, the HUD and finally the editor.",
        "targets": ["Scene"],
    },
    {
        "id": "note-python",
        "title": "Gameplay in Python",
        "body": "Games never add C++ classes. The bindings in src/scripting/bindings expose the engine "
                "as the foxvoid module, and ScriptComponent connects a script to its GameObject.",
        "targets": ["ScriptComponent", "ScriptEngine"],
    },
]

# Strings and characters are matched first, so that a "//" inside them is not a comment
TOKEN_PATTERN = re.compile(
    r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])\'|//[^\n]*|/\*.*?\*/', re.DOTALL)
DIRECTIVE_PATTERN = re.compile(r"^[ \t]*#(?:[^\n]*\\\n)*[^\n]*", re.MULTILINE)
# Forward declarations are skipped: they have a ";" before any "{"
TYPE_PATTERN = re.compile(
    r"^(enum\s+class|enum\s+struct|enum|class|struct)\s+(?:\[\[.*?\]\]\s*)?(\w+)\s*(?:final\s*)?"
    r"(?::([^;{]*))?\{",
    re.MULTILINE,
)
ACCESS_PATTERN = re.compile(r"\s*(public|protected|private)\s*:(?!:)")
SPECIFIER_PATTERN = re.compile(r"^(?:(?:static|virtual|inline|explicit|constexpr|mutable)\b\s*)+")
NAMESPACE_PATTERN = re.compile(r"\b(?:std::filesystem|std|nlohmann|fs)::")


class ParseError(Exception):
    pass


def blank(match):
    """Replaces a match with spaces, to keep every position and line number."""
    return re.sub(r"[^\n]", " ", match[0])


def clean(text):
    """Blanks comments, preprocessor directives and the content of strings."""
    text = TOKEN_PATTERN.sub(
        lambda m: blank(m) if m[0][0] == "/" else m[0][0] + " " * (len(m[0]) - 2) + m[0][0], text)
    return DIRECTIVE_PATTERN.sub(blank, text)


def find_closing_brace(text, start):
    """Returns the position of the brace that closes the one at start."""
    depth = 0
    for position in range(start, len(text)):
        if text[position] == "{":
            depth += 1
        elif text[position] == "}":
            depth -= 1
            if depth == 0:
                return position
    raise ParseError("unbalanced braces")


def split_top_level(text, separator=","):
    """Splits on a separator, except inside (), [], {} and <>."""
    parts, depth, start = [], 0, 0
    for position, char in enumerate(text):
        if char in "([{<":
            depth += 1
        elif char in ")]}>":
            depth -= 1
        elif char == separator and depth == 0:
            parts.append(text[start:position])
            start = position + 1
    parts.append(text[start:])
    return [part.strip() for part in parts if part.strip()]


def split_statements(body, access):
    """Yields (access, statement) for each declaration, with "{}" in place of inline code."""
    statement, position = "", 0
    while position < len(body):
        if not statement.strip():
            label = ACCESS_PATTERN.match(body, position)
            if label:
                access, position, statement = label[1], label.end(), ""
                continue
        char = body[position]
        if char == ";":
            yield access, " ".join(statement.split())
            statement = ""
        elif char == "{":
            position = find_closing_brace(body, position)
            statement += "{}"
            # A function body ends the declaration, unlike an initializer or a default argument
            in_parameters = statement.count("(") > statement.count(")")
            if not in_parameters and body[position + 1:].lstrip()[:1] not in (";", ",", "{"):
                yield access, " ".join(statement.split())
                statement = ""
        else:
            statement += char
        position += 1
    if statement.strip():
        raise ParseError(f'unfinished declaration "{" ".join(statement.split())[:60]}"')


def find_top_level(text, wanted):
    """Returns the position of a character outside <> and (), or -1."""
    depth = 0
    for position, char in enumerate(text):
        if char == wanted and depth == 0:
            return position
        if char in "<(":
            depth += 1
        elif char in ">)":
            depth -= 1
    return -1


def simplify_type(text):
    text = NAMESPACE_PATTERN.sub("", SPECIFIER_PATTERN.sub("", text.strip()))
    text = re.sub(r"\s*([*&]+)", r"\1", text).strip()
    # A const reference is only a way to avoid a copy
    if text.startswith("const ") and text.endswith("&"):
        text = text[6:].rstrip("&")
    return text


def parameter_name(parameter):
    declaration = split_top_level(parameter, "=")[0]
    match = re.search(r"[\s*&>](\w+)\s*(?:\[\w*\])?$", declaration)
    return match[1] if match else simplify_type(declaration)


def parse_member(statement, class_name):
    """Returns the parsed members of one declaration (several for "int a, b;")."""
    statement = re.sub(r"\[\[.*?\]\]\s*", "", statement)
    if statement.startswith("template"):
        # Skips "template<...>", which can contain nested <>
        depth = 0
        for position, char in enumerate(statement):
            depth += (char == "<") - (char == ">")
            if char == ">" and depth == 0:
                statement = statement[position + 1:].strip()
                break
    if not statement or re.match(r"(using|typedef|friend|struct|class|enum|union|static_assert)\b", statement):
        return []

    is_static = bool(re.match(r"(?:\w+\s+)*?static\b", statement))
    operator = re.search(r"\boperator\s*(\(\s*\)|[^(]+)", statement)
    start = operator.end() if operator else find_top_level(statement, "(")
    assignment = -1 if operator else find_top_level(statement, "=")

    if start != -1 and (assignment == -1 or start < assignment):
        head = statement[:start].strip()
        depth, end = 0, start
        for end in range(start, len(statement)):
            depth += (statement[end] == "(") - (statement[end] == ")")
            if depth == 0:
                break
        tail = statement[end + 1:]
        name = "operator" + operator[1].rstrip() if operator and not operator[1][0].isalpha() else None
        if operator and name is None:
            name = "operator " + operator[1].strip()
        if name:
            return_type = statement[:operator.start()]
        else:
            match = re.search(r"~?\w+$", head)
            if not match:
                raise ParseError(f'cannot read "{statement[:60]}"')
            name, return_type = match[0], head[:match.start()]
        parameters = ", ".join(parameter_name(p) for p in split_top_level(statement[start + 1:end]))
        return [{
            "is_function": True,
            "is_static": is_static,
            "is_pure": bool(re.search(r"=\s*0$", tail)),
            "is_special": name.lstrip("~") == class_name or bool(re.search(r"=\s*delete$", tail)),
            "is_override": bool(re.search(r"\boverride\b", tail)),
            "is_virtual": bool(re.match(r"virtual\b", statement)),
            "type": simplify_type(return_type),
            "name": f"{name}({parameters})",
        }]

    members, field_type = [], None
    for declarator in split_top_level(statement):
        declarator = re.sub(r"\s*(?:=.*|\{\})$", "", declarator)
        match = re.search(r"(\w+)\s*((?:\[[^\]]*\])*)$", declarator)
        if not match:
            raise ParseError(f'cannot read "{statement[:60]}"')
        if field_type is None:
            field_type = simplify_type(declarator[:match.start()])
        members.append({
            "is_function": False,
            "is_static": is_static,
            "type": field_type + match[2],
            "name": match[1],
        })
    return members


def read_description(lines, line_index):
    """Returns the comment block that ends right above a line."""
    comment = []
    for line in reversed(lines[:line_index]):
        if not line.strip().startswith("//"):
            break
        comment.insert(0, line.strip().lstrip("/").strip())
    return " ".join(part for part in comment if part)


def parse_header(path):
    """Yields one dictionary for each top-level type of a header."""
    text = path.read_text(encoding="utf-8")
    code, lines = clean(text), text.split("\n")
    for match in TYPE_PATTERN.finditer(code):
        keyword, name, clause = match.groups()
        body = code[match.end():find_closing_brace(code, match.end() - 1)]
        entry = {
            "id": name,
            "namespace": path.parent.relative_to(SRC).as_posix(),
            "source": path.relative_to(ROOT).as_posix(),
            "description": read_description(lines, code.count("\n", 0, match.start())),
            "is_struct": keyword == "struct",
            "is_enum": keyword.startswith("enum"),
            "parents": [],
            "members": [],
        }
        if entry["is_enum"]:
            entry["members"] = [("public", {"name": value.split("=")[0].strip()})
                                for value in split_top_level(body)]
        else:
            bases = [re.sub(r"\b(public|protected|private|virtual)\b", "", base).strip()
                     for base in split_top_level(clause or "")]
            # Bases with a namespace (std::streambuf) come from a library
            entry["parents"] = [base for base in bases if "::" not in base]
            default_access = "public" if entry["is_struct"] else "private"
            for access, statement in split_statements(body, default_access):
                entry["members"] += [(access, member) for member in parse_member(statement, name)]
        yield entry


def read_types(errors):
    types = {}
    for path in sorted(SRC.rglob("*.hpp")):
        try:
            for entry in parse_header(path):
                if entry["id"] in types:
                    errors.append(f'{entry["id"]}: defined in {types[entry["id"]]["source"]} and {entry["source"]}')
                types[entry["id"]] = entry
        except ParseError as error:
            errors.append(f"{path.relative_to(ROOT).as_posix()}: {error}")
    return types


def is_component(entry, types):
    return any(parent == "Component" or (parent in types and is_component(types[parent], types))
               for parent in entry["parents"])


def classify(entry, types, parent_names):
    """Returns (kind, stereotype)."""
    if entry["is_enum"]:
        return "concrete", "enum"

    members = [member for _, member in entry["members"] if not member.get("is_special")]
    functions = [member for member in members if member["is_function"]]
    pure = [function for function in functions if function["is_pure"]]

    # Its children can be out of the diagram, in a .cpp file or in Python
    is_base = entry["id"] in parent_names or any(
        member.get("is_virtual") and not member["is_override"] for _, member in entry["members"])

    if pure:
        return ("interface", "interface") if len(pure) == len(members) else ("abstract", "abstract")
    if is_component(entry, types):
        return ("base" if is_base else "concrete"), "component"
    if is_base:
        return "base", "base class"
    if functions and all(member["is_static"] for member in members):
        return "concrete", "static"
    return "concrete", "struct" if entry["is_struct"] else ""


def to_card(entry, types, parent_names):
    kind, stereotype = classify(entry, types, parent_names)
    card = {"id": entry["id"], "namespace": entry["namespace"], "source": entry["source"], "kind": kind}
    if stereotype:
        card["stereotype"] = stereotype
    if entry["parents"]:
        card["extends"] = entry["parents"]
    if entry["description"]:
        card["description"] = entry["description"]

    members = []
    for access, member in entry["members"]:
        # An override is already listed by the parent class
        if access != "public" or member.get("is_special") or member.get("is_override"):
            continue
        if entry["is_enum"]:
            members.append({"name": member["name"]})
        else:
            members.append({"vis": "+", "returnType": member["type"], "name": member["name"]})
    if members:
        card["members"] = members
    return card


def main():
    errors = []
    types = read_types(errors)
    parent_names = {parent for entry in types.values() for parent in entry["parents"]}

    if not types:
        errors.append("no class found in src/")
    for entry in types.values():
        for parent in entry["parents"]:
            if parent not in types:
                errors.append(f'{entry["id"]}: unknown parent {parent}')
    for note in NOTES:
        for target in note["targets"]:
            if target not in types:
                errors.append(f'{note["id"]}: unknown class {target}')

    if errors:
        for error in errors:
            print(f"[Architecture] {error}")
        return 1

    folders = list(THEMES)

    def layout_order(entry):
        top_folder = entry["namespace"].split("/")[0]
        rank = folders.index(top_folder) if top_folder in THEMES else len(folders)
        return rank, entry["namespace"], entry["id"]

    data = {
        "title": TITLE,
        "namespaces": {folder: {"theme": theme} for folder, theme in THEMES.items()},
        "classes": [to_card(entry, types, parent_names) for entry in sorted(types.values(), key=layout_order)],
        "notes": NOTES,
    }
    OUTPUT.write_text(
        "// Generated by tools/generate_architecture.py. Do not edit.\n"
        f"const DIAGRAM_DATA = {json.dumps(data, indent=2, ensure_ascii=False)};\n",
        encoding="utf-8",
    )
    print(f"[Architecture] {len(types)} classes written to {OUTPUT.relative_to(ROOT).as_posix()}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
    