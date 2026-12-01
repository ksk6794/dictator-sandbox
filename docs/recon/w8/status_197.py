"""Decision 197 (the get-up's first-second twitch switched on): docs/decisions.md, PRD.md Status, testing.md, CLAUDE.md (1 December 2026)."""
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
CR, LF = chr(13), chr(10)
PAGE = 'https://claude.ai/artifact/DLrgMwPSN2gw3JAqpbiaqW'

ROW = ("| 197 | The page of four film pairs of the get-up's first second, now and the probe (" + PAGE + "; decision 193's"
       " ^a strange jerk of the whole body (most seen in the legs near the pelvis) in the first second while the body lies^) |"
       " **Said by the owner on 1 December 2026: ^Годится^** (^it will do^). On by me: `getup.start_knees_first` 1 (the knees, feet and"
       " toes cross from 0.1 of the start's gathering, the thighs from 0.4: a thigh turned 94 degrees about its length with its knee bent had"
       " swung the shin up, both legs rose off the floor and fell back) and `getup.ease_damping_floor` 1 (the trunk, the neck and the legs of a"
       " get-up by a clip without a roll damped as at full strength from the first frame while the spring comes up from nothing: the body had"
       " gone limp in its first fifth of a second); 111 scenarios moved, every one a get-up by a clip; `protect_phase_lowering_hit` 26 s for 24"
       " (it stands at 24.4 s) and `room_movable_fall_gets_up` 50 s for 40 (it stands at 44.7 s, after six staged rolls each given up by the"
       " head knocked on the floor, 10 to 14 N·s: the roll's, open). The suite 301 of 302, every table passes (the stand 150 of 150 and 142 at"
       " the first attempt on seeds 1 to 3 and on 4 to 6), C25 388 N·m; held by one hand 136 of 150 (134), pressed by 300 N 121 stood while"
       " pressed (122). Baseline `d197_twitch` |").replace("^", chr(34))

PARA = ("**The get-up's first second (decision 197, 1 December 2026)**: the twitch of decision 193 was two things, each found by switching"
        " one thing at a time (`docs/testing.md`, ^L8: the get-up's first-second twitch^): the gathering itself, whose thigh turned 94 degrees"
        " about its length with the knee bent and swung both legs up and back (the centre of mass 13.1, 14.3, 12.7 cm), and muscles that came"
        " up from nothing and let the body go limp for a fifth of a second. **On since the owner's yes:** the knees before the thighs"
        " (`getup.start_knees_first`) and the trunk and legs damped from the first frame (`getup.ease_damping_floor`): 13.1 to 13.4 cm, 0.2 J for"
        " 1.3 in the first 0.3 s. The suite 301 of 302, every table passes, C25 388 N·m; held by one hand 136 (134), pressed 121 stood while"
        " pressed (122); baseline `d197_twitch`. **Open from it:** a staged roll that knocks the head on the floor (`room_movable_fall_gets_up`:"
        " six rolls given up so, 10 to 14 N·s).").replace("^", chr(34))

