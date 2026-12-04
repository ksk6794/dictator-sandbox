# Audit 10: an independent audit of the active ragdoll for naturalness, with fixes

The window: 4 December 2026, 22:11, to 5 December, 08:11, under the owner's delegation (no questions; every choice written
as a row of `docs/decisions.md`). The owner's order, in short: build a map of behaviour, write how a living person reacts
before looking at the body, film every main cell, have the films read by readers who hold the description of a person and
not the code or the earlier decisions, fix what is found from the most visible down, each fix one change, one commit, one
film of two halves, and where it can be a named switch in `Config/Tuning` that is on in the files. Earlier yeses on a look do
not bind the audit; the engineering rules of `CLAUDE.md` and "the body is simulated and answers a contact at every moment" do.
A fix that needs more authority than the budget goes behind a switch and is named apart. The face and the clothes are not touched.

Read: `docs/pitfalls.md`, the solver; measuring, runs and tests; muscles, poses and the standing body; falls and the get-up;
hands, the grab and blows (through `digest.md`, a reader's digest of the documents made at the start of the window).

## The files of this folder

| File | Holds |
| --- | --- |
| `human.md` | How a living person reacts, cell by cell, written before any film of the night |
| `digest.md` | A reader's digest of the status, the order of work, the criteria, the pitfalls, what was tried and turned back |
| `scenario_map.md` | The 340 scenarios laid over the map: which cells have a scenario and which do not |
| `map.md` | The map of behaviour: every cell with what a person does, what the body does before and after the night, and its grade |
| `findings.md` | Every finding: scenario, time, what a person would do, what the body does, how visible, the supposed cause, what was done |
| `films_before.json`, `films_after.json` | The lists the films of the map were made from (`Tools\film.ps1 -Films`) |
| `report.md` | The morning's report |

## Phases, by the clock

1. Preparation, to 23:10: the baseline `a10_before` (build, tests, suite), the tables under the label `a10_before`
   (`Tools\checks.ps1`: matrix, knockdowns, seeds, compliance, natural, grabs, kicks), a backup, the digest and the scenario map.
2. The map, to 00:40: cells of state by action, the person's reaction first, scenarios written for the main cells without one.
3. Films and reading, to 02:40: every main cell as a sheet and a dense strip through one queue; fresh readers with the films
   and `human.md`; the same scenario on three seeds for sameness.
4. Fixes, to 07:10: from the most visible; at most 45 minutes a finding.
5. Closing, to 08:11: every check again, the map filmed again, the night's diff read by a reader who did not write it, the
   report, `Tools\clean-saved.ps1` with the report's films kept.

## Rules of the night

- No headset run. No push. Commits to `main` by path after every verified fix.
- Nine engine processes at most; several runs through one queue, never a loop over a tool that starts the engine.
- Other sessions that may share the repo: `ListAgents` at 22:12 showed four, all idle; `git status` is read before every build
  and commit, and nothing of another session's is staged.
- A journal entry's time comes from `Get-Date` in the same command that writes it.
