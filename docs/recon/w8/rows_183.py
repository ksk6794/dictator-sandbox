"""Rows 183 to 191 of docs/decisions.md: the owner's answers to the seventh window's films (1 December 2026)."""
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
PATH = os.path.join(REPO, 'docs', 'decisions.md')
PAGE = 'https://claude.ai/artifact/FBTM4AihmcCx3Q9f7YBsdX'

ROWS = [
    "| 183 | The seventh window's films 1 to 9 and 13 to 16 (%s): L5's fall onto the hands turned to the floor, the falls backward left as they were, L6's gathering over 1.2 s and no roll within 30 degrees of the back or the front | **Said by the owner on 1 December 2026: \"годится\"** (\"will do\") to 1 to 7, 8 and 9, 13 to 16. Decisions 174, 175, 177 and 179 stand as they are |" % PAGE,
    "| 184 | Film 10: a blow of 200 N·s toward a wall from a side, the body braces on the wall (decision 174) | **Said by the owner on 1 December 2026:** \"хорошо, но во время восстановления равновесия после удара быстро взмахивает рукой - это лишнее и выглядит неестественно\" (\"good, but while it regains its balance after the blow it swings an arm up fast: that is too much and looks unnatural\"). Kept on; the quick swing of an arm while the body regains its balance after the blow is to go (open work, before L8) |",
    "| 185 | Films 11 and 12: FR-63, a body bent over the tabletop straightens up from it (decision 178), one lying on it gets off it (decision 180) | **Said by the owner on 1 December 2026:** of 11 \"он как будто оттолкнулся телом от стола и встал на ноги - выглядит неестественно, нужно опираться на крышку стола руками\" (\"as if it pushed off the table with its body and stood up: it looks unnatural; it has to lean on the tabletop with its hands\"); of 12 \"то же самое\" (\"the same\"). **Not taken: decisions 180 and 178 turned back** by me, each by a commit of its own (`getup.over_feet_cm` 20, baseline `d185_ontable_off`; `getup.over_surface` 0, baseline `d185_over_off`); the code stays at 0, and the three scenarios that reach it (`getup_over_table_stands`, `getup_on_table_stands`, and decision 181's `getup_one_foot_stands`, whose body lands on the tabletop) switch it on for themselves. FR-63's get-up from a table is to be made with the hands on the tabletop (decision 109's \"hands on the table\") |",
    "| 186 | Films 17 to 20: a body upright on one foot at its clip's end has stood (decision 181); a body its carry lifts is not taken for one held up (decision 182) | **Said by the owner on 1 December 2026:** of 17 and 18 \"годится, но в 18 он всё равно немного теряет равновесие и шатается\" (\"will do, but in 18 it still loses its balance a little and sways\"); of 19 and 20 \"хорошо, но если он должен только стоять, то он двигает коленями и приподнимает ногу\" (\"good, but if it is only to stand, it moves its knees and lifts a foot\"). Both stay on; the sway after standing by the chair, and the knees and a foot that move in a body that is only to stand after a get-up, are open work |",
    "| 187 | Film 21: L7's guard with both forearms before the face (decision 176), in a session with `-Perception` | **Said by the owner on 1 December 2026:** \"выглядит неестественно, он тянет пальцы вперёд! лучше в зависимости от расстояния, когда кулак в ~50 см от лица - руки как бы «наготове», немного приподнимаются ближе к груди, а когда кулак рядом - руки ragdoll должны быть перед лицом, а ладони что-то типа разжатого расслабленного кулака. В общем нужна естественная защитная реакция\" (\"it looks unnatural, it reaches its fingers forward! Better by the distance: with a fist about 50 cm from the face the hands are as if ready, raised a little nearer the chest; with the fist close the hands are before the face, the palms something like an opened, relaxed fist. A natural guarding reaction is wanted\"). **Not taken: decision 176 turned back** by me (`perception.guard_both` 0, baseline `d187_guard_off`; its three scenarios `guard_both_*` switch it on for themselves). L7 is to be made again as a guard graded by the threat's distance: ready near the chest at about 50 cm, the forearms before the face with loose half-closed hands when it is near |",
    "| 188 | Film 22: the carry eased while it holds the whole body in the air (`getup.lift_cap_share` 0.9, at 0 for R7's question) | **Said by the owner on 1 December 2026: \"годится\"**. On by me (`getup.lift_cap_share` 0.9, `lift_release_share` 0.8), baseline `d188_lift`. R7's own question (the get-up's budget of authority) is asked of the owner apart |",
    "| 189 | Film 23: the roll's pose made smaller (variant C, at 0) | **Said by the owner on 1 December 2026:** \"первые секунды подъёма выглядят странно - он вытягивает левую ногу и руку вперёд и странно дёргается, выглядит очень неестественно, как кукла\" (\"the first seconds of the get-up look strange: it stretches its left leg and arm forward and jerks strangely; very unnatural, like a doll\"). Not switched on; the roll's start, both halves, is open work (decisions 137 and 145) |",
    "| 190 | Film 24: L4's half while getting up, a struck part freed of the carry's pull (`getup.hit_frees_part`, at 0) | **Said by the owner on 1 December 2026: \"годится\"**. On by me (`getup.hit_frees_part` 1), baseline `d190_hitfree` |",
    "| 191 | Film 25: a hand aimed at the tabletop in a fall toward the table (`fall.catch_thing`, at 0) | **Said by the owner on 1 December 2026: \"годится\"**. On by me (`fall.catch_thing` 1), baseline `d191_thing` |",
]


def main():
    with open(PATH, encoding='utf-8', newline='') as f:
        text = f.read()
    nl = '\r\n' if '\r\n' in text else '\n'
    lines = text.split(nl)
    at = [i for i, l in enumerate(lines) if l.startswith('| 182 |')]
    assert len(at) == 1 and not any(l.startswith('| 183 |') for l in lines)
    lines[at[0] + 1:at[0] + 1] = ROWS
    out = nl.join(lines)
    assert len(out) > len(text)
    with open(PATH, 'w', encoding='utf-8', newline='') as f:
        f.write(out)
    print('rows 183-191 written')


if __name__ == '__main__':
    main()
