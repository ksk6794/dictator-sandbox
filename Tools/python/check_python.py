"""The scripts of Tools/python against their pinned requirements (AQ-32).

  python Tools/python/check_python.py <out.json>

Every script is compiled (in memory: no cache written). Each runs in one of four places: the editor's Python (it imports
unreal), Blender's (bpy or mathutils), a venv of its own (VENV_SCRIPTS: the face finder's, the headset's lenses') or the
machine's. Every module a script imports, at any depth, is then one of the standard library's, a script beside it, the host's
own, or a package its place's requirements file pins; anything else is a failure. The machine's Python and each venv that
exists are asked for the versions they hold, and a version other than the pinned one is a failure; a venv not yet made (its
tool makes it the first time) is noted. Prints PYTHON OK or PYTHON FAIL with the reasons; exit 0 or 1."""

import ast
import importlib.metadata
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
# The host's own modules: the editor's and Blender's, which come with them and are pinned by their versions.
HOST = {"unreal": "editor", "bpy": "blender", "mathutils": "blender", "bmesh": "blender"}
# Scripts that run in a venv of their own, and that venv's folder under Saved/Tools and requirements file.
VENVS = {"face": ("venv_face", "requirements-face.txt"), "openvr": ("venv_openvr", "requirements-openvr.txt")}
VENV_SCRIPTS = {"head_photo_landmarks.py": "face", "lens_mask.py": "openvr"}
MACHINE = "requirements.txt"
# An import name that is not its distribution's name.
DISTRIBUTION = {"PIL": "pillow", "cv2": "opencv-contrib-python"}


def pinned(file_name):
    pins = {}
    with open(os.path.join(HERE, file_name), encoding="utf-8") as handle:
        for line in handle:
            line = line.split("#", 1)[0].strip()
            if not line:
                continue
            if "==" not in line:
                raise ValueError(f"{file_name}: '{line}' is not pinned with ==")
            name, version = line.split("==", 1)
            pins[name.strip().lower()] = version.strip()
    return pins


def imports_of(tree):
    names = set()
    for node in ast.walk(tree):
        if isinstance(node, ast.Import):
            names.update(alias.name.split(".")[0] for alias in node.names)
        elif isinstance(node, ast.ImportFrom) and node.level == 0 and node.module:
            names.add(node.module.split(".")[0])
    return names


def venv_versions(python, names):
    code = ("import importlib.metadata as m, json, sys\n"
            "out = {}\n"
            "for n in sys.argv[1:]:\n"
            "    try: out[n] = m.version(n)\n"
            "    except m.PackageNotFoundError: out[n] = None\n"
            "print(json.dumps(out))\n")
    run = subprocess.run([python, "-I", "-c", code, *names], capture_output=True, text=True, timeout=120)
    if run.returncode != 0:
        raise RuntimeError(run.stderr.strip()[-300:])
    return json.loads(run.stdout)


def main():
    out_path = sys.argv[1] if len(sys.argv) > 1 else ""
    problems, notes, scripts = [], [], {}
    local = {name[:-3] for name in os.listdir(HERE) if name.endswith(".py")}
    pins = {"machine": pinned(MACHINE)}
    for place, (_, file_name) in VENVS.items():
        pins[place] = pinned(file_name)
    for name in sorted(os.listdir(HERE)):
        if not name.endswith(".py"):
            continue
        path = os.path.join(HERE, name)
        with open(path, encoding="utf-8-sig") as handle:  # a mark of UTF-8 first, as Python itself reads a file
            source = handle.read()
        try:
            tree = ast.parse(source, filename=path)
            compile(tree, path, "exec")
        except SyntaxError as error:
            problems.append(f"{name}: does not compile: {error}")
            continue
        names = imports_of(tree)
        hosts = sorted({HOST[n] for n in names if n in HOST})
        place = VENV_SCRIPTS.get(name) or (hosts[0] if hosts else "machine")
        third = sorted(n for n in names if n not in sys.stdlib_module_names and n not in local and n not in HOST)
        scripts[name] = {"place": place, "packages": third}
        if place in ("editor", "blender"):
            continue  # the host's own packages (Blender's numpy) come with it
        for package in third:
            if DISTRIBUTION.get(package, package).lower() not in pins[place]:
                problems.append(f"{name} ({place}) imports {package}, which {MACHINE if place == 'machine' else VENVS[place][1]} does not pin")
    held = {}
    for package, version in pins["machine"].items():
        try:
            have = importlib.metadata.version(package)
        except importlib.metadata.PackageNotFoundError:
            have = None
        held[f"machine:{package}"] = have
        if have != version:
            problems.append(f"the machine's Python holds {package} {have}, pinned {version} (python -m pip install -r Tools/python/{MACHINE})")
    for place, (folder, file_name) in VENVS.items():
        python = os.path.join(ROOT, "Saved", "Tools", folder, "Scripts", "python.exe")
        if not os.path.exists(python):
            notes.append(f"the venv {folder} is not made yet (its tool makes it from {file_name} the first time)")
            continue
        try:
            versions = venv_versions(python, list(pins[place]))
        except Exception as error:
            problems.append(f"the venv {folder} does not answer: {error}")
            continue
        for package, version in pins[place].items():
            held[f"{place}:{package}"] = versions.get(package)
            if versions.get(package) != version:
                problems.append(f"the venv {folder} holds {package} {versions.get(package)}, pinned {version} ({file_name})")
    result = {"ok": not problems, "scripts": scripts, "held": held, "problems": problems, "notes": notes}
    if out_path:
        os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
        with open(out_path, "w", encoding="utf-8") as handle:
            json.dump(result, handle, indent=2)
    counts = {}
    for entry in scripts.values():
        counts[entry["place"]] = counts.get(entry["place"], 0) + 1
    where = ", ".join(f"{n} {p}" for p, n in sorted(counts.items()))
    if problems:
        print(f"PYTHON FAIL: {len(problems)} problem(s) in {len(scripts)} script(s) ({where})")
        for problem in problems:
            print(f"  {problem}")
    else:
        print(f"PYTHON OK: {len(scripts)} script(s) compile ({where}); every import pinned, every pin held")
    for note in notes:
        print(f"  note: {note}")
    return 0 if not problems else 1


if __name__ == "__main__":
    sys.exit(main())
