"""
Compares the real foxvoid module with its stubs (foxvoid/__init__.pyi).

Checked: classes, functions, methods, attributes, base classes, enum values, read-only
attributes, and the name, order and optionality of the parameters.
Not checked: types, which pybind11 and the stubs do not write the same way.
"""
import ast
import re

import foxvoid
from foxvoid import Component

# Written by the engine when it loads the project, from the copy embedded in the executable
STUB_PATH = "assets/scripts/foxvoid/__init__.pyi"

# Used by the engine to import scripts from data.pak
INTERNAL_CLASSES = {"VFSLoader", "VFSFinder"}

# Read by the inspector on the user's classes: they do not exist in the module
STUB_ONLY_MEMBERS = {
    "Component": {
        "__categories__", "__tooltips__", "__ranges__", "__multiline__",
        "__readonly__", "__actions__", "__require_components__",
    },
}

# Added by Python or pybind11 to every module and class
GENERATED_NAMES = {
    "__doc__", "__file__", "__loader__", "__module__", "__name__", "__package__", "__spec__",
    "_pybind11_conduit_v1_",
}


class CheckStubs(Component):
    """
    Raises an exception if the stubs and the bindings differ, which fails the run.
    Must stay the first class of the file: the engine loads that one.
    """

    def __init__(self):
        super().__init__()

    def start(self):
        with open(STUB_PATH, encoding="utf-8") as file:
            stub = read_stub_body(ast.parse(file.read()).body, "module")
        real = read_real_members(foxvoid, "foxvoid")

        problems = compare_members(real, stub, "")
        for problem in problems:
            print(f"[StubCheck] {problem}", flush=True)
        if problems:
            raise RuntimeError(f"{len(problems)} difference(s) between the bindings and foxvoid/__init__.pyi")

        print(f"[StubCheck] OK ({len(real)} classes and functions)", flush=True)


class Function:
    """Each signature is a tuple of (parameter name, is optional)."""

    def __init__(self, signatures):
        self.signatures = sorted(signatures)


class Attribute:
    def __init__(self, read_only=False):
        self.read_only = read_only


class Class:
    def __init__(self, bases=(), members=None):
        self.bases = sorted(bases)
        self.members = members if members is not None else {}


class Enumeration:
    def __init__(self, values):
        self.values = values


# --- Shared by both sides ---

def read_parameters(arguments: ast.arguments) -> tuple:
    positional = arguments.posonlyargs + arguments.args
    first_optional = len(positional) - len(arguments.defaults)

    parameters = [(arg.arg, index >= first_optional) for index, arg in enumerate(positional)]
    if arguments.vararg:
        parameters.append(("*args", True))
    for arg, default in zip(arguments.kwonlyargs, arguments.kw_defaults):
        parameters.append((f"{arg.arg} (keyword only)", default is not None))
    if arguments.kwarg:
        parameters.append(("**kwargs", True))
    return tuple(parameters)


# --- Stubs ---

def read_stub_function(definitions: list) -> object:
    decorators = [ast.unparse(d) for definition in definitions for d in definition.decorator_list]
    if "property" in decorators:
        return Attribute(read_only=not any(d.endswith(".setter") for d in decorators))
    return Function([read_parameters(definition.args) for definition in definitions])


def read_stub_body(body: list, where: str) -> dict:
    members = {}
    functions = {}

    for node in body:
        if isinstance(node, ast.FunctionDef):
            functions.setdefault(node.name, []).append(node)
        elif isinstance(node, ast.ClassDef):
            if node.name in members:
                raise ValueError(f"{where}: class {node.name} is declared twice")
            members[node.name] = read_stub_class(node)
        elif isinstance(node, ast.AnnAssign) and isinstance(node.target, ast.Name):
            members[node.target.id] = Attribute()
        elif isinstance(node, ast.Assign) and ast.unparse(node.value).startswith("TypeVar("):
            pass  # Only useful to type checkers
        elif isinstance(node, (ast.Import, ast.ImportFrom, ast.Expr, ast.Pass)):
            pass  # Imports, docstrings and "..."
        else:
            raise ValueError(f"{where}, line {node.lineno}: unsupported statement: {ast.unparse(node)}")

    for name, definitions in functions.items():
        members[name] = read_stub_function(definitions)
    return members


def read_stub_class(node: ast.ClassDef) -> object:
    bases = [ast.unparse(base) for base in node.bases]
    if "Enum" in bases:
        return Enumeration({
            item.targets[0].id: ast.literal_eval(item.value)
            for item in node.body if isinstance(item, ast.Assign)
        })
    return Class(bases, read_stub_body(node.body, node.name))


# --- Real module ---

