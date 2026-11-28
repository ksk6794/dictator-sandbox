# The fourth unattended window of 28 November 2026 (the owner away)

Start 19:22:35 (Get-Date), the end 22:00 plus or minus 30 minutes: the work of the items ends by 21:30, then only the close, all done by
22:30. The clock is read at every change of stage and written here, from `Get-Date` only.

The owner's task of 28 November (late evening): (1) the fall from a crouch after an attempt given up, which decision 79's measurements
found (on 90 hits while rising the head comes down faster than 2.0 m/s in 44 of 70 already at `getup.strict_release` 0, and at 1 after
120 N*s at 3.14 m/s in the median, up to 4.8): behind a new switch at 0, the body's own soft fall from a crouch or the knees after an
attempt given up, as a person falls (the chin to the chest, the back rounded, a hand to the floor without delaying the cover), by the
muscles alone, without the world; measured on the same 90 hits at 0 and 1 (the head, C16 and C33; the cover, C34; the command jumps,
C25), the stands on three seeds with `-Near 70`, a film pair of the hardest case; a recommendation; (2) the kick in the headset by a
button (FR-46, M4's rest): the button under the owner's delegation (the left controller's Y is free; A, B and X are the commands),
behind a switch at 0, checked on the made-up headset (`record-replay.ps1 -Walk`, `play.ps1 -Demo -Walk`), never in the headset; (3)
the pull table as a tool (C28, C29; `docs/PRD.md`, M4, "pull table"): `Tools\grab-pulls.ps1` with an outcome for every pull judged as
the push matrix judges, measured on today's body; with time left, the scenarios of the yank, the pull along and the throw by M4's plan.
Everything new behind a switch at 0, every hash of `audit_before` kept. The owner's open decisions (79, 46, 80 to 82, 72, 58, 37,
30/31/33/34) and the audit's candidates are not touched. Decisions that would be the owner's are taken under the owner's delegation
(the recommended option by the data and the goal), written into `docs/active-ragdoll.md`, section 10, from 83 on with the options
turned down. Not delegated: the headset (no `-VR`, SteamVR not touched), push, purchases. Commits only on the owner's command. After
every step its patch in `Saved\Backups\` (`git diff --output=...`).

The last window's lessons, kept: no edit of `Config\Tuning` while runs go; a film pair always with `-Tag`; in PowerShell a comma binds
before a plus (`@($x, $z + $up)` is four numbers); nothing written in the documents that a run has not checked.

## Stages

| Stage | What | Read of `docs/pitfalls.md` |
| --- | --- | --- |
| 1 | The fall from a crouch after an attempt given up (`fall.crouch`, 0): R3's fall run begun for a fall that follows an attempt given up for a cover or afraid, whatever R3's own switches; in it the head's turn and the braced neck (R3's item c), the back rounded and the hips and knees folded (a pose laid on top, `poses.fall_crouch`), the sit going backward (item e), and one arm to the floor (item b's catch and item f's palm) while the other stays in the cover. Measured: the 90 hits while rising at `strict_release` 0 and 1, each with the switch off and on (C16, C33, C34, C25, the world's pull by state), the suite, the stands on three seeds with `-Near 70`, a film pair of `rising_hit_42_spine_04_120_x`; a recommendation | falls and the get-up; muscles, poses and the standing body; measuring, runs and tests; PowerShell, scripts and building |
| 2 | The kick in the headset by the left controller's Y, behind a switch at 0 (`tools.vr_kick` or the like); checked on the made-up headset | the session, recordings and the headset; hands, the grab and blows |
| 3 | The pull table as a tool: `Tools\grab-pulls.ps1` gives each pull an outcome judged as the push matrix's, measured on today's body | hands, the grab and blows; measuring, runs and tests |
| Close | build, tests, the suite against `audit_before`, check-links, `bench.ps1 -Hashes -Label w4 -Against audit_before` (by 21:45), the bootstrap; an independent reading of the whole diff (the code, not the account); the Claude Docs tabs; the page with the videos; the memory; the report in Russian | |

## Journal

- 19:22:35 start, tree clean at `8d71a4b`; read: CLAUDE.md, PRD Status, section 8 items 4 and 5, decisions 46, 58, 72, 79 to 82,
  `docs/testing.md` "The authority after an attempt" and "The player's visible hands", `docs/recon/window3_plan.md`, the memory
  (next-session, autonomous-window); `docs/pitfalls.md`, falls and the get-up. 19:25 the plan written.
- 19:28 stage 1 built (`fall.crouch`, `fall.crouch_blend_s`, `poses.fall_crouch`; R3's run begun for a fall after an attempt given up,
  its head, sit, catch and palm on by the switch, one arm skipped); build OK. 19:29 the pool. 19:30 to 19:33 the 90 hits in four sets
  (`docs/recon/window4/crouch_hits.ps1`): at 0 the head over 3.2 m/s in 0 of 70 instead of 7, at 1 in 11 instead of 15; after 15 and
  50 N*s far softer at both levels, after 120 N*s at 1 hardly. 19:34 a probe film of the hardest (`w4_probe_hard`): thrown onto its face,
  the propping arm let go 0.13 s into the fall (its way turned past `catch_turn_deg`). 19:36 six variants on the 30 hits of 120 N*s (sweep
  `w4_crouch_120`): none moves the count; 19:38 the way held once the arm props: none either, taken out.
- 19:44 68 tests, the suite at 0 with every hash of `audit_before`. 19:45 the suite with it on: `protect_hit_rising_head` failed, its
  second forearm on the head after 1.48 s (C34: both within 0.6 s): a head's cover keeps both forearms since (the arm props for the trunk,
  the groin and a leg). 19:50 the 90 hits again (the same table); 19:51 the suite with it on 220 of 220, 17 moved.
- 19:52 to 19:56 the stand with a viewer at 70 cm on three seeds (`crouch_stands.ps1`: off, on, on with `strict_release` 1): with the fall
  after an attempt given up afraid as well, the lowered head came down faster (1.90, 1.18, 0.94 m/s against 1.86, 0.89, 0.64) and 149 of
  150 stood: the afraid lowering taken out of it (a body let down by its clip is not a fall).
- 19:52 to 19:58 stage 2 written while the stands ran (no tuning file touched until they ended): `tools.headset.kick`, the foot made last of
  the headset's effectors, a desktop source for it beside the tracked one (`FSandboxHeadsetWithFoot`), `KickInHeadset` by the left
  controller's Y, the made-up headset pressing Y at frames 66 to 71 and a tenth check `y_kicks` when the switch is on. 19:58 build OK, 68
  tests; `record-replay.ps1 -Walk -Tune "tools.headset.kick=1"`: OK, 18 of 18, the foot at the head at 9.3 m/s; but the foot resting 20 cm
  ahead pressed on what the walk met (1195 N*s): `tools.headset.kick_rest_forward_cm` 0 puts it inside the player's body; 20:00 again OK,
  the foot's contact 80 N*s, ten checks.
- 20:05 the suite at 0 with every hash of `audit_before`; the 90 hits on the final code (the same table: those are covers). 20:06 the suite
  with it on: 220 of 220, 12 moved (each a hit while rising). 20:08 film pairs `w4_crouch_hard` (level 1, 0 against 1) and `w4_crouch_head`
  (level 0, 50 N*s on the head kneeling: 2.89 against 1.72 m/s; the body covers, curls and goes down onto its side); the stand with a viewer
  with the final fall: every figure as at 0.
- 20:10 stage 3: `Tools\grab-pulls.ps1` names every pull's outcome as the push matrix does, the first lift after the pull, the `PULL TABLE`
  line (C29's rule judged with `-Enforce` only, C28's fast row); today's body: 0 of 17 fall along the floor at 1 m/s, the lifts at 0.39 s in
  the median, 1 of 31 falls at 4 m/s. 20:12 the scorecard (`natural.ps1 -Quick`) with `fall.crouch` 1: every row as at 0.
- 20:13 the documents: decisions 83 to 85, `docs/testing.md` (three sections), PRD Status, section 8 item 5, CLAUDE.md, the tuning README,
  four pitfalls. Patches `Saved\Backups\w4_step1_crouch.patch`, `w4_step2_kick.patch`, `w4_step3_pulls.patch`.
- 20:14 to 20:16 the rest of M4's grab verbs as scenarios outside the suite (`docs/recon/window4/m4_verbs.ps1`, `m4/`): the fast yank of
  the forearm (3 steps, stands), the pull along by the wrist 2 m at 1 m/s (falls after 2 steps: C29 over a walk is R4's), the standing throw
  by two hands (4 steps, stands); films. 20:16 an independent reader launched on the whole diff (the code, not the account). 20:16 to
  20:20 the window's page (https://claude.ai/artifact/TJ2vJpkxX91SnU5azFpEtH) given the window's films and figures, a film of a trunk hit
  (`w4_crouch_trunk`: one hand to the floor, the body folds onto its knees and forearms); the Claude Docs tabs (decisions 83 to 85, section
  8 item 5, PRD Status). 20:21 the stands pressed and held, off and on (`crouch_held.ps1`): pressed, every figure the same.
- 20:24 the reader back: nothing changes a run at 0; with the switches at 1, four defects. Put right: (1) the mark `bProtectGivenUp` can
  outlive its attempt at `strict_release` 0 (an attempt begun and given up in one tick for another reason), and such a fall got the crouch:
  the fall now also needs the last give-up's own kind (`bGaveUpToCover`, set by every give-up); (2) a head's cover begun during the fall
  left the propping arm on the floor: it is let go to the cover then; (4) a new take during a headset kick made the foot again at the
  kick's last point: the kick is stopped before the foot's update, as the desktop's; the throw scenario's swing went into the chest, not
  toward the player (a sign), and the hits' script read a missing head speed as 0. Left, written: (3) with a leg covered and the fall
  toward the covered side, the propping arm is the far one and the catch's own far-arm rule leaves it at the cover: no arm props then;
  the walk demo presses Y whatever the switch (nothing reads it at 0).
- 20:21 to 20:33 the pressed and held stands off and on: pressed every figure the same; one hand 33 and 32 of 150 pulled free; two hands
  none. 20:33 to 20:41 after the fixes (`after_review.ps1`): build OK; the 90 hits the same table; the suite at 0 with every hash of
  `audit_before`; with `fall.crouch` 1 the same 12 moved; the walk with the kick 18 of 18, the same hashes; the throw toward the player 5
  steps, 64 cm. 20:45 decision 58's A beside the crouch on the 90 hits (`w4_crouch_hits_r3a`): A's heads about the crouch's, A's cover late
  (32 of 70 after 0.6 s against 5). 20:46 the pull along five ways and stepping values (`w4_pull_along`, `w4_pull_along2`): 2 of 5 fall,
  quicker steps move which, not how many: R4's. 20:47 the lying throw (`grab_throw_lying`: turned over onto its front; its energy check
  counts the hands' work). The page, the tabs and the documents brought up to date.
- 20:49 the suite with `getup.strict_release` 1 and `fall.crouch` 1 together: 220 of 220 (the two scenarios level 1 alone fails on the
  head's 2.0 m/s at 1.36 and 1.49 m/s): 79's (a) and 83's (a) recommended together. 20:51 film pairs `w4_strict_crouch_head`,
  `w4_strict_crouch_trunk` (level 1 without and with the crouch; covered, curled into a ball), on the page.
- 20:51 the close: build OK, 68 tests, the suite 220 of 220 with every hash of `audit_before`; `LINKS OK` after the four M4 scenario names
  were marked as planned in `docs/testing.md`. 20:54 the pool stopped; `bench.ps1 -Hashes -Label w4 -Against audit_before` begun; a second
  reader on the fixes after the first reading launched beside it.
- 20:55 the owner asked to end at the nearest logical point (the session's limit): the final patch `Saved\Backups\w4_final.patch`, the
  new files in `Saved\Backups\w4_new`; the bench and the second reader left running, their results not read in this window; the bootstrap
  not run. Nothing committed; no push; the headset not touched.
- The second reader back after that: the three fixes correct, nothing changes a run at 0. Noted, not changed: with fear, stay_down and
  protect all switched off live, `UpdateStayDown` does not run and both marks can outlive a get-up to standing (the files have them on).
- 21:08 `bench.ps1 -Hashes -Label w4 -Against audit_before`: SAME, 1769 runs and files with the same hashes, 0 changed, the verdicts the
  same in 25 of 25 tools (848 s). The bootstrap not run.
