# DictatorSandbox

Unreal Engine 5.8 C++ prototype: one photoreal room, one active-ragdoll NPC the player can hit, push, grab
and drag, on desktop and PCVR. **The goal** (the owner, 26 November 2026): the ragdoll looks and moves naturally,
as a living person, and can be interacted with at every moment; both halves bind every part.

**Where things are:** requirements, milestones and the status in [`docs/PRD.md`](docs/PRD.md) ([Status](docs/PRD.md#status), at
the top: the one place it is written); the order of work in [`docs/active-ragdoll.md`, section 8](docs/active-ragdoll.md#8-order-of-work-and-plan-of-parts)
(the second architecture: authority, parts R1 to R10, where each part of the natural-body track went, and **the living body, parts
L1 to L8, which come next**: what the owner asked to see after reviewing the films on 29 November 2026); the owner's decisions in
[`docs/decisions.md`](docs/decisions.md) (the register, moved whole on 29 November 2026 from that file's section 10 and still cited
as "`docs/active-ragdoll.md`, decision N"; a new decision is a new row there); criteria C1 to C51 with their human figures in
[`docs/natural-body.md`](docs/natural-body.md) (C41 to C51 are the owner's of 29 November, beside the audit's 71 rows with what the
owner's eye made of each); measurements in [`docs/testing.md`](docs/testing.md); the faster checks and their decisions 1 to 13 in
[`docs/fast-checks.md`](docs/fast-checks.md). What each milestone and part built, by date, is in its section of `docs/PRD.md`, and
for M2, M3 and R2, R3 and R10 in [`docs/history/milestones.md`](docs/history/milestones.md) (history is text moved whole and no
longer kept up to date; the natural-body track's parts N1 to N9 are in `docs/history/natural-body-parts.md`). What has
already bitten is in [`docs/pitfalls.md`](docs/pitfalls.md), by area: read the areas a part touches before its plan (the entries every
part needs are at the end of this file).

**In short (29 November 2026, morning; the latest state is at the end of this paragraph):** M0 to M3 done (the owner's hand checks deferred); M4 in progress; R1 and R2 on, R3 built
behind switches at 0, R10 on to the automatic part of its gate; the audit done; in the fifth window, with the owner's decisions
delegated (`docs/recon/window5_plan.md`), the session's set switched on: the audit's authority rule after an attempt
(`getup.strict_release` 1, decision 79) with the fall from a crouch (`fall.crouch` 1, 83), the player's visible hands with fingers
(80, 81), the kick in the headset by Y (84), a take in the headset that puts the player back (86), the struggle when dragged (72);
the rest of the owner's open decisions confirmed or taken (46, 85, 58, 37, 30/31/33/34, the audit's candidates as 87); M4's grab
verbs in the suite (the yank, the pull along, three throws); the toes decided no (88); R4 begun: the fall decided by a pose (decision
11, on); R5's hand to the face after a moderate blow (89), both hands to a struck belly (90) and the curl after a strong one (91), on,
their jumps of C25 put right; a look at who struck (92) and a fallen body that watches the player (93), on; R4's step 2, a relaxed
tone while upright, built and kept at 0; R6's breath built at 0; after the owner's three sessions in the headset of 29 November
(`docs/testing.md`), a refused command felt as two pulses and `give_hand` taken from the floor at any moment (decision 94); the suite
230 of 231 (the pull along fails on purpose until R4; it expects the new behaviours to happen: the counts, the head's turn, the hands'
gaps, decision 79's pull), 68 unit tests, baseline `vr29_offer` (**since the afternoon's L1: 237 of 238, baseline `l1_front`, below**). **On 29 November (midday), with no code changed,** the body was
audited against a fuller list of what a living body does (71 rows: 24 met, 22 in part, 18 not), the owner looked at 57 films of it
and said what reads as alive (FR-56 to FR-61, decisions 95 to 105, criteria C41 to C51), and **the living body, L1 to L8, was
planned and placed before the rest of M4**: the breath of a lying body, the legs (a step from 30 N*s into the chest, a new baseline
and the owner's push table), the palm on the struck place, a struck part that moves in every state, the fall onto both hands, a
get-up without its starting jerk, the guard, the gate in the headset; the soft body (the first thing after L8, decision 106), the authority down and variation are put off.
**That afternoon the plan was read by someone who had not written it** (`docs/testing.md`, "The plan of the living body read by
someone who did not write it"; each of L1 to L7 ends with what was found): the owner's choices are in decisions 103 and 105 to
108 (the soft body after L8 and first there; the step before a person's delays; L4 in two halves, with L3 and with L6; history and
the decisions moved out of the plan files; L1 begins with films of what the owner has not yet seen).
**L1 was begun that afternoon:** twelve films of what the owner had not seen, one question each (decision 109: the falls at
furniture and a wall natural as they are; pain shown after a hard fall, hands on the tabletop, the knee that gives, FR-62 to
FR-64, placed in L2, L3, L5 and L6), and the breath switched on by the owner's yes on two films (decision 110: `behaviour.breath`
1 after 2.5 s, not the first film's 1.0, which cost first attempts and C19), and, the owner asking for a breath that shows on
the chest too, a pose of its own for a body whose front looks at the floor (decision 111: `behaviour.breath_front` 1,
`poses.breath_front`, the middle of the back rises; the suite 237 of 238, baseline `l1_front`). **L1 is done.**
**L2, the legs, was built that evening and switched on that night under the owner's delegation** (decisions 112 to 114;
`docs/testing.md`, "L2"; `docs/recon/window6_plan.md` has what waits for the owner's look): a blow of 30 N*s into the chest or
the upper back is stepped off with the foot off the floor 0.11 s after it, the other foot follows and the body stays where it
went (`balance.chosen_step`, `balance.follow_step`, `balance.straight_step_foot` 2: the owner's yes on the films of the chest and
the face); the stance is gathered after any stumble and not against a wall (`balance.regroup_always`); a leg struck below the
knee steps first (`balance.leg_step`); a knee struck from behind gives, and 70 N*s there fells the body (`reactions.knee_give`,
FR-64). Of the step after a push into the back the owner said "it should catch its balance with its feet": accepted as it is
and left to the soft legs (after L8). The suite 258 of 259, baseline `l2_legs`; the push matrix is judged by decision 96's table.
**L3, the hands at the struck place, was begun that night and nothing of it is on** (`docs/testing.md`, "L3"): the palm laid on
the struck place of a body that stays up, by the hand of the blow's side, for 2.5 s (`behaviour.palm_hold`, at 0: the head, the
back of the head, the belly and the groin). It needs flat hands (`Specs/physics/npc_body_palm.json`:
today's hand is a box 6.5 cm thick that cannot lie on anything), a change of the body with which six scenarios of 254 fail: the
owner's decision. Built too, at 0: the face held on the floor after a knockdown (`behaviour.knockdown_face`) and the palms over a
cover of a struck trunk, groin or leg (`behaviour.cover_palms`); ten films with the owner. Not built: the head's cover with the
elbows together, L4's half on the floor. Nine scenarios `palm_*` switch the palm on for themselves on the flat hands: the suite
267 of 268, baseline `l3_scripts` (30 November, 00:36: the flat hand weighs as today's hand, `"weighs_as"` in its spec, so that only
what a hand touches differs, `docs/testing.md`, "A flat hand that weighs as today's hand"; and a limb's blend keeps the way it
began, which took a step of 163 degrees from an upper arm's target; with the flat hands as the body, tried and taken back, the suite
and every table hold and one figure is over decision 15's bound, the known jump 439 to 457 N*m: the owner's, `docs/recon/window6_plan.md`, row 15).
**The same night, begun behind switches at 0 or as measures only** (`docs/testing.md`, the sections named): L4's half on the floor
(`control.blows`: a lying head struck from a side goes two thirds as far as a standing one's, which is the film the owner called not moving; `reactions.lying_flinch`); FR-62 (`behaviour.fall_hurt`: not an answer
to the falls at a wall); L5 (the sign of a fall as a measure, `control.fall.sign`; a first trial of the catching arms by tuning alone
with C14 to C17 within their limits on the scorecard's own blows and not beyond them; `fall.turn_side_fall`, `fall.ready`: tried, not
offered); L6's measure (`control.get_up.first_seconds`); nine scenarios that switch each of these on for themselves or hold the measures
(the suite 276 of 277, baseline `night_suite`); the suite's largest command jump traced to the start of a step in a tilted body and a
rule for it at 0 (`balance.step_ease_tilt_deg_per_s`: 352 N*m for 439, and 407 for 457 on the flat hands); a shove spread over a tenth of a
second counted whole for L2's step, at 0 (`balance.chosen_step_push`: the matrix of pushes over time then passes decision 96's row; the suite 278 of 279, baseline
`night_push`); L6's step 2 begun at 0 (`getup.start_order`: the get-up's start crossed part by part, a hand's 22 cm in the first 0.3 s for 33,
R2's gate held on six seeds; by a measure of the jerk itself made that morning, the largest change of a hand's velocity between two frames over the first 0.6 and 1.2 s,
that trial moves the jerk later more than it removes it, and the plan's own design, the gathering over 1.2 s with the clip's clock waiting,
`getup.ease_s` and `getup.start_order_s` 1.2, about halves it in the get-ups that begin by a clip, for 0.6 s more of every get-up and with ten
scenarios of the suite to put right before it can go on; nearly half of the stand's get-ups begin with a roll, twice as abrupt and hardly reached by either trial; the suite 280 of 281, baseline `night_gather`). Thirty-two rows wait for the owner: `docs/recon/window6_plan.md`, "For the
owner's look".
**On 30 November (morning) the owner went through the window's 32 rows** (decisions 115 to 146, `docs/PRD.md`, Status): on since then the tilted step's rule (`balance.step_ease_tilt_deg_per_s` 250, decision 130), the flat hands as the body (129) and the shove counted whole (`balance.chosen_step_push`, 144); the suite 280 of 281, the largest command jump 407 N*m, baseline `d144_push`; a new requirement, FR-65, the living hand. **L2's step of its own** (decision 123): the push into the back caught by quick feet, on since the owner's yes (decision 148), and two blows both seen (decision 149, baseline `d149_two`); one or two steps at 80 N*s (127, 128) left to the soft legs (150); the body upright soon after a step (152, baseline `d152_settle`), the kick under the knee to the soft legs (151); the lean from the ankles to the soft legs and the wall to L5's hands on surfaces (153); **the new body, FR-66 (decisions 154 to 156), built that afternoon as a trial** (`SandboxNPC70`, any tool on it with `SANDBOX_NPC=SandboxNPC70`; its tuning in `docs/recon/body70/tuning70.py`; the switch, `docs/recon/body70/switch.py`, waits for the owner's films, eleven edge scenarios put right and C25; `docs/PRD.md`, Status), then the rest of L3 in decision 140's order, FR-62 (141), L5's start (143), L6 with the roll's start (145).
**That evening the new body was switched on** (decision 160, after the owner's yes to its ten films, 158): the MetaHuman `SandboxNPC70`,
168 cm, `Specs/physics/npc_body.json` (the body before it kept as `npc_body_old.json`, `PA_SandboxNPCOld`; back by `git revert` of the
switch); the suite's edge scenarios put right one by one by what each shows (`docs/recon/body70/edge_fixes.py`), a step's re-aim in the air
bounded (`balance.reaim_max_cm_per_s`, C25 347 N·m); the suite 280 of 281, every table as before but the knockdowns, 7 of 8 (135 degrees,
the fall's tilt edge: FR-67's), baseline `d160_switch`. Next (decision 159): FR-67, an old man's effortful actions slowed and a lower
fall threshold, and FR-68, a green military uniform, each on the owner's yes on films; then the rest of L3.
**Both on by the owner's yes the same evening** (decision 163): the fall called at a pelvis tilt of 30 degrees, the get-up at 0.75 of
its pace, army olive clothes (the MetaHuman wardrobe's T-shirt and shorts, `Tools\metahuman-outfit.ps1`, a mesh that follows the
body with no physics); the suite 280 of 281, every table holds, the bootstrap 16 of 16, baseline `d163_fr67`. Next: the rest of L3.
**The rest of L3 built that evening, all of decision 140's order, nothing switched on** (decisions 164 to 169;
`docs/PRD.md`, Status): a palm held on its place by contact (the back of the head, the lying thigh, the jaws), the head's cover on the
floor with both palms on the back of the head (`behaviour.cover_head_palms`), the legs while the palms come on measured (no step across),
the palms a user of the arbiter, a foot and a fist at a lying body in the suite, the rest while palms hold and a lying arm that reaches
its face in time (`behaviour.palm_arm_damping_s`); six films wait for the owner (https://claude.ai/artifact/Cyqmh8f9TrLRzAdWK9EQvz); the
suite 286 of 287, baseline `l3r_read`. **L3 switched on by the owner's yes** (decision 170, baseline `l3_on`); **FR-62 on by the owner's yes**
(decisions 171 and 172: after a hard fall a palm on the side of the head that can be reached; the suite 290 of 291, baseline `fr62_on`).
**The seventh window (30 November to 1 December, night), under the owner's delegation, L5 to L7 switched on** (decisions 173 to 182;
`docs/recon/window7_plan.md`; the films wait for the owner's yes: https://claude.ai/artifact/FBTM4AihmcCx3Q9f7YBsdX): L5, the fall onto
the hands turned to the floor (decision 143's trials with the falls backward, the knockdown and the fall forward from a blow left as they are, `fall.plain_falls`, and
the head raised in a turned fall, `fall.turn_head`): on the scorecard the head strikes in none of the falls by hand or by blows (30% and
25% before), a hand first in 100% by hand and 71% by blows; a body struck toward a wall braces on it; to a side the second hand comes
with the trunk, not before it. L6: the get-up's start gathered part by part over 1.2 s (decision 175) and no roll within 30 degrees of the
back or the front (`getup.roll_side_deg` 60, decision 177): the jerk about halved, C21 4.7 s for 4.1. L7: the guard with both forearms
(decision 176), in a session with `-Perception` only. FR-63: a body bent over the tabletop straightens up from it, one lying on it gets off it (decisions 178 and 180,
`getup.over_surface`; 45 of 48 table falls at the first attempt for 32). At 0 with films: a smaller roll pose, L4's half while getting up
(`getup.hit_frees_part`), a hand aimed at a tabletop (`fall.catch_thing`). Not done: both hands before the trunk to a side. The
window's code read four times by someone who did not write it. An upright body on one foot at its clip's end has stood (decision 181) and a body its carry lifts is not taken for one held up (decision 182): the stand 150 of 150, 147 at the first attempt. The suite 301 of 302, baseline `w7_final`.
**On 1 December the owner answered the window's films** (decisions 183 to 191): L5 and L6 taken, and on since then `getup.lift_cap_share` 0.9, `getup.hit_frees_part` and `fall.catch_thing`; turned back by the owner's no, each by a commit of its own: FR-63's get-up from the table (178, 180: it has to lean on the tabletop with its hands) and L7's guard (176: a guard graded by the threat's distance is wanted); open: an arm's quick swing in the recovery after a blow toward a wall, a sway and moving knees in a body only to stand after a get-up, the roll's start. The suite 301 of 302, baseline `d191_thing`.
**L8, the owner's headset session (decisions 193 to 196):** "all ok but the get-ups"; on since then every roll onto the back by a
staged roll (`getup.roll_staged`, `roll_way` 2: 2.5 s, no jerk at its start) and the get-up 1.5 times slower (`getup.rate` 0.5); held and
pressed stands worse (134 and 122 for 149 and 138). The suite 301 of 302, baseline `d196_rate`.
**The clip's first-second twitch (decision 197):** the knees before the thighs in the gathering (`getup.start_knees_first`) and the trunk and
legs damped from the first frame (`getup.ease_damping_floor`), on by the owner's yes; the suite 301 of 302, baseline `d197_twitch`.
**A hit judged by the speed of what comes at the body (decisions 198, 199, 205, 206):** the staged roll's "knock on the floor" was a table
resting on the head (the static world never counts as a hit; decision 198 closed with no code); `reactions.hit_by_speed` on by the owner's
yes: a contact is a hit by the share a thing brought coming at the body (none at 0.5 m/s, all from 1.0, its velocity as the step began),
so a body that runs into a still hand is pressed, not struck; held by one hand 147 of 150 (136); the suite 301 of 302, baseline `d199_on`.
**The arm's swing at a wall (decisions 200, 207):** a catch begins while the body still stands only while the sign of the fall holds
(`fall.ready_catch_sign` 1, by the owner's yes); two scenarios moved, every table as before; baseline `d200_on`.
**After standing (decisions 201, 208):** the gathering step after a get-up kept (the owner: "now was better"), the two probes at 0;
`getup_one_foot_stands` switches the turned-down front roll and pace on for itself: do not film it as today's get-up.
**Decision 202 done, on by the owner's yes (decision 213):** a body over the tabletop gets up leaning on a palm laid flat on it,
pushing up in parts from the bottom up and stepping a foot under itself (`getup.table_palms`, `table_legs`, `table_step`; decisions
209 to 212 the owner's films on the way); 47 of 48 table falls at the first attempt for 38; the suite 302 of 303, baseline `d213_on`.
**Decision 203 on by the owner's yes (215):** a guard graded by the fist's distance (`perception.guard_graded`, a session with
`-Perception`); baseline `d215_on`; the headset's look is the owner's. **Decision 204 on by the owner's yes (217):** the breath of a body that sits slumped (`behaviour.breath_sit`: the shoulders, the chest and the head), baseline `d217_on`.
**The eighth window (1 to 2 December, night; decision 219, `docs/recon/window8_plan.md`), R4 worked through under the owner's delegation:** on, a kick at the leg from outside no longer turns the stance thigh's target over (`balance.leg_anatomic_hinge`, decision 222, every table figure for figure; baseline `w8_review`, the same hashes as the final `w8_final`) and the desktop's slap (Z) and push (X) (225); at 0, each with why: a person's relaxed arms and neck (`tone.relaxed_joints.*`, 220, and with a braced level as the kit for the owner's hand, 227), a body led by a pull (`balance.led_*`, 221), the upright assist given by the legs (`assist.internal_share`, `internal_hips`, 226: a sole answers some 90 N*m where the stagger's hold gives 150, so the next part of R4 is the steps themselves), the sweep of a loaded lower leg by the kick's sum (224) and by its speed (228: weak kicks stand, strong ones fell; decision 43 is the owner's); C12 on the owner's takes (223); the sweep table of C30, `Tools\kick-table.ps1` (`checks.ps1 -What kicks`). After that, what the stagger's hold on the pelvis is for: the blows (without it 31 of 40 blows of 80 N*s fall for 14), not the get-ups (the stand ends standing without it); eight levers tried to stand in for it, each at 0 with its figures (`balance.upright_*`, `follow_wait_tilt_deg_per_s`, `lean_hips_level`, `capture_spin_per_s`, `assist.stagger_hold_after_hit_s`), none does at 80 N*s; and without it the body cannot take its own step of 50 cm, no blow at all (`docs/recon/w8/lunges.py`: 7 of 8 fall), so R4's next piece begins with the long step (`docs/active-ragdoll.md`, R4; decision 229: nothing switched; the foot lifted once the centre of mass is over the stance foot, `balance.lift_by_com` at 0, catches no more long steps). The films wait for the owner: https://claude.ai/artifact/QMwwDRYSPpfTc1JzwHA264.
**On 2 December (morning) the owner answered them** (decisions 230 to 238): the sweep by the kick's speed on (`reactions.sweep_fell_from_mps` 5, 231);
**the stagger's hold stays** (237: without it the step is no good; R4 now works on what the eye sees with it, then on steps from recorded motion);
the head held steady in a step on (`reactions.head_steady_damping` 4, 238); the relaxed arms and neck and the led body said yes to, waiting for
the scenarios they flip; a punch at the head knocks down by the fist's speed (`reactions.knockdown_head_from_mps` 8, 239 and 240).
The suite 309 of 310, baseline `d240_on`.
**That evening the new head was switched on by the owner's yes on its films** ("it looks alike, move it onto the ragdoll"): the
freelancer's face on the MetaHuman, the copy `SandboxNPC70W`, with hair brows and the wardrobe's hair (`Hair_S_HairLoss`, silver
grey after the owner's photo), in every scenario (`docs/recon/head/switch.py`; back by `git revert` of the switch;
`SANDBOX_NPC=SandboxNPC70 SANDBOX_PHYSICS_ASSET=PA_SandboxNPC` shows the face before); every scenario's bodies hash as before,
the bones hash moved with the face's mesh; the suite 310 of 311, baseline `head_switch` (`docs/testing.md`, "Head replacement").
<!-- not-names: head_switch -->
A part is passed by the owner's yes on a film
of two halves, today's body and the new one; its figures only bound it (decision 104). What is on, what is at 0 and what waits for the owner: [`docs/PRD.md`,
Status](docs/PRD.md#status).

Everything is driven from the command line. Do not rely on the Unreal Editor GUI.

## Commands

Run from the repo root in PowerShell. Each script prints a one-line verdict first (`BUILD OK`,
`SCENARIO FAIL: ...`), returns a meaningful exit code and writes a JSON result under `Saved\`.

| Task | Command |
| --- | --- |
| Clean clone to verified build | `powershell -ExecutionPolicy Bypass -File Tools\bootstrap.ps1` |
| Compile | `powershell -ExecutionPolicy Bypass -File Tools\build.ps1` (`-Rebuild` a full build; every action with its own time in `Saved\Tools\build.json`) |
| Unit tests | `powershell -ExecutionPolicy Bypass -File Tools\test.ps1` |
| One scenario, headless | `powershell -ExecutionPolicy Bypass -File Tools\scenario.ps1 -Name drop_passive` |
| One scenario with a screenshot | add `-Shot` (renders offscreen, saves `final.png` next to the metrics); `-ShotAt "3.07,3.25"` adds pictures at those simulated times (`shot_3.070.png`) |
| Debug overlays in the pictures | add `-Overlay all` to a `-Shot` run or to `play.ps1` (or layers: `com,support,capture,joints,assist,contacts,state,hands`); in a session the V key, in any console `Sandbox.Overlay all\|off\|toggle\|<layers>` |
| One scenario in the headset | add `-VR` (headset on, SteamVR running; takes the scenario's duration in real time) |
| One scenario with other body tuning | add `-Tune "muscles.legs.stiffness_nm_per_rad=400,solver.position_iterations=32"`, or `-TuningDir <dir>` for another set of tuning files |
| All scenarios | `powershell -ExecutionPolicy Bypass -File Tools\suite.ps1` (eight engine processes take the scenarios from one queue; also holds the whole set to 2 cm of joint stretch and a 1.5 ms mean physics step, and prints the worst scenario of each; `-Long` adds the scenarios over 60 s, `stand_npc_10min`; `-Parallel 1` for physics step times nothing disturbed; `-Tune "name=value,..." -Label <name>` runs the whole suite against other values into `Saved\Suites\<name>`, leaving what baselines are made of alone) |
| A motion as a sheet of pictures over time | `powershell -ExecutionPolicy Bypass -File Tools\film.ps1 -Name hit_chest_200_falls -Times "3.1,3.2,3.3,3.4,3.5,3.7,4.0,5.0"` (`-Camera side\|front\|back\|quarter`, `-Events <file>`, `-Tune`; `Saved\Films\<name>\sheet.png`; `-Around 3.0 -Span 0.6 -Every 0.033` for a dense strip instead of `-Times`, `-Video` for an mp4 as well; several films in one call, rendered through one queue, up to four processes side by side: `-Name "a,b"` with the same settings, or `-Films <list.json>` each with its own) |
| Two videos side by side, the same camera and times, before and after a change | `powershell -ExecutionPolicy Bypass -File Tools\film-pair.ps1 -Name drag_lying_ankles_still -Around 1 -Span 6 -TuneB "behaviour.struggle=1" -LabelA "switch 0" -LabelB "switch 1"` (`-File`, `-TuneA`, `-Camera`, `-Every`, `-Overlay`; `-Tag` for a pair a decision or a page names, or the next pair of the scenario writes over it; the scenario runs to its end whatever its `end_when_standing_s`; `Saved\Films\<tag>\pair.mp4`, each side's film in `<tag>_a` and `<tag>_b`; `docs/active-ragdoll.md`, section 9) |
| What a recorded clip asks of the body, as a sheet of pictures | `powershell -ExecutionPolicy Bypass -File Tools\clip-film.ps1 -Clip M_ragdoll_getup_stand_B -ClipTimes "0,0.4,0.8,1.2,1.6,2.0,2.5" -Carry -RaiseCm 60` (the body hangs by its welded pelvis and is asked for the clip's pose at each time; `-Carry` moves the pelvis as the clip does; several clips separated by commas; `Saved\Films\clip_<name>\sheet.png`) |
| Keep the suite's results, or see what changed since | `powershell -ExecutionPolicy Bypass -File Tools\baseline.ps1 -Save <name>` before a change, `-Compare <name>` after it (or `suite.ps1 -SaveBaseline <name>` and `-Baseline <name>`): which scenarios have other hashes, and what moved in them; `-SaveRuns <folder> -Name <name>` and `-CompareRuns <folder> -Name <name>` the same for any tool's runs (a matrix's, a stand's, the three seeds'), run by run by both hashes |
| A pool of engine processes that wait for jobs | `powershell -ExecutionPolicy Bypass -File Tools\pool.ps1 -Start` (`-Processes 8`, `-IdleS 600`; `-Stop`, `-Status`): every tool's headless runs then go to it without the engine's start (on 28 November, with 174 scenarios: one scenario 2.6 s instead of 7, the suite 48 s instead of 57), until it has waited `-IdleS` with nothing to do; a build, `gen-assets.ps1`, `bake-lighting.ps1`, `bench.ps1` and a run in the headset stop it first; `SANDBOX_NO_POOL=1` ignores it (`docs/fast-checks.md`, SP-4) |
| Several tools of runs through one queue | `powershell -ExecutionPolicy Bypass -File Tools\checks.ps1 -What suite,matrix,knockdowns,stand,seeds` (also `compliance`, `natural`, `natural_quick`, `grabs`, `kicks` (the sweep table), and `links`, the documents' check, which needs no engine; eight engine processes, the longest jobs first whichever tool planned them, each tool's rounds; `-Tune "..." -Label <name>` puts every tool's runs under the label and leaves the usual folders alone; each tool's verdict, `Saved\Checks\<label>\checks.json`; `docs/fast-checks.md`, SP-3) |
| How long the checks and runs take, or every tool's hashes | `powershell -ExecutionPolicy Bypass -File Tools\bench.ps1 -Label <name>` (three passes over the table of `docs/fast-checks.md`, section 3, medians in `Saved\Bench\<name>.json`; `-Builds` the three builds of decision 8, `-Full` a bootstrap, `-Against <name>` that measurement beside; it refuses while another engine process runs or under 18 GB free; about 15 minutes). `-Hashes`: every tool that runs scenarios once with its defaults, every run's hashes and every verdict kept; `-Hashes -Against <name>` holds them run by run (about 16 minutes): what a change to the queue, the start or the tools is held to |
| Scenarios over a set of tuning values | `powershell -ExecutionPolicy Bypass -File Tools\sweep.ps1 -Name legs -Scenarios "stand_npc,hit_head_30_stands" -Vary "muscles.legs.stiffness_nm_per_rad=400,800;muscles.legs.damping_s=0.03,0.06"` (every combination, or `-OneAtATime`; `-Sets "|a=1|a=2,b=3"` instead: sets of values changed together, an empty set the files as they are; `-Metrics` chooses the columns; a verdict line a run with its hashes, then the table, in `Saved\Sweeps\<name>`) |
| Push matrix (160 pushes, outcome by the owner's table: M3's with decision 96's row of 30 N*s, a push into the upper trunk stepped off) | `powershell -ExecutionPolicy Bypass -File Tools\push-matrix.ps1` (`-PushSeconds 0.1` for pushes instead of blows, `-Tune` to try values, `-Impulses "30" -Enforce "30"` for one row, `-Rules m3` for M3's own table, the body before L2, `-Rules m2` for the old gate; a step is a foot carried 10 cm or more, `-StepMinCm`, and shorter hops are reported as shuffles); against a baseline: `Tools\baseline.ps1 -CompareMatrix <name>` |
| The stand of 50 falls and get-ups (the criterion of M3 part 6: 90% end standing) | `powershell -ExecutionPolicy Bypass -File Tools\getup-stand.ps1` (26 falls on the bare floor, 8 each near a wall, the table and the chair; `-Seed 2` for other falls, `-Only "table,chair"`, `-Tune`, `-TuningDir` (for what `-Tune` cannot give, a clip's path), `-Film failed` for a sheet of pictures of every fall that does not end standing, `-Film "36,42"` of those trials; `-PressN 300` presses every fallen body down for 20 s and counts those that stood under it; `-PropsFile Tools\stand_furniture_props.json -Only floor -Floor 50` puts movable furniture around every fall on the bare floor; `-HoldHands 1` or `2` has that many hands take hold of the chest of every fallen body for 15 s, with the grab on, and counts the grips that came off and the bodies that pulled free and stood in that time; a trial ends once its body has stood for 3 s, `-StopStandingS 0` runs each for the whole 40 s; the places are worked out from where the room spec has the table and the chair; `-Near 70`: a viewer walks to 70 cm of every fallen pelvis at 5 s, stays 8 s and goes, and the stand counts the attempts begun afraid with it near, those turned back and how they came down, R10's C33 (`behaviour.fear` and `behaviour.stay_down` are on in the files); with `-Near`,
`-CommandAtS 3` tells every body `get_up` 3 s after the viewer came and counts the answers and the time to the first motion, C39
(`behaviour.commands` on); the stand's `-Seed` is every trial's `"seed"`) |
| The stand on three seeds side by side, one line a seed | `powershell -ExecutionPolicy Bypass -File Tools\getup-seeds.ps1 -Label <name>` (`-Tune`, `-TuningDir`, `-Seeds "1,2,3"`, `-PressN`, `-HoldHands`, `-Only`, `-StopStandingS`, `-FurnitureRoom`; three engine processes a stand, nine in all, `-Parallel`; results in `Saved\Matrix\getup_seeds\<name>`; a line of R2's gate over all seeds: C19's attempts given up and longest pose held, C27 in the median and by clip; each seed's time from the first attempt to standing and the authority by direction) |
| Friction between the lying body and the floor, by experiment | `powershell -ExecutionPolicy Bypass -File Tools\surface-friction.ps1` (knocks the body down and drags it by the pelvis with `-ForceN 800` for `-PushS 1.0`; the friction from its acceleration; `-Tune` to try values) |
| Knockdowns from 8 directions, judged by the fall's criteria | `powershell -ExecutionPolicy Bypass -File Tools\knockdowns.ps1` (a blow of 200 N*s on the chest from each; `-Impulses "200,300" -Bodies "spine_04,head"` for harder ones and the head, `-Tune`, `-CVars`, `-Film` for a sheet of pictures of every fall; `-ByHand` fells it with two fists that go through the chest at 4 m/s instead) |
| One generated scenario file | `powershell -ExecutionPolicy Bypass -File Tools\scenario.ps1 -File <path.json>` |
| Interactive session (a window, for a person) | `powershell -ExecutionPolicy Bypass -File Tools\play.ps1` (`-Name <scenario>` opens that scenario's scene; keys are on the screen; the grab is on; `-Perception` lets the body see the hands, the foot and the things and switches on its gaze, anticipation and guard (N5), for that session only; `-Grab` switches the grab on for the session: G holds the hands open, and a hand that closes on the body holds it) |
| Self-test of the session, no window | `powershell -ExecutionPolicy Bypass -File Tools\play.ps1 -Smoke` (`-Smoke -Shot` renders it and saves `final.png`) |
| The grab in a session without a person | `powershell -ExecutionPolicy Bypass -File Tools\play.ps1 -Demo -Grab` (the grab switched on: the right hand opens, reaches into the chest and takes hold; the character is put back while it is held; the hand takes hold of the new one, pulls and lets go; a step of the bootstrap) |
| The headset's movement in the room with the table, without a person | `powershell -ExecutionPolicy Bypass -File Tools\play.ps1 -Demo -Walk -Room` (the made-up headset on `Tools\walk_room.json`: the stick inside its dead zone and just past it, into a wall and along it, two snap turns at the wall, into the table and along it, a hand that takes hold of the chest while the stick walks back, a new take with both fists raised while the stick walks to where the character stood; ten checks, `PLAY WALK OK`; about 25 s) |
| Record the hands of a session | `powershell -ExecutionPolicy Bypass -File Tools\play.ps1 -Record <name>` (from the first frame; the K key ends a recording and starts the next; `Saved\Recordings\<name>\`: the recording, a scenario that replays it, what the session saw; a name an earlier session took is not written over: the session records as `<name>_b`, `_c` and says so) |
| The session in the headset | `powershell -ExecutionPolicy Bypass -File Tools\play.ps1 -VR` (headset on, SteamVR running, controllers awake; the hands follow the controllers, the player's head is put 80 cm in front of the NPC, the right stick walks the player's body (a capsule the hands pass through), the left stick snap-turns 30 degrees, the view darkens as the eyes come near the NPC or the furniture; a new take (both fists, grips closed, 10 cm or more above the eyes for 1 s, `tools.headset.new_take_raise_cm`) puts the player back there, the view black and clearing over 0.3 s; Escape in the window ends it; the left controller's Y kicks at what the head looks at (`tools.headset.kick`, decision 84); A tells the body `get_up`, B `stop`, X
`give_hand` (a body that lies offers a hand), and the controller buzzes once for a command taken, twice for one refused; with `-Record <name>` as on the desktop; `-Seconds 180` ends it by itself and keeps the recording; afterwards it prints what was tracked, which controller keys arrived and how many frames a second went by; it refuses to start, `PLAY ERROR`, unless SteamVR's server and compositor are up and ready, `Get-HeadsetBlocker`; with SteamVR ready and no headset it ends after about 40 s with `PLAY ERROR`) |
| A session's hands recorded and replayed, held against each other | `powershell -ExecutionPolicy Bypass -File Tools\record-replay.ps1` (a session without a person uses the hands alone, `play.ps1 -Demo`; `-Perception` a session that sees, `demo_seeing`; `-Recorded <name>` for a recording a person made; `-Twice` also wants two replays with the same hashes; `-Takes` runs a session of three takes, `play.ps1 -Demo -Takes`, and holds each take's replay against it; `-Walk` runs the headset's way with a made-up headset, `play.ps1 -Demo -Walk`: the head put at arm's length, the stick walks the player's body into the NPC and along it, two snap turns, the stick walks away, the three face buttons pressed, nine checks, and the replay held to its first contacts (a shove is not replayed to the end); `-PelvisCm`, `-ImpulsePct`, `-Frames` are the limits; `-Tune` the session and its replay with other values) |
| What is in recordings of a person's hands | `powershell -ExecutionPolicy Bypass -File Tools\recording-report.ps1 -Name "takes*"` (every recording under `Saved\Recordings` that matches is replayed and read: how fast each hand's target went, how often its grip closed, what each hand delivered and to which bones, every hit the body told of with the hand's speed as it arrived and the largest contact force, what the body did, and whether the replay ends as the session did; `-Tune` replays with other values; `Saved\Reports\<name>\report.json`) |
| Grabs on seven bodies, pulled five ways at three speeds, judged by the grab's criteria | `powershell -ExecutionPolicy Bypass -File Tools\grab-pulls.ps1` (`-Bodies "lowerarm_l,head"`, `-Speeds "1,2,4"`, `-Directions "left,front,up"`, `-DistanceCm`, `-HoldS`, `-Tune`; where each body's surface is, it measures first with a hand of 20 N; a row a pull: what the body did, what the grip did, the joint's force, the stretch of the grab and of the body's joints; `Saved\Matrix\grab_pulls`; the pull table, decision 85: a `PULL TABLE` line with each pull's outcome named as the push matrix's, C29's rule, no fall along the floor at `-AlongMaxMps` 1 m/s, and C28's fast row, judged only with `-Enforce`) |
| The sweep table (C30): kicks of the player's foot at the leg, at the lower leg and the knee, from four sides at three speeds | `powershell -ExecutionPolicy Bypass -File Tools\kick-table.ps1` (`-Speeds "4,7,10"`, `-Heights "28,47"`, `-Ways "front,back,outside,inside"`, `-ThroughCm`, `-Tune`, `-Out`; the `SWEEP TABLE` line by speed: how many stood, stepped and fell, and the largest command jump; judges no outcome, decision 43; `Saved\Matrix\kick_table`; about 13 s) |
| The scorecard of the natural body: a row a criterion of `docs/natural-body.md` | `powershell -ExecutionPolicy Bypass -File Tools\natural.ps1 -Label <name>` (`-Baseline before_track` prints that report's figures beside this one's, `-Quick` leaves out the stand of 150 falls, `-Tune`, `-NoPrior`; reports and judges nothing; `Saved\Natural\<label>\report.json`; C25 is read from the latest suite) |
| How far a steady push moves the standing body | `powershell -ExecutionPolicy Bypass -File Tools\compliance.ps1` (20 and 60 N for 1.5 s on eight bodies from the front, the back and a side; `-Bodies`, `-Forces`, `-Ways`, `-Tune`, `-Idle`; `Saved\Matrix\compliance`) |
| The database of recorded poses for `metrics.pose_prior` | `powershell -ExecutionPolicy Bypass -File Tools\pose-prior.ps1 -Build` (from the clips `Specs/pose_prior.json` lists, copied from Epic's sample by `fetch-sample-anims.ps1 -PosePrior`; not committed; without `-Build` says whether it is there and current) |
| How far a hand lags behind its target | `powershell -ExecutionPolicy Bypass -File Tools\swing-lag.ps1` (scripted swings that peak at `-Speeds "2,4,6,8"` over `-DistanceCm 60`, each with the target's velocity given exactly, as the difference of two poses, as the headset's runtime gives it and not at all; `-Recording <file> -FromS 26 -ToS 61` adds a person's recording replayed three ways; `-Tune` for other hands; 35 s with a recording) |
| Run-to-run deviation | `powershell -ExecutionPolicy Bypass -File Tools\repeatability.ps1 -Name drop_passive -IncludeRendered` |
| Compare two runs | `powershell -ExecutionPolicy Bypass -File Tools\compare-runs.ps1 -A <dir> -B <dir>` |
| Regenerate assets from specs | `powershell -ExecutionPolicy Bypass -File Tools\gen-assets.ps1` (`-Force` also rebuilds up-to-date maps) |
| Bake a map's lighting | `powershell -ExecutionPolicy Bypass -File Tools\bake-lighting.ps1 [-Quality Preview] [-Force]` |
| Dress a MetaHuman in the wardrobe's garment and colour it (FR-68) | `powershell -ExecutionPolicy Bypass -File Tools\metahuman-outfit.ps1 -Name SandboxNPC70 -DressDefault` (no network; `-Name <copy> -From SandboxNPC70 -Steps copy,dress,build` for a trial on a copy; `-ColorOnly` sets the colour again, `-Colors` JSON of linear colours, `-GroomScalars` the brows' colour; `-Slot Eyebrows` with a brow's `-Item` dresses hair brows, `-Slot Hair` with a haircut's the hair (the copy's: `WI_Hair_S_HairLoss`, silver grey by `-GroomScalars`' default, after the owner's photo); from Git Bash with `MSYS_NO_PATHCONV=1`; the clothes are `/Game/MetaHumans/<name>/Clothing/<name>_Outfits`, a third mesh in `attached_meshes`) |
| Replace a MetaHuman's face with a head of any topology (a copy of the character; no network but the rig) | `powershell -ExecutionPolicy Bypass -File Tools\metahuman-head.ps1 -Name SandboxNPC70W -From SandboxNPC70 -Steps copy,template,unrig,export -WrapDir Saved\Reference\Head_Stage02\work\wrap` (the MetaHuman's skin wrapped onto the head in Blender first, `Tools\python\head_wrap.py`, its lids put right by `Tools\python\head_lids.py`; then `Tools\metahuman.ps1 -Name <copy> -Steps rig,build`; the skin's textures baked onto the face's UVs by `Tools\python\head_bake.py` and set by `-Steps skin -SkinDir <dir>`, then `-Steps build -Quality HIGH` again and `metahuman-outfit.ps1 -ColorOnly`; `-Steps texout` writes the built textures and face mesh to disk; `Tools\python\head_likeness.py` draws the delivery and a built face side by side in clay; `docs/testing.md`, "Head replacement") |
| A haircut grown as strands on a face and bound to it (not the copy's hair since the owner's photo: the wardrobe's, above) | `powershell -ExecutionPolicy Bypass -File Tools\hair.ps1 -Name SandboxNPC70W -Spec Specs\hair\balding_short.json -Preview` (Blender grows the strands by the spec's zones on the face `metahuman-head.ps1 -Steps texout` wrote, `Tools\python\hair_groom.py`; the editor imports the groom, its material and its binding to the face, `Tools\python\hair_import.py`, under `/Game/HeadImport/<name>/Hair`; `-Steps import` again after every build of the face; a run with `SANDBOX_NPC=<name>` draws it; `HAIR OK` with the density reached by zone; `docs/testing.md`, "Head replacement") |
| Create, rig and assemble the MetaHuman | `powershell -ExecutionPolicy Bypass -File Tools\metahuman.ps1` (cloud steps need an Epic sign-in; see `docs/pitfalls.md`, assets) |
| Clear the runs under `Saved\` older than a day | `powershell -ExecutionPolicy Bypass -File Tools\clean-saved.ps1` (the entries of `Saved\Matrix`, `Films`, `Sweeps`, `Suites`, `Checks`, `Recon` and `Natural`, and the labels of `Saved\Matrix\getup_seeds`; never `Baselines`, `Recordings`, `PosePrior`, `Backups`, `Bench`, `Scenarios`, `Tools`; `-Hours 12`, `-Keep "Films\l7_*"` for what stays whatever its age, `-DryRun` lists what would go; stops the pool and refuses while another engine process runs; `CLEAN OK`, `Saved\Tools\clean.json`) |
| Links, anchors and names in the documents | `powershell -ExecutionPolicy Bypass -File Tools\check-links.ps1` (every markdown link and its anchor, every path in backquotes to a repo file, every scenario name, tuning name and script parameter a `.md` names; `-Paths` for some files only; `LINKS OK` or `LINKS FAIL: ...`, `Saved\Tools\links.json`) |

Typical times on the reference machine (stage 1 of `docs/fast-checks.md` on 27 November, SP-6 on 28 November; without the pool): a
build after an edit of the controller's `.cpp` 10 s, of its header 24 s, a full build 103 s, one scenario 7 s (the 10-minute stand
scenario 60 s), unit tests 8 s, the whole suite 74 s (220 scenarios, 28 November; 53 s with 154 on 27 November; 110 s with 308 on 2 December, `Saved\Bench\w8_bench`: build, tests and suite after a `.cpp` edit 130 s, the stand on three seeds 90 s, the scorecard `-Quick` 38 s), build, tests and suite after a `.cpp` edit 73 s (with 154), the scorecard
96 s (`-Quick` 36 s), the compliance table 18 s, the pose database 35 s, a record and replay 15 s (three takes 33 s, the walk with
a made-up headset 23 s), a report on a 72 s recording 14 s, the hand's lag on four speeds 13 s, the push matrix 43 s (one row of
40: 11 s), the knockdowns 12 s, the grab's 93 pulls 45 s, the stand of 50 falls 34 s (three seeds side by side, nine processes, 78
s), 4 scenarios times 3 sets in one sweep 15 s, regenerating the physics asset 10 s, a film of 12 pictures 10 s (two in one call
11 s, a film pair 16 s), the session's self-test 7 s (its grab demo 7 s), seven tools of runs as one check set 218 s, the whole
bootstrap 212 s (16 steps, the documents' check among them, 28 November after the audit; 153 s with 15 the same morning). An engine process starts in about 3.5 s (without the Zen server and the platform check) against 2 s of
physics in a scenario, which is why runs share processes; `SANDBOX_SEPARATE_PROCESSES=1` goes back to one process per run.

The loop: edit, `build.ps1`, `test.ps1`, `suite.ps1`, read the JSON, repeat. A task is done when its
scenarios pass, not when the code compiles. For anything visual, run a scenario with `-Shot` and look at the PNG.

No loops over tools that start the engine (each start costs seconds that one call pays once): several runs go through one
`sweep.ps1` (`-Sets` for values changed together), several films through one `film.ps1` (`-Name "a,b"`, `-Films`), several tools
through one `checks.ps1`, which replaces the batteries of `Saved\Recon` that ran tools one after another.

**At the end of every autonomous session (a night or a window under the owner's delegation), run `Tools\clean-saved.ps1`** after
the last commit, once no run is under way. `Saved\` grew to 505 GB of old runs by 1 December 2026 and left 8 GB free on the disk.
Anything older than a day that a page or the owner's look still needs from the disk (films not yet published) goes in `-Keep`.

Before a change to the body or its controller, take a baseline (`suite.ps1 -SaveBaseline <name>`); after
it, `suite.ps1 -Baseline <name>` names every scenario whose hashes moved. Scenarios the change should not
touch must not be in that list, and the ones that are get explained in the part's report.

## Layout

| Path | Holds |
| --- | --- |
| `Source/SandboxCore` | Shared services: log category `LogSandbox`, JSON helpers, `FSandboxParamStore` (tuning files, overrides, hot reload, the `Sandbox.Tune*` console commands), `FSandboxChance` (chance with a seed, one stream a purpose; seed 0 draws nothing; R10). Depends on no other Sandbox module. |
| `Source/SandboxBody` | The simulated body: `ASandboxRagdollActor`, `USandboxBodyController` (muscles, balance assist and the states Standing, Flinch, Stagger, Falling, Lying and GetUp; it tells whoever listens of every hit and change of state, `OnBodyEvent`, which a run lists under `control.events`, and of a grab and its release, which it does not feel and is told of by the run or the session, `TellHolds`; the sense of balance, `GetBalance` and `MeasureBalance`: standing feet, support polygon, capture point; the decision on it, `IsStepNeeded`; `FollowSupport` moves the assist's anchors with the feet; `UpdateStrategies` turns the leg targets (ankle, hip, lean into a held push); L2's legs: a step chosen by a blow into the upper trunk while none is needed (`ChosenStepPlace`, the pending step of `UpdateStep`, `PlanStep`'s least move), the other foot's follow (`UpdateFollow`, `RequestRegroupStep`), a regrouping step that gives way to a needed one and is not asked of a body that a wall or a push holds (`IsPushedOrHeld`), a knee that gives (`KneeGiveScale`); `StartGetUp` and `UpdateGetUp` get a lying body up by a recorded clip (the state GetUp: a body on its side rolls by its own muscles first, `UpdateRoll`; the clip, its start and where it is laid chosen by the motion library's matcher, fitted to the surface and the floor; led, the only get-up since R2's rest: the clip runs at its pace and stops only while the muscles come up, for a press that holds the body down, and at its end until the body is upright on both feet (given up after `getup.stall_s`), and `FSandboxCarry` pulls every body toward it; a get-up whose carry cannot be made is given up and the body stays down; `UpdateDrag` gives an attempt up when two hands drag the body, `UpdateHeldArms` makes a held arm yield or pull in; every attempt given up goes through `GiveUpGetUp` with a kind, `ESandboxGiveUp`, and `CanBeginGetUp` says what holds a get-up back); `ApplySurface` gives the bodies their friction and restitution (`surface.*`); `FeelFrame` splits what is felt into hit and pressure; `GetControlView` hands its targets to overlays), `FSandboxBodyTuning` (the body's tuning values by name, read from the store, poses among them), `FSandboxBodyProbe` (measurements: the support polygon, the capture point, energy, penetration into the world and into itself), `USandboxAnimInstance` (the target pose the muscles hold: a base pose blended from one to the next, turns added on top such as the flinch's; a native instance with its own proxy, no Animation Blueprint), `FSandboxPoseRig` (joint angles of a pose to bone rotations, on the axes of the physics asset's joints), `FSandboxIdleMotion` (the motion of a recorded idle clip, as each bone's turn from the clip's first frame, added to the pose of a standing body), `FSandboxClipPose` (a recorded clip made for another skeleton as target poses for the body's joints: each body turned, in the space of the whole body, by what the clip's bone is turned from its own reference pose, arms and legs pointed where the clip's point, every joint kept within its range; laid over the base pose by the animation instance's layer, `USandboxBodyController::SetClipPose`), `FSandboxMotionStats` (arithmetic on recorded motion: spread, period, a drive's torque), `FSandboxPosePrior` (a database of recorded poses and the likeness of a pose to them), `FSandboxMotionLibrary` (the clips a body may get up by, from `Specs/motion_library.json`, each also read as its mirror image, with what the matcher compares at every key and the contacts it makes with its floor; R2's step 8), `FSandboxMotionMatcher` (the lying body against the first second of each get-up: a weighted fit of the turn about the vertical and the shift, then the places' and the lean's distance; pure arithmetic; `getup.match_*`), `FSandboxCarry` (the authority of a reference over the body: one capped spring from the world on every body toward where a clip has it, per kg of the body, never downward, made when first needed; the led get-up, `getup.carry_*`), `FSandboxLimbTarget` (two-bone placement of a leg or an arm in the animation instance; asked for by `USandboxBodyController::SetFootTarget` for a foot and its private `PlaceArm` for a hand), `FSandboxWeightTorques` (N2's torques that carry the weight beyond each joint; built, its shares at 0), `FSandboxFingerRig` (N8 B's finger poses; `poses.fingers.weight` 1 since decision 53), the body's perception (`TellSeen` with `FSandboxSeen`, `UpdatePerception`, `FSandboxPerceptionView`: what it sees, a threat, the gaze, anticipation and the guard, N5; on in a session with `-Perception`), R3's fall in the controller (`SenseFall`, `UpdateFallBlend`, `UpdateFallAim`; `fall.*`, at 0 but `fall.crouch`), R10's behaviours in the controller (`UpdateFear`, `UpdateStayDown`, the covers, `UpdateOffer`, `UpdateStruggle`, a command by `TellCommand`; `behaviour.*`), L3's palm in the controller, at 0 (`UpdatePalm`: a palm laid on a place of the body's own surface, with the animation instance's end aim of an arm's placement, `SetLimbEndAim`; used by `UpdateFaceHold`, `UpdateBellyHold`, `UpdateKnockdownFace` and `UpdateCoverPalms`; `behaviour.palm_*`, `knockdown_face`, `cover_palms`), and `FSandboxLimbClaims` (the arbiter of limbs: which of the users that place limbs over the pose holds each limb, by priority, with a blend; R10's step 3). |
| `Source/SandboxInteraction` | The player side. `USandboxEffectorComponent` (a hand, or a kicking foot, which is the same with other tuning and no grip: a sphere with mass, a fist or open by its target's grip; the open hand is shown as a plate and, with `effectors.hand.palm_collides`, is a second body, `USandboxPalmComponent`, that takes the ball's place while the hand is open; with `effectors.hand.mesh` a hand is seen as the engine's XR mannequin's hand, `Content/XRMannequins` copied by `Tools\fetch-stock-content.ps1`, without collision, its fingers posed from the grip by `FSandboxHandRig`, the fingers' arithmetic on the mesh's bones, and closed around a held body with `mesh_wrap`; ask the hand through `GetHandTransform`, `GetHandVelocity`, `GetProbe`, not the component) held by `FSandboxWorldSpring` (spring with a force cap to a moving world point); `ASandboxEffectorRig` (the hands plus an `ISandboxTargetSource`: desktop, scripted, recorded, tracked; it can keep the targets of every stepped frame, `SetRecording`); `FSandboxTargetRecording` (what the hands were asked for, frame after frame, as a text file) and `FSandboxRecordedTargetSource` (plays one back frame for frame); `FSandboxTrackedTargetSource` (the hands of a player in a headset, as arithmetic on what an `ISandboxControllerTracker` says of each controller) and `FSandboxXRControllers` (that interface answered by the engine's XR system: the only file that knows of a headset); `FSandboxGrabJoint` (a grab: a joint that keeps a hand's own point and another simulated body together, free to turn; the hand takes hold with it when its grip closes within reach of a body, `effectors.hand.grab`, and passes simulated bodies while it holds); `FSandboxDragHandle`; `ASandboxPawn` (free camera, tools, time control, the kick and the open hands of the desktop, input made in C++; in a headset the origin of the play space, with the camera under it as the head, moved by the sticks, and the player's body, the effector `body`: an upright capsule of its own object type, `PlayerBody`, that the hands and feet pass through); `FSandboxLocomotion` (the headset's movement as arithmetic: the right stick, the snap turn about the head, where the player's body is to be and when what presses it back stops the stick; FR-42); `ASandboxPlayerController`, `ASandboxHUD`, `ASandboxGameMode`; `FSandboxInteractionTuning`. |
| `Source/SandboxScenario` | `UScenarioBatchSubsystem` (the job queue: one engine process runs many scenarios, each in a fresh world, with its own `run.log`, after a warm-up run; `-ScenarioQueue=<dir>`; with `-ScenarioKeep=<file>` the assets that file lists are loaded after the warm-up and kept for the process's life, `Tools\batch_keep.json`, SP-6; `SANDBOX_KEEP_ASSETS=0` without), `UScenarioRunnerSubsystem` (also measures the hands from outside: penetration, tunnelling, what a strike moved, and every frame each hand's gap to its target, written to `hands.csv`; and for the body, every frame: balance, energy, rest after a fall, penetration, written to `series.csv`), `FScenarioSpec`, `FScenarioStage` (builds a scenario's scene, its things with mass among it: `"props"`, boxes that simulate, `SpawnProps`; a thing of several boxes is one `USandboxPropComponent`), `FSandboxAuthorityTally` (what the world gave the body, by state, body and direction: `control.authority`), `USandboxPlaySubsystem` (the interactive session, `-Play=`; the only place where pawn and character meet in code; `FSandboxStandInHeadset`, a made-up headset for its session without a person, `-PlayDemoWalk`), `USandboxOverlaySubsystem` (debug overlays, `Sandbox.Overlay`; here because it needs both the character and the hands), `FNaturalMeasures` (how natural the motion is, frame by frame, read only; the runner calls it), automation tests. |
| `Source/SandboxEditor` | Editor-only `GenerateAssets` commandlet; `FPhysicsAssetGenerator` builds physics assets from specs, joints from their anatomy (`ComputeJointFrames`); `FRoomGenerator` builds room maps from specs. |
| `Specs/` | Text specs for generated assets (physics assets, room maps with their furniture); format in `Specs/README.md`. |
| `Scenarios/` | Scenario JSON files; format in `Scenarios/README.md`. |
| `Recordings/` | Recordings of a session's hands that scenarios replay (`"recording"` in a scenario file); new ones are written under `Saved\Recordings` and copied here to be kept. |
| `Tools/` | The CLI scripts above. `common.ps1` holds shared helpers (`Invoke-ScenarioBatch` hands scenario runs to a queue that several engine processes empty, for the suite, the push matrix, sweeps and the other tables; a single `scenario.ps1` run builds a queue of one of its own, `New-ScenarioQueue`; a run's own log is `run.log`, the process's `process.log`). |
| `Config/` | Engine and game settings. Physics timing lives in `DefaultEngine.ini`. |
| `Config/Tuning/` | Every tunable number, as JSON: `body.json` (the character), `poses.json` (its poses, as joint angles), `effectors.json` (the hands and the foot), `tools.json` (the desktop tools and the headset); names, units and ways to change them in its `README.md`. |
| `docs/` | `PRD.md` (plan), `fast-checks.md` (faster checks and runs, decided and audited on 27 November 2026: where the time of a run goes, requirements SP-0 to SP-12 in three stages, the owner's decisions 1 to 13, the audit's corrections; stage 1, SP-0 to SP-3, as built in section 11, stage 2's SP-6 and SP-4 in
section 12), `active-ragdoll.md` (the second architecture of the active ragdoll, proposed on 26 November 2026: the audit, seven causes, what Euphoria and Epic's sample do, the design with its authority, FR-33 to FR-41, parts R1 to R10, the decisions in `decisions.md` since 29 November (section 10 points there); **section 8 is the one order of work of the project**, with where each part of the natural-body track went and, since 29 November 2026, the living body's parts L1 to L8 with where each open piece of R3 to R9 went), `natural-body.md` (the natural-body track, proposed on 25 November 2026: what "natural" means in 26 criteria with human reference figures, and, in `docs/history/natural-body-parts.md` since 29 November, its parts N1 to N9 with their design, scenarios, steps and how each ended; N1 is done, N8 A's head is the default body, four of N2's jump repairs are on, the rest is behind switches that are off; its order of work is replaced by the R parts), `decisions.md` (every decision of the owner: the register, 1 to 114 on 29 November 2026, moved whole that day from section 10 of `active-ragdoll.md`, and the natural-body track's own fifteen; a new decision is a new row there), `history/` (text moved whole and no longer kept up to date: `docs/history/milestones.md`, how M2, M3 and R2, R3 and R10 were built, from `PRD.md`; `docs/history/natural-body-parts.md`), `testing.md` (repeatability policy, how the journal is kept, and measurements), `pitfalls.md` (what has already bitten, by area), `recon/` (an archive, not edited: the plans, patches and scripts the journal cites as `Saved\Recon`, kept since 26 November 2026 as the record of how a part was done, never as the current plan). |

## Rules

- **Module dependencies.** `SandboxBody` and `SandboxInteraction` must not depend on each other; they meet
  only as rigid bodies in the physics world. Both may depend on `SandboxCore`. `SandboxScenario` may depend
  on all of them; nothing depends on it.
- **No Blueprint logic, no Animation Blueprints.** Gameplay, input and animation logic are C++.
- **Text is the source of truth.** Never hand-edit `.uasset` or `.umap` files. Generated assets come from
  `Specs/` through the `GenerateAssets` commandlet; imported art is imported by script.
- **Tuning values live in `Config/Tuning`, not in code.** A new tunable number gets a name in its module's
  list (`VisitValues` in `SandboxBodyTuning.cpp` for the body, in `SandboxInteractionTuning.cpp` for hands
  and tools) and a value in the JSON file; no default in C++. A value missing from the files, or a name the
  code does not know, is an error by design.
- **The pawn does not know the character and the character does not know the pawn.** The character feels a
  hand through its own contact events (`USandboxBodyController::OnBodyHit`); the drag handle pulls whatever
  body was clicked. What needs the character itself (the calibrated impulse, the reset) the pawn only
  requests through a delegate, and `USandboxPlaySubsystem` in `SandboxScenario` carries it out.
- **A scenario run has no pawn.** The runner replaces it with a bodiless spectator, so a scenario's world
  holds only what its file puts there. Hands in a scenario come from `effector` events.
- **Overlays only look.** `USandboxOverlaySubsystem` reads bodies through const accessors and listens to
  their contact events; it writes nothing to a body and changes no setting of one. Without a renderer it
  stays off, does not tick and listens to nothing. A run must give the same hashes with overlays and without.
- **Measuring changes nothing.** What the runner and the body's balance sense read (bodies, scene queries,
  contact events) must leave a run's hashes as they were. A new metric is checked that way before it is used.
- **The body can be interacted with at every moment** (owner's requirement, FR-18). In every state, getting up
  included, it is a simulated body whose muscles are asked for a pose: never kinematic, never played back, never
  deaf to a contact. A recorded clip is a target for the muscles and, within a budget, for the authority's springs
  (below); the body is never moved, only pushed, and every state has to say what a hit, a push and a grab do to it.
- **Authority is a rule with budgets** (owner's decision of 26 November 2026; `docs/active-ragdoll.md`, section 5).
  Besides its muscles the body may be pulled toward its reference by capped springs from the world on every body
  (`FSandboxCarry`), never downward, measured in every run. The budget is 0 for a body that stands, flinches,
  staggers, falls or lies; the get-up takes what it needs now and comes down part by part (R7). The balance assist
  on an upright body is the one recorded exception, and since the owner's decision 237 (2 December 2026) a lasting part of the
  body (without it the body cannot take its own long step), capped and measured in every run; R4 no longer takes it away. Any contact from
  outside takes authority away: a hit at once, a press or a hold in proportion.
- **A body under control never sleeps** (`USandboxBodyController::Start` sets its bodies to never sleep). It
  has to sense its balance and answer a touch at once; see the pitfall about the solver's sleep below.
- **Time control never changes the physics step.** Pause, single step and slow motion decide on which
  frames the world steps; a step is always 1/90 s in 2 substeps. No time dilation.
- **Physics timing is fixed.** Synchronous physics, 90 Hz frame, 2 substeps (180 Hz). Scenarios force a
  fixed engine timestep. Do not read wall-clock time in simulation code. The solver's determinism mode is
  on (`p.Chaos.Solver.Deterministic=1` in `Config/DefaultEngine.ini`); every scenario run checks it. Every
  scene a scenario or a session builds also keeps the solver's background rebuild in step with the simulation
  (`FScenarioStage::KeepSolverInStep`), without which a fall depends on how busy the machine is.
- **Units.** Unreal units in code (cm, kg, cm/s). Scenario files and metrics use the unit in the field
  name (`_cm`, `_s`, `_ns` for newton-seconds, `_mps`).
- **Tests are named `DictatorSandbox.*`.** The filter is a substring match, and engine plugins already use
  the word "Sandbox".
- **Result files over exit codes.** Scripts decide success from the JSON a run writes; an editor process
  can exit 0 after an error.
- **Close the Unreal Editor before building.** It locks the module DLLs. Live Coding is not used.
- Use `UE_LOG(LogSandbox, ...)` for project logging.

## Things that have already bitten

The rest of the list is `docs/pitfalls.md`: 259 entries on 30 November 2026 (280 with the 21 below), grouped by area (the
solver; measuring, runs and tests; muscles, poses and the standing body; falls and the get-up; hands, the grab and blows; the
session, recordings and the headset; PowerShell, scripts and building; assets, the MetaHuman, maps and lighting), each with when
to read it. The entries below are the ones that spoil a result in any part without a sign; they are here only, and every
session has them. **Before a part's plan is
written, read the areas of `docs/pitfalls.md` that its work touches; the plan names them** ("read: solver; falls and the
get-up"). A new pitfall goes into its area there, or here if it can spoil any part without a sign.

- **Toolchain.** Engine 5.8.4 from the Epic launcher; Visual Studio 2026 with MSVC 14.50 and Windows SDK
  10.0.22621. The MSVC 14.51 toolset breaks 5.8. `Tools\common.ps1` finds the engine from the launcher's
  install list, or from `UE_ROOT` if set.
- **Chaos puts a standing character's island to sleep, and the controller's next tick wakes it.** A body
  that holds still is still enough for the solver's sleep thresholds. Under control it then slept one
  substep in every six: no gravity, no contacts and no contact events in that substep. Nothing looked
  wrong; the feet reported five sixths of the body's weight, the balance assist's load read 0.047 of body
  weight instead of 0.0185, and feet at 8 solver iterations rocked twice as fast as they do awake. Found
  only because the floor's push on the feet did not add up to the weight. The controller's bodies are now
  `ESleepType::NeverSleep`. When a sum of forces or impulses is short by a simple fraction, suspect sleep
  (`-CVars "p.Chaos.Solver.Sleep.Enabled=0"` to compare).
- **Without its determinism mode, Chaos can give a run that differs from the one before it.** It gathers
  contact constraints from worker threads in the order they finish. On a busy machine one run of
  `drop_passive` in about 25 came out differently from the tenth digit on; 96 runs made on purpose did not
  show it again. The mode (`p.Chaos.Solver.Deterministic=1`) changes neither the usual results nor the step
  time. A baseline comparison that names a scenario the change cannot have touched is how this shows: run
  that scenario again before believing it.
- **A console variable the engine does not know is accepted in silence.** `-dpcvars` creates a dummy
  variable and the run is unchanged, which reads like "this setting makes no difference"
  (`p.Chaos.Solver.SleepEnabled` instead of `p.Chaos.Solver.Sleep.Enabled` cost a wrong conclusion for a
  few minutes). `Tools\scenario.ps1` now prints `SCENARIO WARNING` for such a name.
- **A bash heredoc breaks on an apostrophe in its body when run through the agent's shell tool,** and one
  that survives has its backslashes halved (`\\n` arrives as `\n`, `\t` in a path as a tab). Write the
  script to a file with the file tool and run that.
- **Chaos ignores new solver iteration counts on a body whose simulation island does not change.** The
  island's counts are worked out only when something joins or leaves it (`FPBDIslandManager`; the engine
  source has a todo about it). Set before the first step they apply; set on a standing character they were
  silently dropped: same hashes as without the change. `USandboxBodyController::RefreshSolverIsland` adds
  a constraint that restricts nothing for one frame, which counts as a change. Scenario `tune_live_solver`
  guards it.
- **A tuning change that "applied" has not necessarily reached the solver.** The case above was accepted by
  every layer of our code. When a value becomes tunable at run time, change it in the middle of a run and
  check that the hashes differ from the unchanged run.
- **`| Select-Object -First N` stops the script that feeds it.** `suite.ps1 -SaveBaseline x | Select-Object
  -First 15` ended the suite after 15 lines, with exit code 255 and no baseline. Redirect to a file and filter
  that (`*> file; Get-Content file | ...`).
- **The first scenario an engine process runs differs bit for bit from every later one,** and later ones do not
  depend on what ran before them. The job queue (`-ScenarioQueue`, `UScenarioBatchSubsystem`) therefore runs
  `Tools\batch_warmup.json` first in every process, and a single `scenario.ps1` run is a queue of one job; with
  that, 48 scenarios gave the same hashes in one process, in eight and in twelve.
- **Passing every check is not moving like a person.** The suite and the push matrix were green while the body
  stood with its arms held out, fell like a plank and stayed frozen in a lunge. Look at the motion
  (`Tools\film.ps1`: one sheet of pictures over time) before calling a behaviour done.
- **The solver's determinism mode does not make a falling body repeat on a busy machine.** Chaos rebuilds the
  structure it finds colliding pairs with in a background task and takes it in on whichever step the task is
  done by; a pair, and with it a contact, then comes a step earlier or later. With 16 processes side by side
  3 to 18 runs of 100 of a scenario with a fall differed (always the same few other hashes), none in a single
  process, and no standing body ever did. `FScenarioStage::KeepSolverInStep` waits for the rebuild before every
  substep and lets none run during it. A run that differs "once" is a defect to measure, not to rerun: the same
  scenario 160 times side by side tells in a minute.
- **A figure from one seed is luck.** With the clip waiting for a pelvis 12 cm off in any direction, the stand
  gave 48 of 50 on seed 1, and 45 and 45 on seeds 2 and 3: on the criterion's edge. A setting is chosen on three
  seeds (`Tools\getup-stand.ps1 -Seed`), and a single failed fall that changes with a setting is no finding.
- **An engine process takes 1.75 GB.** Fifteen side by side (three stands at once) took 26 GB of 32 and the
  batch was stopped for want of memory. Nine is the most that run at a time (`Tools\getup-seeds.ps1`).
- **A gate's figure is measured at the gate.** "Under 300 N two bodies of three get up" was measured in step 1 of
  part 7 and carried to the gate; step 2 changed the body's friction and nobody ran the pressed stand again: it
  was one of three. A change to the body is followed by every measurement that a written claim rests on, not only
  by the suite.
- **A run in the headset that has to start SteamVR itself rebooted the machine.** On 24 November 2026 the owner
  had closed SteamVR and left; a `-VR` launch 13 minutes later started SteamVR through the OpenXR instance, the
  engine created its D3D12 device while SteamVR's compositor was coming up, and the NVIDIA driver took the system
  down (`nvlddmkm.sys`, bugcheck 0x3B, `Kernel-Power` 41; the engine's log ends between "Emitting draw events
  for PIX profiling" and "Aftermath enabled"). Every uncommitted change was open; none was lost. The scripts now
  refuse a `-VR` run unless `vrserver` and `vrcompositor` are running, the compositor has been up for 30 s and
  SteamVR's own log says ready or standby (`Get-HeadsetBlocker` in `Tools\common.ps1`), and say when it is
  standby (nobody wears the headset). **A headset run is
  started only when the owner has said, in that message, that the headset is on and SteamVR is up; never in
  unattended work.** Before a run that opens the GPU in unattended work, copy what is not committed
  (`Saved\Backups\backup.ps1`). The dump (`C:\Windows\Minidump`) needs an administrator to read.
- **After a night of unwatched changes, have the diff read by someone who did not write it,** and give them the
  code, not the account of it. Two real defects of 41 files came out that way, both in paths no test reaches.
- **Two runs that differ in two things say nothing of either.** "The same kick is seven steps on a body that
  stays upright and a fall on one that folds over it" was written from a run of the night and one of the
  morning; the two feet had other springs (16000 and 24000 N/m). With the reaction switched off on the morning's
  foot the body fell as well. To say what a change does, switch that change alone (`-Tune`).
- **A change to a path that several features share is measured on each of them.** The arm's blend by its joints' turns was made for
  the guarding arm, which it put right (a target that jumped 9 degrees to 0.5); it reached every arm, and the fall's reach, measured
  before it, gained 44.7 J by hand instead of 38.3 and the head struck in twice as many falls. It is the guard's alone now
  (`FSandboxLimbTarget::bJointBlend`). Before calling such a change done, name every caller and run what each was judged by.
- **A part's own limits are not all its limits.** N8 A's list for the head had no C25, and decision 15 bounds C25 for every
  part: the head raised the largest command jump from 429 to 512 N*m and it was seen only when the scorecard ran on the default
  body, after the owner had chosen it. Before a change is offered, read the plan's decided rules that bound a figure and measure those
  too (the scorecard, `Tools\natural.ps1 -Quick`, has them).
- **Look an idea up in `docs/testing.md` by what it does, not by its name, before offering it as new.** "Unload, then step" was put
  to the owner on 26 November as untried ("the toes and the ankle were tried, not a shift of the weight"); the third get-up attempt of
  25 November, "the foot held until it is free", had lifted the foot, made the clip wait and aimed the pelvis at the other foot, and it
  failed as the new one then did. Search for the mechanism's words (foot, lifted, shift, held) and read every section on the subject.
- **Edit source files with the editor, not with a shell one-liner.** A PowerShell helper that was to add a name in five files
  flattened `@(@('old', 'new'))` to two strings, indexed them as characters, and `String.Replace` put a letter in place of every tab
  of two files and doubled the line breaks of three. Taken back from git and made again by hand.