def read_real_function(function, name: str, where: str) -> Function:
    """Reads the signatures that pybind11 writes in the docstring."""
    lines = (function.__doc__ or "").splitlines()

    # One signature on the first line, or a numbered list when the function is overloaded
    if len(lines) > 1 and lines[1] == "Overloaded function.":
        found = [re.sub(r"^\d+\. ", "", line) for line in lines
                 if re.match(rf"\d+\. {re.escape(name)}\(", line)]
    else:
        found = lines[:1]

    signatures = []
    for signature in found:
        try:
            signatures.append(read_parameters(ast.parse(f"def {signature}: ...").body[0].args))
        except SyntaxError:
            raise ValueError(f"{where}: unreadable pybind11 signature: {signature}") from None

    if not signatures:
        raise ValueError(f"{where}: no pybind11 signature in its docstring")
    return Function(signatures)


def read_real_members(owner, where: str) -> dict:
    members = {}
    for name, value in vars(owner).items():
        path = f"{where}.{name}"

        if name in GENERATED_NAMES or (owner is foxvoid and name in INTERNAL_CLASSES):
            continue
        # Default __init__ of the classes that Python cannot create
        if name == "__init__" and type(value).__name__ == "wrapper_descriptor":
            continue
        # Copies made by export_values(), such as foxvoid.Loop for foxvoid.LoopMode.Loop
        if owner is foxvoid and name in getattr(type(value), "__members__", {}):
            continue

        if isinstance(value, type):
            members[name] = read_real_class(value, path)
        elif type(value) is type(foxvoid):
            # The stubs describe a submodule (Keys, Input) as a class
            members[name] = Class(members=read_real_members(value, path))
        elif isinstance(value, property):
            members[name] = Attribute(read_only=value.fset is None)
        elif callable(getattr(owner, name)):
            members[name] = read_real_function(getattr(owner, name), name, path)
        else:
            members[name] = Attribute()
    return members


def read_real_class(cls: type, where: str) -> object:
    if hasattr(cls, "__members__"):
        return Enumeration({name: int(value) for name, value in cls.__members__.items()})
    bases = [base.__name__ for base in cls.__bases__ if base.__name__ != "pybind11_object"]
    return Class(bases, read_real_members(cls, where))


# --- Comparison ---

def format_signatures(function: Function) -> str:
    return " or ".join(
        "(" + ", ".join(f"{name}=..." if optional and not name.startswith("*") else name
                        for name, optional in signature) + ")"
        for signature in function.signatures
    )


def compare_functions(real: Function, stub: Function, path: str) -> list:
    real_signatures, stub_signatures = real.signatures, stub.signatures

    # Python calls the operators itself, without parameter names
    name = path.rsplit(".", 1)[-1]
    if name.startswith("__") and name != "__init__":
        real_signatures = sorted([optional for _, optional in s] for s in real_signatures)
        stub_signatures = sorted([optional for _, optional in s] for s in stub_signatures)

    if real_signatures == stub_signatures:
        return []
    return [f"{path}: the binding takes {format_signatures(real)}, the stubs say {format_signatures(stub)}"]


def compare_values(real: dict, stub: dict, path: str) -> list:
    return [
        f"{path}.{name}: {real.get(name, 'missing')} in the bindings, {stub.get(name, 'missing')} in the stubs"
        for name in sorted(real.keys() | stub.keys()) if real.get(name) != stub.get(name)
    ]


def compare(real, stub, path: str) -> list:
    if type(real) is not type(stub):
        return [f"{path}: {type(real).__name__} in the bindings, {type(stub).__name__} in the stubs"]
    if isinstance(real, Function):
        return compare_functions(real, stub, path)
    if isinstance(real, Enumeration):
        return compare_values(real.values, stub.values, path)
    if isinstance(real, Attribute):
        if real.read_only == stub.read_only:
            return []
        return [f"{path}: read-only only in the {'bindings' if real.read_only else 'stubs'}"]

    problems = []
    if real.bases != stub.bases:
        problems.append(f"{path}: inherits from {real.bases} in the bindings, {stub.bases} in the stubs")
    return problems + compare_members(real.members, stub.members, path)


def compare_members(real: dict, stub: dict, path: str) -> list:
    problems = []
    stub_only = STUB_ONLY_MEMBERS.get(path, set())

    for name in sorted(real.keys() | stub.keys()):
        member_path = f"{path}.{name}" if path else name
        if name not in stub:
            problems.append(f"{member_path}: missing from the stubs")
        elif name in real:
            problems += compare(real[name], stub[name], member_path)
        elif name not in stub_only:
            problems.append(f"{member_path}: missing from the bindings")
    return problems
