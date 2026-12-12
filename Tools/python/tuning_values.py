"""The table of every declared tuning value, made from the declarations (AQ-24's README table, the part decision 594 builds).

Reads the body's declarations (Source/SandboxBody/Private/SandboxBodyValues.inl: SANDBOX_VALUE and SANDBOX_UNCHECKED), the player's
side's (SANDBOX_INTERACTION_VALUES in Source/SandboxInteraction/Private/SandboxInteractionTuning.cpp), the value each has in
Config/Tuning, and the doc comment of the field each is read into (SandboxBodyTuning.h, SandboxInteractionTuning.h), and writes
Config/Tuning/VALUES.md: one row a value, its name, the files' value, its range, whether Config/Tuning/README.md has a row of its own
for it (its name in backticks anywhere in it), and the field's comment. The groups a lambda declares (muscles, assists, poses, the tone's tables) are not single values and
are listed by README.md's own rows. Nothing is written by hand in VALUES.md: run this after a value is added, changed or removed.

    python Tools/python/tuning_values.py          (writes Config/Tuning/VALUES.md)
    python Tools/python/tuning_values.py --check  (exit 1 if VALUES.md is not what the sources make)
"""

import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BODY_VALUES = ROOT / "Source/SandboxBody/Private/SandboxBodyValues.inl"
BODY_HEADER = ROOT / "Source/SandboxBody/Public/SandboxBodyTuning.h"
HANDS_VALUES = ROOT / "Source/SandboxInteraction/Private/SandboxInteractionTuning.cpp"
HANDS_HEADER = ROOT / "Source/SandboxInteraction/Public/SandboxInteractionTuning.h"
TUNING = ROOT / "Config/Tuning"
OUT = TUNING / "VALUES.md"
NOTE_CHARS = 240  # a row's note is the comment's start: the whole comment is in the header


def read(path):
    return path.read_text(encoding="utf-8")


def parse_structs(text):
    """Each struct's members in order: {struct: [(member, type, comment)]}."""
    structs = {}
    for m in re.finditer(r"^struct\s+(?:\w+_API\s+)?(\w+)[^\n;]*\n\{(.*?)^\};", text, re.S | re.M):
        name, body = m.group(1), m.group(2)
        members, comment, in_block, block = [], "", False, []
        for line in body.splitlines():
            s = line.strip()
            if in_block:
                block.append(s)
                if s.endswith("*/"):
                    in_block = False
                    comment = clean(" ".join(block))
                continue
            if s.startswith("/**") or s.startswith("/*"):
                block = [s]
                if s.endswith("*/") and len(s) > 3:
                    comment = clean(s)
                else:
                    in_block = True
                continue
            if s.startswith("//"):
                comment = clean(s)
                continue
            mm = re.match(r"^(?:const\s+)?([\w:<>, ]+?)\s+(\w+)\s*(?:\[[^\]]*\])*\s*(?:=[^;]*)?;", s)
            if mm and not s.startswith(("return", "static", "using", "friend")) and "(" not in s.split("=")[0]:
                members.append((mm.group(2), mm.group(1).strip(), comment))
        structs[name] = members
    return structs


def clean(text):
    text = re.sub(r"/\*\*?|\*/", " ", text)
    text = re.sub(r"(^|\s)\*(\s|$)", " ", text)
    text = text.replace("//", " ")
    return re.sub(r"\s+", " ", text).strip()


def resolve(structs, root, path):
    """The comment of the field a dotted path (Balance.ArmBlendByLift) reaches from the struct root."""
    struct, comment = root, ""
    for part in path.split("."):
        found = next((m for m in structs.get(struct, []) if m[0] == part), None)
        if not found:
            return None
        # A field of a shared struct (a spring's stiffness) with no comment of its own takes the comment of the member it is in.
        struct, comment = found[1], found[2] or comment
    return comment


def file_value(name):
    head, rest = name.split(".", 1)
    files = {"effectors": "effectors.json", "tools": "tools.json", "poses": "poses.json"}
    data = json.loads(read(TUNING / files.get(head, "body.json")))
    node = data
    for key in name.split("."):
        if not isinstance(node, dict) or key not in node:
            return None
        node = node[key]
    return node


def number(v):
    if isinstance(v, float) and v.is_integer() and abs(v) < 1e15:
        v = int(v)
    if isinstance(v, (int, float)):
        return f"{v:g}" if isinstance(v, float) else str(v)
    return json.dumps(v)


def rows():
    readme = read(TUNING / "README.md")
    body_structs = parse_structs(read(BODY_HEADER))
    hand_structs = parse_structs(read(HANDS_HEADER))
    out = []
    for m in re.finditer(r'^SANDBOX_(VALUE|UNCHECKED)\("([^"]+)",\s*([\w.]+)(?:,\s*([-\d.eE]+))?\)', read(BODY_VALUES), re.M):
        kind, name, field, top = m.groups()
        rng = f"0 to {number(float(top))}" if kind == "VALUE" else "its own check"
        out.append((name, rng, resolve(body_structs, "FSandboxBodyTuning", field)))
    for m in re.finditer(r'X\(TEXT\("([^"]+)"\),\s*([\w.]+),\s*([-\d.eE]+),\s*([-\d.eE]+),\s*(\w+)\)', read(HANDS_VALUES)):
        name, field, lo, hi, kind = m.groups()
        low = {"Above": "above ", "From": "from "}.get(kind, f"{kind} ")
        out.append((name, f"{low}{number(float(lo))} to {number(float(hi))}", resolve(hand_structs, "FSandboxInteractionTuning", field)))
    table = []
    for name, rng, comment in out:
        value = file_value(name)
        row = "yes" if f"`{name}`" in readme else ""
        note = (comment or "").replace("|", "\\|")
        if len(note) > NOTE_CHARS:
            note = note[:NOTE_CHARS].rsplit(" ", 1)[0] + " ..."
        table.append(f"| `{name}` | {number(value) if value is not None else 'missing'} | {rng} | {row} | {note} |")
    return out, table


def render():
    out, table = rows()
    with_row = sum(1 for t in table if "| yes |" in t)
    head = [
        "# Every tuning value, as declared",
        "",
        "Generated by `Tools/python/tuning_values.py` from the declarations (`SandboxBodyValues.inl`, `SandboxInteractionTuning.cpp`),",
        "the files of this folder and the fields' comments (decision 594, AQ-24's table); do not edit it by hand, run the script. The",
        "meaning of a value in full is its field's comment; [`README.md`](README.md) keeps the prose rows and the groups (muscles,",
        "assists, poses, the tone's tables), which are not single values.",
        "",
        f"{len(table)} values; {with_row} named in README.md (in backticks, in a row or its prose), {len(table) - with_row} not.",
        "",
        "| Value | In the files | Range | Named in README.md | The field's comment (its start) |",
        "| --- | --- | --- | --- | --- |",
    ]
    return "\n".join(head + table) + "\n"


def main():
    text = render()
    if "--check" in sys.argv:
        now = read(OUT).replace("\r\n", "\n") if OUT.exists() else ""
        if now != text:
            print("TUNING VALUES STALE: run python Tools/python/tuning_values.py")
            return 1
        print("TUNING VALUES OK")
        return 0
    OUT.write_text(text, encoding="utf-8", newline="\n")
    print(f"TUNING VALUES WRITTEN: {OUT.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
