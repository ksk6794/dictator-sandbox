"""Decisions 198 to 204: the owner's choices on the open items after decision 197 (1 December 2026), and the order of work in Status."""
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
CR, LF = chr(13), chr(10)
Q = chr(34)

ROWS = [
    "| 198 | The staged roll that knocks the head on the floor (found switching decision 197 on: `room_movable_fall_gets_up`, six rolls given up"
    " by the head knocked on the floor, 10 to 14 N·s) | **Chosen by the owner on 1 December 2026** (of four, the recommended one): the neck"
    " holds the head while the trunk turns (the chin toward the chest, the head lowered onto the floor, not dropped), and a touch of the floor"
    " that the body's own get-up makes is not taken for a hit from outside (a hand, a foot or a thing still is); first measured on the stand:"
    " how often it happens. First in the order |",
    "| 199 | A slow get-up runs its head into a still hand and gives the attempt up as hit (decision 196's cost: held by one hand 134 of 150,"
    " pressed 122 stood while pressed) | **Chosen by the owner on 1 December 2026** (the recommended one): a hit is judged by the speed of what"
    " comes at the body; a body that runs into a nearly still hand feels a push or a press (it loses some of the pull, it may stop) and does"
    " not cover itself or give the attempt up; a quick shove of a hand into the head is still a hit. Not chosen: the head that steers round the"
    " hand (perception; may come later on top), the stand's hand moved out of the way, as it is. Second |",
    "| 200 | Decision 184's arm: a quick swing in the recovery after a blow toward a wall | **Chosen by the owner on 1 December 2026** (the"
    " recommended one): found and taken away now, after 198 and 199: measured frame by frame, the fix behind a switch, a film of two halves |",
    "| 201 | Decision 186: a body that has stood sways by the chair, its knees and a foot move | **Chosen by the owner on 1 December 2026**"
    " (the recommended one): looked into now and mended by its cause; if the cause is the stiff legs, said so and left to the soft legs |",
    "| 202 | Decision 185: a body fallen onto the table gets up leaning on the tabletop with its palms | **Chosen by the owner on 1 December"
    " 2026** (the recommended one): after 198 to 201, as a part of its own (the palms on the tabletop, `fall.catch_thing`'s aim to start from,"
    " the push by the arms, the legs under the body), with films at every step |",
    "| 203 | Decision 187: a guard graded by the threat's distance | **Chosen by the owner on 1 December 2026** (the recommended one): after"
    " the table; it needs the owner's check in the headset and brings the question of the perception on by default in the headset |",
    "| 204 | A body slumped sitting against furniture or a wall shows almost no breath (open since decision 111) | **Chosen by the owner on 1"
    " December 2026** (the recommended one): last of the list, a breath pose of its own for a sitting body. Decision 189 (the roll's start) is"
    " taken as closed by decision 195 (every roll onto the back by the staged roll), as said to the owner the same day |",
]

OPEN_OLD = "**Open:** the table's get-up with the hands (185), the graded guard (187), the arm's swing at a wall (184), the sway and moving knees after standing (186)."
OPEN_NEW = ("**Open, in the owner's order (decisions 198 to 204):** the staged roll's knocked head (198), a slow get-up's head run into a still"
            " hand (199), the arm's swing at a wall (184, 200), the sway and moving knees after standing (186, 201), the table's get-up with the"
            " hands (185, 202), the graded guard (187, 203), the breath of a body slumped sitting (204).")


def patch(path, edits, after=None, block=None):
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read()
    nl = CR + LF if CR + LF in text else LF
    out = text
    for old, new in edits:
        assert out.count(old) == 1, (path, old[:60], out.count(old))
        out = out.replace(old, new)
    if after:
        i = out.index(after)
        j = out.index(nl, i)
        out = out[:j] + nl + block.replace(LF, nl) + out[j:]
    assert len(out) > len(text)
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(out)


def main():
    patch(os.path.join(REPO, 'docs', 'decisions.md'), [], after='| 197 | The page of four film pairs', block=LF.join(ROWS))
    patch(os.path.join(REPO, 'docs', 'PRD.md'), [(OPEN_OLD, OPEN_NEW)])
    print('decisions 198 to 204 written')


if __name__ == '__main__':
    main()
