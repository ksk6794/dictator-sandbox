# The task of a film reader (audit 10)

You judge how natural a physically simulated human character looks. The character is a man of about 70 in a field uniform: an
"active ragdoll", a simulated body whose muscles are driven toward poses. The owner's goal: it looks and moves as a living person
and answers a touch at every moment. What must not be there: strange jerks; the same motion every time; a body like a plank; a
doll's moves; strange moves or a loss of balance on even ground; moments when the body does not answer a touch.

You are an independent eye. You have NOT seen the code or the project's earlier decisions and must not read them: do not open
anything under `Source/`, `Config/`, `docs/` (but the two files named below) or `Scenarios/`. Judge the pictures only.

## What you are given

1. `docs/recon/audit10/human.md`: how a living person reacts, case by case. Read it first, all of it. It is your yardstick.
2. A brief of your group of films (its path is in your message): for each film, the sheet of pictures (a PNG, pictures in
   reading order, each captioned with its simulated time in seconds) and what is done to the body and when.
3. Beside each sheet, in the same folder, every picture of it at full size: `shot_<time with three decimals>.png`
   (1280x720, dark: the uniform is dark green before a black wall). When a sheet's tile is too small to tell (a hand's place,
   the head's turn, a foot off the floor), cut the body out of the full pictures, lift the dark tones (a gamma of 0.5) and
   join a few of them side by side with Python (PIL, numpy are installed) into a file under
   `C:\Users\ksk67\AppData\Local\Temp\claude\s\384113310088\scratchpad\<your group>\`, then look at that. Do this
   wherever a judgment depends on it; do not guess from a blur.

## What to do

For every film of your group: look at the sheet (the Read tool shows a PNG), follow the body picture by picture, and compare
with what `human.md` says a person does in that case, in time and in form. Look at the whole body each time: head and gaze,
shoulders, each arm and hand, the trunk's bend, hips, knees, each foot, and what happens AFTER the main reaction (the last
pictures: does it look alive, does it look at who struck it, breathe, touch the place, or is it a mannequin back in its pose).
Compare films with each other too: the same pose, the same step, the same arm path in different films is a finding ("repeat").

Be strict and concrete. The owner looks at the body as a person would look at a person; "passes" is not the bar, "alive" is.
But do not invent: if a thing cannot be seen at this size even after cutting it out, say that it could not be judged.
Do not run the engine or any script under `Tools\`. Do not change any file but your own output.

## What to write

One file (its path is in your message), in English, with:

1. **A table of findings**, a row a finding, the most visible first:
   `| # | film (the tag) | t (s) | what a person would do | what the body does | kind | seen | supposed cause |`
   - kind: one of jerk, plank, doll, repeat, balance, deaf, float, dead time, tempo, unmotivated (section 13 of `human.md`)
   - seen: 3 = anyone sees it at once, 2 = seen on a second look, 1 = only frame by frame
   - supposed cause: in terms of what is visible (for example "the arms keep the standing pose through the step", "the head
     is rigid on the trunk"), never a guess about code.
2. **A grade for every film**, a row a film: `| film | grade 1 to 5 | in one line: what is alive in it, what is not |`
   (5 = I would take it for a filmed person; 3 = believable in passing, something is off; 1 = plainly a doll or broken).
3. **What is good**: the things in your group that already look like a person and should not be touched.
4. **The five things you would fix first** in your group, in order, each in two lines: what a viewer sees, what it should become.

Reply, when done, with the path of your file and its section 4 only.
