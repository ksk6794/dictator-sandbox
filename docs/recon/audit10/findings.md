# Audit 10: findings

Seven readers, each with one group of the 80 films of `films_before.json` and `human.md`, none with the code or the earlier
decisions, wrote `read_before_<group>.md` (a table of findings, a grade for every film, what is good, what to fix first).
This file gathers what they found into themes, the most seen first, with what was done about each in the night
(the last column is filled as the night goes; the report has the films).

Mean grade of the 76 films that could be graded, before: 2.6 of 5 (5 = taken for a filmed person, 3 = believable in passing,
1 = plainly a doll). No film got a 5; three got a 4 or 3.5 (the punch in the belly with the palms on it, the punch in the
trunk, the graded guard).

## Themes

| # | Theme | Where seen (group: the reader's finding) | Kind | Seen |
| --- | --- | --- | --- | --- |
| T1 | **The body forgets.** Two to three seconds after any blow, shove, fall or get-up it is the same mirror-symmetric mannequin in the same pose: no heavier breath, no bent trunk, no hand that stays, no second look at who struck it; lying, eight seconds of one pose | stand 1, step 3 and 6, fall 3 and 5, lying 5, clip 2, getup (the end of every rise) | dead time | 3 |
| T2 | **The neck folds to its end stop.** 25 N*s puts the face to the ceiling, the ear on the shoulder or the chin on the chest; whenever the trunk leans back the head falls back with it and further, for 0.2 to 1.3 s | stand 2, step 1 and 5, push 5, fall (hit_chest_120) | doll | 3 |
| T3 | **The arms have one shape and hold it.** A straight arm 40 degrees out with a dropped wrist in eight films, a scarecrow arm at shoulder height with a fist in four pulls, mirror pairs, each frozen for 0.5 to 1 s, or the standing pose kept through a step; lying, both forearms stand in the air for seconds | step 2, 4, 7, 15; push 5; lying 4; getup 3 | doll, repeat | 3 |
| T4 | **The same motion every time.** The same blow twice is one motion played twice; the foot leaves the floor 0.12 to 0.2 s after every blow; one lying pose a direction; one way up; the hand to the head on a timer (0.4 s, held 2.5 to 3 s) | stand 1 and 4, step 5 and 10, fall 3, getup 4, lying 2 | repeat | 3 |
| T5 | **The idle body is a statue.** Thirty seconds: no shift of weight, no look around, fingers frozen, the sway one loop of 7.6 s | stand 5 | repeat, dead time | 3 |
| T6 | **Deaf to a hold, a word, a light touch.** A fist in the chest for a second, an arm held for three, two hands on the chest: no look at the hand, the free arm hangs; three commands to a standing body: not a turn of the head; a punch at a rising body, a second blow in a fall: the same film as without | push 1, stand 3, getup 2 and 5, fall 5, clip 2 | deaf | 3 |
| T7 | **Falls tip as a board.** Straight legs pressed together and no step in the side, back and forward falls; the hardest blows (300 N*s, 120 on the head) land the body on its head and shoulders with the legs over it; no hand goes back in a backward fall | fall 1, 2, 4; clip 5 | plank | 3 |
| T8 | **A late step that reads as a new loss of balance, and held lunges.** 1.2 to 1.3 s after it stood still the body staggers again (knees bend, arms come forward); after 80 N*s a deep lunge held 0.7 s; after a led step a straddle held 3.6 s; 3 to 4 s after a hit in a walk a thrown arm and a rock back | step 2 and 12, clip 3 and 4, getup (a stride held 2 s) | unmotivated, dead time | 3 |
| T9 | **One get-up, with hands that carry nothing.** The pop from both knees onto both feet in a second; propping hands off the floor; every rise by the back, even from a side or the chest; the first stage at a young man's pace | getup 1, 3, 4; lying 2 | float, repeat | 3 |
| T10 | **The frozen cover.** A lying body that covers is a statue: hands behind the head, head and both feet in the air, 8 s, never a glance at the one it fears; struck or dragged, its legs stay straight and together (a log) | lying 1 and 3; getup (the curl is a statue) | doll | 3 |
| T11 | **Yanked or led by the arm it leans as a tower.** Tilted 30 degrees on tiptoe without a step and stood up again; led by the wrist, legs together as a prop, then a flat dive (C29, known: `grab_pull_along_wrist`) | push 2 and 3 | balance, plank | 3 |
| T12 | **A kicked leg is a pushed limb, not a hurt one.** Thrown a stride away and stood on at once; the knee kicked from behind swings forward straight as a goose step; no hop, no hand, no limp; the shin and the calf kick are one picture | step 3, 9, 10 | plank, deaf | 2 to 3 |
| T13 | **Pressed in the chest it bends backward and sags on both knees** (a limbo crouch), instead of leaning in and stepping back | push 4 | doll | 3 |
| T14 | **Jerks at the changes of a led clip.** No reader saw a snap at 0.1 s a picture; the per-frame series show a joint's speed jumping by 17 to 33 rad/s in one frame with nothing touching the body at the end of every led step and walk (the feet, a thigh) | the numeric scan of `series.csv` over the suite | jerk | 1 to 2 |
| T15 | **The tools lost four films.** The falls in `GetUpRoom` and `MovableRoom` came out black, and the camera does not follow the run | fall, clip | (tools) | - |

## What the readers found good (not to be touched)

The punch in the belly (the fold, both palms on it in 0.3 to 0.5 s, two seconds bent, small steps while bent); the look
toward a side blow; the side blow of 30 (near arm, head tilt, side step, the other foot brought in); the head that bows to a
kicked leg; the first strides after 80 in the back (heel first); the size of the answers to 30 and 40 N*s; the lean into a
steady push and its settling; the start under the push after a light blow (shoulders up, head ducked); the thrown stagger;
the sit-down into the backward fall with the head lifted; the hands that land first and give in the forward fall; the first
half second of the fall from a blow on the pelvis; the breath lying; the hands to a struck lying head; the roll onto the side
with a hand at the kicked ribs; the kick that stops a get-up and brings a cover; the stages and the whole time of the get-up;
the two different ways up in one film; the graded guard's soft half-open hands; the walk and the run themselves.
