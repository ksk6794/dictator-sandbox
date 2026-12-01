"""A journal section of docs/testing.md: L8's session in the headset, 1 December 2026."""
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
CR, LF = chr(13), chr(10)

TEXT = """
**L8: the owner's session in the headset** (1 December 2026, 10:05 to 10:15; `Tools\\play.ps1 -VR -Record l8_1dec`, no `-Perception`,
the files of `d191_thing`; seven takes, `Saved\\Recordings\\l8_1dec` to `l8_1dec_7`, the session's log as `session_run.log` beside the
first). 89.9 frames a second (88.4 at the lowest of a ten-second count); both controllers tracked throughout, lost for 380 frames only
as the headset came off; every face button and the Y kick reached the input; the stick walked the player 105 m with 87 snap turns. The
default scene is `TestRoom`, which has no furniture: the table was not in the session (my checklist named it; a session with the table
is `-File Tools\\walk_room.json`). `Tools\\recording-report.ps1 -Name "l8_1dec*"`: 72 hits on the body, nine falls, every take ends
standing; six of the seven replays differ from the session (0.2 to 4 m of the pelvis at the end), likely because the Y kicks are not in
the hands' recording (not checked): the session's own log is the record. The owner: "in general everything is ok, but the get-ups: some
look very unnatural, the body jerks strangely and then stands up". Of the session's 16 get-up attempts 12 began with a roll from a
side (70 to 88 degrees), and after the roll the clip's match was often poor (lean 55 to 63 degrees, cost 105 to 117 cm), the body pulled
toward it; 4 began by a clip. Three videos for the owner (two get-ups by a roll, one by a clip,
`docs/recon/w8/l8_getup_films.json`, `build_l8_page.py`): https://claude.ai/artifact/UxmMFP9MgjJeEuuqTKEYun.
"""


def main():
    path = os.path.join(REPO, 'docs', 'testing.md')
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read()
    nl = CR + LF if CR + LF in text else LF
    out = text if text.endswith(nl) else text + nl
    out += TEXT.replace(LF, nl)
    assert len(out) > len(text)
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(out)
    print('journal written')


if __name__ == '__main__':
    main()
