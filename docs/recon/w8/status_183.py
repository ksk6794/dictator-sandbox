"""docs/PRD.md's Status and CLAUDE.md's short state after the owner's answers to the seventh window's films (1 December 2026)."""
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))

ANSWERS = (
    "**The owner's answers to the seventh window's films, 1 December 2026 (decisions 183 to 191;"
    " https://claude.ai/artifact/FBTM4AihmcCx3Q9f7YBsdX)**, each change a commit and a baseline of its own."
    " **Taken:** L5 (films 1 to 10: the falls onto the hands, the falls backward as they were, the body that braces on a wall),"
    " L6 (13 to 16: the gathering, no roll near the back or the front), decisions 181 and 182 (17 to 20), and three things that were at"
    " 0, now on: the carry eased while it holds the whole body in the air (`getup.lift_cap_share` 0.9, decision 188), a part struck while"
    " the body gets up freed of the carry's pull (`getup.hit_frees_part` 1, 190: L4's half while getting up), a catching hand aimed at the"
    " tabletop or the wall (`fall.catch_thing` 1, 191). **Not taken, turned back:** FR-63's get-up from the table, both ways (decisions 178"
    " and 180; 185: \"as if it pushed off the table with its body\"; it has to lean on the tabletop with its hands), and L7's guard with"
    " both forearms (176; 187: \"it reaches its fingers forward\"; a guard graded by the threat's distance is wanted, ready near the chest at"
    " about 50 cm, the forearms before the face with loose half-closed hands when near); the code of both stays at 0 and the scenarios that"
    " reach it switch it on for themselves. **Not switched on:** the roll's smaller pose (189: the roll's first seconds, the left leg and"
    " arm stretched forward and a jerk, read as a doll's). **Open from the answers:** a quick swing of an arm while the body regains its"
    " balance after a blow toward a wall (184); a sway after standing by the chair, and knees and a foot that move in a body only to stand"
    " after a get-up (186); the table's get-up with the hands on the tabletop (185); the graded guard (187); the roll's start (189)."
    " The suite 301 of 302, every table holds (the push matrix 160 of 160, the knockdowns 8 of 8, the stand on three seeds 148 of 150 and"
    " 141 at the first attempt, on seeds 4 to 6 150 of 150 and 140, the pulls 93 of 93; held by one hand 149 of 150, pressed by 300 N 148"
    " of 150), C25 400 N·m; baseline `d191_thing`. R7's own question, the get-up's budget of authority, is put to the owner apart."
    " **Next: L8, the owner's session in the headset** (its guard is today's one arm until the graded guard is made).")

PRD_EDITS = [
    ("**As of 1 December 2026, night** (the seventh window, under the owner's delegation: L5, L6 and L7 of the living body switched on, their films waiting for the owner's look, `docs/recon/window7_plan.md`;",
     "**As of 1 December 2026, day** (the owner's answers to the seventh window's films, decisions 183 to 191: L5 and L6 taken, L7's guard and FR-63's get-up from the table turned back; before them the seventh window, under the owner's delegation, `docs/recon/window7_plan.md`;"),
    ("**Next: the rest of L3.** L4 to L8 not begun. Each part",
     "L3 on since 30 November (decision 170) and FR-62 (172); L5 and L6 on (the seventh window, taken by the owner on 1 December, decisions 183 and 186), L4's half while getting up on (190); L7's guard and FR-63's get-up from the table turned back by the owner's no (187, 185), to be made again. **Next: L8, the owner's session in the headset.** Each part"),
]


def patch(path, edits, append_after=None, block=None):
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read()
    out = text
    nl0 = chr(13) + chr(10) if chr(13) + chr(10) in text else chr(10)
    for old, new in edits:
        old, new = old.replace(chr(10), nl0), new.replace(chr(10), nl0)
        n = out.count(old)
        assert n == 1, (path, old[:70], n)
        out = out.replace(old, new)
    if append_after:
        nl = '\r\n' if '\r\n' in out else '\n'
        i = out.index(append_after)
        j = out.index(nl, i)
        out = out[:j] + nl + nl + block + out[j:]
    assert len(out) > len(text)
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(out)


def main():
    import sys
    if 'claude-only' not in sys.argv:
        patch(os.path.join(REPO, 'docs', 'PRD.md'), PRD_EDITS,
              append_after="**The seventh window, 30 November to 1 December (night), under the owner's delegation**", block=ANSWERS)
    claude = (
        "\n**On 1 December the owner answered the window's films** (decisions 183 to 191): L5 and L6 taken, and on since then"
        " `getup.lift_cap_share` 0.9, `getup.hit_frees_part` and `fall.catch_thing`; turned back by the owner's no, each by a commit of its"
        " own: FR-63's get-up from the table (178, 180: it has to lean on the tabletop with its hands) and L7's guard (176: a guard graded"
        " by the threat's distance is wanted); open: an arm's quick swing in the recovery after a blow toward a wall, a sway and moving"
        " knees in a body only to stand after a get-up, the roll's start. The suite 301 of 302, baseline `d191_thing`. Next: L8.")
    patch(os.path.join(REPO, 'CLAUDE.md'), [(
        "The suite 301 of 302, baseline `w7_final`.\nNext: the owner's look at the window's films, then L8 (the headset session, the owner's) by `docs/active-ragdoll.md`, section 8.",
        "The suite 301 of 302, baseline `w7_final`." + claude)])
    print('status written')


if __name__ == '__main__':
    main()