JOURNAL = ("**L8: the get-up's first-second twitch** (decision 193; 1 December 2026, day; `docs/recon/w8/twitch_read.py` reads a get-up's first two"
           " seconds from `series.csv`). On the four get-ups by a clip without a roll (`getup_laid_front`, `getup_front`, `getup_laid_back`,"
           " `getup_laid_front_left`), at the pace 0.5 as at 0.75: in 0 to 0.3 s the body sinks (`getup_laid_front`: 1.3 J, the centre of mass"
           " 13.1 to 12.5 cm), in 0.4 to 1.2 s it heaves (14.3 cm, 6.8 J, `thigh_r` 4 rad/s; `getup_front` 19.1 cm and 10 J) and lies back (12.7)."
           " One thing at a time (`Saved~Sweeps~twitch_a` to `twitch_e`): the breath off changes nothing; the carry off leaves the heave as it is"
           " (14.3 cm); the gathering's order (every part together over 1.2 s) leaves it; damped legs (0.25 s) leave it; the muscles at full"
           " strength at once (`getup.ease_s` 0.05) leave it and take the sinking away; a gathering over 8 s takes the heave away and over 2.4 s"
           " slows it. So the heave is the gathering's own path: a film (`Saved~Films~getup_laid_front`) has both legs up from the hips at"
           " 4.55 to 4.85 s, and a log of each bone's turn from the body's pose to the clip's first one has the right thigh 94 degrees about its"
           " own length with the knee 72 degrees: the bent shin swung up in an arc. `getup.start_knees_first` (the knees, feet and toes from"
           " 0.1 of the gathering, the thighs from 0.4) leaves the legs on the floor (13.5 cm). The sinking is the strength from nothing; a"
           " floor under the strength (tried, `twitch_f`) snapped the spine and the right arm in the first frame, 22 to 37 degrees from where the"
           " body lay, which the log of each muscle's error showed to be the breath's turns and FR-62's palm, both laid over the clip's layer as"
           " they fade (each off, nothing is off); a damper with no spring does not pull, `getup.ease_damping_floor` (1: the get-up's full"
           " damping from the first frame; `twitch_j`). On the arms it kept the first motion, a hand's, to 0.1 cm in 0.3 s"
           " (`getup_start_part_by_part` asks 1): the arms are left out (4.2 cm). With both: 0.20 J and 13.0 cm in the first 0.3 s,"
           " 13.4 cm at most after. Four film pairs (@PAGE@); the owner: ^Годится^ (decision 197). Switched on: 111 scenarios moved, every"
           " one a get-up by a clip; `protect_phase_lowering_hit` stood at 24.4 s of 24 (26 now) and `room_movable_fall_gets_up` at 44.7 s of 40"
           " (50 now): its first attempt is given up by a knock on the head as before, the body then lies 4 cm elsewhere and six staged rolls"
           " are each given up by the head knocked on the floor (10 to 14 N·s), open. Every table (`Saved~Checks~d197_on`): the suite 301 of 302,"
           " the push matrix 160 of 160, the knockdowns 8 of 8, the stand 150 of 150 and 142 at the first attempt, on seeds 4 to 6 150 and 142,"
           " the pulls 93 of 93, C25 388 N·m; held by one hand 136 of 150 end standing (134), pressed by 300 N 148 end standing and 121 stood"
           " while pressed (122). Baseline `d197_twitch`.").replace("~", chr(92)).replace("@PAGE@", PAGE).replace("^", chr(34))


def patch(path, edits, after=None, block=None, at_end=None):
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
        out = out[:j] + nl + block + out[j:]
    if at_end:
        out = out.rstrip(CR + LF) + nl + nl + at_end + nl
    assert len(out) > len(text)
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(out)


def main():
    patch(os.path.join(REPO, 'docs', 'decisions.md'), [], after='| 196 | The second page of films, pairs 2 and 3', block=ROW)
    patch(os.path.join(REPO, 'docs', 'PRD.md'),
          [("**Open:** the whole body's twitch in the first second of a get-up by a clip (decision 193); the table's",
            "**Open:** the table's")],
          after="**L8, the owner's session in the headset, 1 December 2026, and what it asked", block=LF + PARA)
    patch(os.path.join(REPO, 'docs', 'testing.md'), [], at_end=JOURNAL)
    patch(os.path.join(REPO, 'CLAUDE.md'),
          [("The suite 301 of 302, baseline `d196_rate`. Next: the clip's first-second twitch.",
            "The suite 301 of 302, baseline `d196_rate`." + LF + "**The clip's first-second twitch (decision 197):** the knees before the thighs in the gathering"
            " (`getup.start_knees_first`) and the trunk and" + LF + "legs damped from the first frame (`getup.ease_damping_floor`), on by the owner's yes;"
            " the suite 301 of 302, baseline `d197_twitch`.")])
    print('decision 197 written')


if __name__ == '__main__':
    main()
