"""Status and CLAUDE.md after L8's session and decisions 193 to 196 (1 December 2026)."""
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
CR, LF = chr(13), chr(10)

PARA = ("**L8, the owner's session in the headset, 1 December 2026, and what it asked (decisions 193 to 196)**: seven takes at 89.9 frames a"
        " second, the table not in the scene; \"on the whole all is ok but the get-ups\": 12 of the session's 16 get-ups began with a roll that"
        " jerked. **On since then:** every roll onto the back by a staged roll (`getup.roll_staged` 1, `roll_way` 2, `roll_s` 4.5; decision"
        " 195): the target first where the body lies, the limbs to their supports with the trunk held, then the trunk over them, 2.5 s for"
        " 0.6 to 0.8 and without the jerk at its start (the roll onto the front the owner did not take stays in the code at 0); the get-up 1.5"
        " times slower (`getup.rate` 0.5, decision 196). The suite 301 of 302, every table passes (the stand 149 of 150, 142 at the first"
        " attempt), C25 388 N·m, C21 6.4 s; baseline `d196_rate`. **Worse, for the owner:** held by one hand 134 of 150 end standing for 149,"
        " pressed 122 stood while pressed for 138 (the head runs into the stand's still hand during the slower rise, taken for a hit). **Open:**"
        " the whole body's twitch in the first second of a get-up by a clip (decision 193); the table's get-up with the hands (185), the graded"
        " guard (187), the arm's swing at a wall (184), the sway and moving knees after standing (186).")


def patch(path, edits, after=None, block=None):
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read()
    nl = CR + LF if CR + LF in text else LF
    out = text
    for old, new in edits:
        old, new = old.replace(LF, nl), new.replace(LF, nl)
        assert out.count(old) == 1, (path, old[:60], out.count(old))
        out = out.replace(old, new)
    if after:
        i = out.index(after)
        j = out.index(nl, i)
        out = out[:j] + nl + nl + block + out[j:]
    assert len(out) > len(text)
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(out)


def main():
    patch(os.path.join(REPO, 'docs', 'PRD.md'),
          [("**As of 1 December 2026, day** (the owner's answers to the seventh window's films, decisions 183 to 191:",
            "**As of 1 December 2026, day** (L8's session in the headset and its get-ups, decisions 193 to 196: every roll onto the back by a staged roll, the get-up 1.5 times slower; before it the owner's answers to the seventh window's films, decisions 183 to 191:")],
          after="**The owner's answers to the seventh window's films, 1 December 2026", block=PARA)
    patch(os.path.join(REPO, 'CLAUDE.md'),
          [("The suite 301 of 302, baseline `d191_thing`. Next: L8.",
            "The suite 301 of 302, baseline `d191_thing`.\n**L8, the owner's headset session (decisions 193 to 196):** \"all ok but the get-ups\"; on since then every roll onto the back by a\nstaged roll (`getup.roll_staged`, `roll_way` 2: 2.5 s, no jerk at its start) and the get-up 1.5 times slower (`getup.rate` 0.5); held and\npressed stands worse (134 and 122 for 149 and 138). The suite 301 of 302, baseline `d196_rate`. Next: the clip's first-second twitch.")])
    print('status written')


if __name__ == '__main__':
    main()
