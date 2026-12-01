"""Config/Tuning/README.md: rows for the staged roll (decision 193), after the row of getup.roll_push."""
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
CR, LF = chr(13), chr(10)

ROWS = [
    "| `getup.roll_staged`, `getup.roll_limbs_s`, `getup.roll_trunk_s` | 0 or 1, s, s | L6 again (1 December 2026, decision 193, at 0): 1: the roll in two"
    " stages, as a person rolls. As it begins the target is set where the body lies (each bone's local rotation as simulated), so the muscles"
    " coming up pull it nowhere (the pose it lay in is its fall's, which it does not lie in: at full strength that turned it onto its back);"
    " the limbs go to the support pose's over `roll_limbs_s`, the trunk and the head held as they lay; then the trunk turns over them over"
    " `roll_trunk_s`; the push (`roll_push`) and the roll's end (`roll_done_deg`) only after both. Uses `poses.roll_front_support` and"
    " `poses.roll_back_support` for `poses.roll_to_front` and `roll_to_back`; needs `roll_s` over the two stages (4.5 in the trials). With"
    " 1.0 and 1.5: a roll onto the back 2.5 s for 0.6 to 0.8, flat on the back |",
    "| `poses.roll_front_support.*`, `poses.roll_back_support.*` | | `getup.roll_staged`: the roll's poses, written for a body on its left side:"
    " onto the back the upper hand back and down to the floor, the knees bent, the trunk turned back 25 and 30 degrees; onto the front (a first"
    " try that leaves the body on its side: the old pose's upper arm, far forward and down, is what turns it over) |",
]


def main():
    path = os.path.join(REPO, 'Config', 'Tuning', 'README.md')
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read()
    nl = CR + LF if CR + LF in text else LF
    lines = text.split(nl)
    at = [i for i, l in enumerate(lines) if '`getup.roll_push`' in l or ('getup.roll_blend_s' in l and l.startswith('|'))]
    assert at, 'no roll_push row'
    assert not any('getup.roll_staged' in l for l in lines)
    lines[at[-1] + 1:at[-1] + 1] = ROWS
    out = nl.join(lines)
    assert len(out) > len(text)
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(out)
    print('README rows written after line', at[-1] + 1)


if __name__ == '__main__':
    main()
