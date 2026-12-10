"""The scenarios against the tuning files (AQ-26): a scenario's "Sandbox.Tune" that sets a value to what the files already hold.

  python Tools/python/check_scenarios.py <out.json>

Every console event of Scenarios/*.json whose command is "Sandbox.Tune name=value,..." is read; a name whose value in
Config/Tuning/*.json is a number equal to the one asked for is a failure: the line says nothing the files do not, and the day
the files' value changes it holds the scenario to the old one without anyone having chosen that. A value set back to the files'
after an earlier event of the same scenario set it to another (a live change undone, as the tune_live_* scenarios test) says
something and is left alone, as are a value the files hold as a text or a list and a name the files do not have (the engine's
own check). Prints SCENARIOS OK or SCENARIOS FAIL with each scenario, time and name; exit 0 or 1."""

import glob
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
PREFIX = "Sandbox.Tune "


def tuning_values():
    values = {}

    def walk(node, prefix):
        for key, value in node.items():
            if key.startswith("comment") or key.startswith("_"):
                continue
            name = prefix + key
            if isinstance(value, dict):
                walk(value, name + ".")
            else:
                values[name] = value
    for path in sorted(glob.glob(os.path.join(ROOT, "Config", "Tuning", "*.json"))):
        with open(path, encoding="utf-8-sig") as handle:
            walk(json.load(handle), "")
    return values


def main():
    out_path = sys.argv[1] if len(sys.argv) > 1 else ""
    values = tuning_values()
    found, tunes, files = [], 0, 0
    for path in sorted(glob.glob(os.path.join(ROOT, "Scenarios", "*.json"))):
        files += 1
        with open(path, encoding="utf-8-sig") as handle:
            scenario = json.load(handle)
        name = os.path.splitext(os.path.basename(path))[0]
        changed = set()  # names an earlier event of this scenario set to a value other than the files'
        for event in sorted(scenario.get("events", []), key=lambda e: float(e.get("t", 0.0))):
            command = str(event.get("command", ""))
            if not command.startswith(PREFIX):
                continue
            for pair in command[len(PREFIX):].split(","):
                if "=" not in pair:
                    continue
                key, asked = (part.strip() for part in pair.split("=", 1))
                tunes += 1
                held = values.get(key)
                if isinstance(held, bool) or not isinstance(held, (int, float)):
                    continue
                try:
                    same = float(asked) == float(held)
                except ValueError:
                    continue
                if not same:
                    changed.add(key)
                elif key not in changed:
                    found.append({"scenario": name, "t": event.get("t"), "name": key, "value": asked})
    result = {"ok": not found, "scenarios": files, "tunes": tunes, "equal_to_files": found}
    if out_path:
        os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
        with open(out_path, "w", encoding="utf-8") as handle:
            json.dump(result, handle, indent=2)
    if found:
        print(f"SCENARIOS FAIL: {len(found)} of {tunes} Sandbox.Tune value(s) in {len({f['scenario'] for f in found})} scenario(s) "
              f"equal the files' (of {files} scenarios)")
        for each in found[:40]:
            print(f"  {each['scenario']} at {each['t']} s: {each['name']}={each['value']}")
        if len(found) > 40:
            print(f"  ... and {len(found) - 40} more in {out_path or 'the result'}")
        return 1
    print(f"SCENARIOS OK: {files} scenarios, {tunes} Sandbox.Tune value(s), none equal to the files'")
    return 0


if __name__ == "__main__":
    sys.exit(main())
