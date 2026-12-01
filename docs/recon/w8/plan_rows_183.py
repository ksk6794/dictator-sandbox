"""Section 8 of docs/active-ragdoll.md (L5, L6, L7) and a journal section of docs/testing.md after the owner's answers of 1 December 2026."""
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
CR, LF = chr(13), chr(10)

AR = [
    ("the tabletop and a body over it not done; films wait for the owner |",
     "the tabletop and a body over it not done. **Taken by the owner on 1 December (decision 183)**, the body that braces on a wall too (184: its quick arm swing in the recovery to go); a hand aimed at the tabletop or the wall on (191) |"),
    ("(decisions 181, 182: the stand 150 of 150, 147 at the first attempt); films wait for the owner |",
     "(decisions 181, 182: the stand 150 of 150, 147 at the first attempt). **Taken by the owner on 1 December (decisions 183, 186)**; open: a sway after standing by the chair, knees and a foot that move in a body only to stand, the roll's start (186, 189: the smaller roll pose not taken); L4's half while getting up on (190); FR-63's get-up from the table turned back (185: it has to lean on the tabletop with its hands) |"),
    ("Medium. **On for the session that sees since 1 December (night), under the delegation (decision 176):** both forearms before the face; whether the perception goes on in the files is the owner's |",
     "Medium. Both forearms before the face were on for the session that sees under the delegation (decision 176) and **turned back by the owner's no on 1 December (decision 187)**: \"it reaches its fingers forward\"; to be made again as a guard graded by the threat's distance: ready, raised near the chest, at about 50 cm; the forearms before the face with loose half-closed hands when the fist is near. Whether the perception goes on in the files is the owner's |"),
]

JOURNAL = """
**The owner's answers to the seventh window's films** (1 December 2026, day; decisions 183 to 191; the page
https://claude.ai/artifact/FBTM4AihmcCx3Q9f7YBsdX; each change a commit and a baseline of its own, `docs/recon/w8/owner_answers.py`).
*Turned back:* (1) decision 180, `getup.over_feet_cm` 20 (baseline `d185_ontable_off`): every hash of `w7_final` once
`getup_on_table_stands` and decision 181's `getup_one_foot_stands` switch 95 on for themselves; without it `getup_one_foot_stands`
failed (its body lands on the tabletop, every attempt given up at its first tick, "the pelvis is 50 cm from where the clip has it"):
decision 181's case at that place is reached only by decision 180's way off the table. The tables: the push matrix 160 of 160, the
knockdowns 8 of 8, the stand on three seeds 149 of 150 and 146 at the first attempt, the pulls 93 of 93. (2) Decision 178,
`getup.over_surface` 0 (`d185_over_off`): every hash as before (three scenarios switch it on for themselves); the stand 149 of 150, 144.
(3) Decision 176, `perception.guard_both` 0 (`d187_guard_off`): every hash (the three `guard_both_*` switch it on for themselves);
`Tools\\record-replay.ps1 -Perception` 12 of 12. *Switched on:* (4) `getup.lift_cap_share` 0.9 (`d188_lift`): 36 scenarios moved, every
one a get-up; the stand 150 of 150, 143; C25 402 N·m. (5) `getup.hit_frees_part` 1 (`d190_hitfree`): 35 scenarios moved, every one a hit,
push, press or hold while getting up; the stand as before; held by one hand (`Saved\\Matrix\\getup_seeds\\d190_hold1`) 149 of 150, 33 at
the first attempt, 31 pulled free and stood (146, 34 and 30 at the window's end); pressed by 300 N (`d190_press`) 148 of 150, 138 stood
while pressed (138); C25 400 N·m. (6) `fall.catch_thing` 1 (`d191_thing`): two scenarios moved (`fall_wall_side_braces`,
`getup_one_foot_stands`), both pass; the stand on seeds 1 to 3 148 of 150 and 141 at the first attempt (seed 2's trial 36 at the table
and 43 at the chair, whose edge was known, still getting up at 40 s), on seeds 4 to 6 150 of 150 and 140 (`d191_s456`; without it 150
and 138, `d191_s456_off`): 298 of 300 on six seeds with it, 281 at the first attempt either way; C25 400 N·m. Every step: the suite 301
of 302. Open from the answers: an arm's quick swing in the recovery after a blow toward a wall (184), a sway after standing by the chair
and knees and a foot that move in a body only to stand (186), the table's get-up with the hands on the tabletop (185), a guard graded by
the threat's distance (187), the roll's start (189).
"""


def patch(path, edits, append=None):
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read()
    nl = CR + LF if CR + LF in text else LF
    out = text
    for old, new in edits:
        n = out.count(old)
        assert n == 1, (path, old[:70], n)
        out = out.replace(old, new)
    if append:
        if not out.endswith(nl):
            out += nl
        out += append.replace(LF, nl)[len(LF):]
    assert len(out) > len(text)
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(out)


def main():
    patch(os.path.join(REPO, 'docs', 'active-ragdoll.md'), AR)
    patch(os.path.join(REPO, 'docs', 'testing.md'), [], append=LF + JOURNAL)
    print('plan rows and journal written')


if __name__ == '__main__':
    main()
