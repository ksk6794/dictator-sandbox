"""Decision 192 (R7's place) in docs/decisions.md and section 8 of docs/active-ragdoll.md, 1 December 2026."""
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
CR, LF = chr(13), chr(10)

ROW = ("| 192 | R7, the authority down in a get-up (FR-39): where it goes in the order. Decision 106 left \"whether R7 comes before M4b\" to"
       " be asked after L8; the owner asked for the question at once, with the lift limiter just switched on (decision 188) |"
       " **Decided by the owner on 1 December 2026: after the soft body** (the order of decision 106: L8, the soft body, the rest of"
       " M4, then R7, then M4b, which is led within the budgets R7 leaves). Until then the get-up takes what it needs, with the carry"
       " eased while it holds the whole body in the air (`getup.lift_cap_share` 0.9: lifts in 8 get-ups of 150 for 30). Not chosen:"
       " R7 straight after L8, before the soft body; R7 put off past M4b |")

AR = [
    ("R7 (the authority down) and R9's variation are a question of their own for the\nowner after L8.",
     "R7 (the authority down) comes after the soft body and the rest of M4 and before item 9 (decision 192, 1 December); R9's\nvariation is a question of its own for the owner after L8."),
    ("(Since 29 November 2026, decision 106: after the soft body and the rest of M4; whether R7 comes before it\n   is asked after L8's session.)",
     "(Since 29 November 2026, decision 106: after the soft body and the rest of M4; R7 comes before it, decision\n   192.)"),
]


def patch(path, edits, after_row=None, row=None):
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read()
    nl = CR + LF if CR + LF in text else LF
    out = text
    for old, new in edits:
        old, new = old.replace(LF, nl), new.replace(LF, nl)
        n = out.count(old)
        assert n == 1, (path, old[:70], n)
        out = out.replace(old, new)
    if row:
        lines = out.split(nl)
        at = [i for i, l in enumerate(lines) if l.startswith(after_row)]
        assert len(at) == 1
        lines[at[0] + 1:at[0] + 1] = [row]
        out = nl.join(lines)
    assert len(out) > len(text)
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(out)


def main():
    patch(os.path.join(REPO, 'docs', 'decisions.md'), [], after_row='| 191 |', row=ROW)
    patch(os.path.join(REPO, 'docs', 'active-ragdoll.md'), AR)
    print('decision 192 written')


if __name__ == '__main__':
    main()
