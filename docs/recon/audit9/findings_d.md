# Audit 9, area D: the command-line tools (Tools/*.ps1, Tools/*.json, Tools/python/*.py)

Written by the area's agent (reading only; saved here by the lead). All 40 tracked scripts parsed (`Parser::ParseFile`, an AST scan
for unused parameters, uncalled functions and variables read but never assigned), the 16 Python helpers through `py_compile` and an
AST scan; PSScriptAnalyzer and pyflakes are not installed; no engine tool run. 24 findings: 7 bugs, 7 duplications, 5 quality, 2
doc-code mismatches, 2 dead code, 1 needless complexity. By risk: 17 none, 4 possible, 3 yes.

| id | file:line | kind | what is wrong, with evidence | proposed fix | risk |
| --- | --- | --- | --- | --- | --- |
| D1 | Tools/kick-table.ps1:47,62 | bug | An unknown `-Ways` value reaches `throw` inside the job planning: exit 1 (this tool's "a limit broken"), no verdict line, no `kick_table.json`. `compliance.ps1:43` handles the same mistake with an `ERROR` line and exit 2. | Check the ways after line 47: `SWEEP TABLE ERROR: unknown way '...'`, exit 2. | none: only an argument that already fails |
| D2 | Tools/natural.ps1:97-125 | bug | `getup-seeds.ps1`'s exit code and result are not read; if it failed before making its folder, `Get-ChildItem` throws instead of `NATURAL ERROR` and exit 2. | Test the child's result before line 125, as line 120 does for `compliance.ps1`. | none: the error path only |
| D3 | Tools/python/metahuman_outfit.py:123 with Tools/metahuman-outfit.ps1:157 | bug | The `build` step hard-codes `pipeline_quality = MEDIUM`; `SandboxNPC70W` is built at HIGH, so `metahuman-outfit.ps1 -Name SandboxNPC70W -DressDefault` (dress,build by default) rebuilds the face at MEDIUM without a word. The header's line 144 leaves out `-Quality HIGH`. | A `-Quality` parameter (default MEDIUM) passed through `SANDBOX_MH_QUALITY`, which `metahuman_build.py:38` already reads. | none until someone builds; a new parameter: see the report |
| D4 | Tools/python/metahuman_wardrobe_probe.py:3; metahuman_outfit.py:7-8 | doc-code mismatch | The probe says "Run by Tools/metahuman.ps1 -Probe" (no such parameter); `metahuman_outfit.py` lists `SANDBOX_MH_PARAMS` and a `params` step the wrapper never sets. | Say how each is reached today. | none |
| D5 | Tools/common.ps1:525 | doc-code mismatch | "checks.ps1, or getup-seeds.ps1 and natural.ps1 run alone": `getup-seeds.ps1` never calls `Enter-CheckQueue`. | "(checks.ps1, or natural.ps1 run alone)". | none |
| D6 | Tools/knockdowns.ps1:123,262 | bug | With `-CVars` and `-Film`, the films are rendered by `film.ps1`, which has no `-CVars`: they show runs without them. | Refuse the pair, or warn. | none: the runs are untouched |
| D7 | Tools/python/head_bake.py:33, head_likeness.py:10, head_look.py:7 | quality standard | `import math` unused. | Delete. | none |
| D8 | natural.ps1:43; pose-prior.ps1:27,64,85; record-replay.ps1:53,64,82,96; getup-seeds.ps1:49; film-pair.ps1:68; clip-film.ps1:80; getup-stand.ps1:657; surface-friction.ps1:51 | quality standard | Nested `powershell -File` calls without `-NoProfile`, so a profile's output can reach a child whose lines the parent parses; the other scripts pass it. | `-NoProfile` first. | none |
| D9 | Tools/grab-pulls.ps1:217-227 and push-matrix.ps1:178-193 | duplication | The step and outcome counting written twice. | One function in `common.ps1`. | none if moved word for word |
| D10 | bench.ps1:132-143, bootstrap.ps1:47-55, checks.ps1:114-118 | duplication | Three ways to find a tool's verdict line, each treating the suite differently. | One helper. | none |
| D11 | swing-lag.ps1:88-104, recording-report.ps1:51-64 | duplication | The same CSV reader twice. | One copy. | none |
| D12 | bench.ps1:156, getup-seeds.ps1:122, natural.ps1 (`Middle`), grab-pulls.ps1 (`Get-MedianOf`) | duplication | Four copies of the same median. | One `Get-Median`. | none if the formula is the same |
| D13 | getup-stand.ps1:514,531 | needless complexity | Two passes read each trial's `run.log` again for the first standing time, which line 364 already read. | Keep it on the trial. | none |
| D14 | getup-stand.ps1:651 | quality standard | `-f` with doubles formats by the current culture (latent: en-US here). | Invariant culture. | none on this machine |
| D15 | getup-seeds.ps1:39, natural.ps1:38, sweep.ps1:39, film-pair.ps1 (`-Tag`) | quality standard | A folder built from a free-text parameter and then `Remove-Item -Recurse -Force`; `..\` reaches outside `Saved`. `suite.ps1`, `checks.ps1`, `bench.ps1` check the label. | The same check. | none: every label used today passes |
| D16 | common.ps1:1097 and scenario.ps1:138-144 | duplication | `scenario.ps1` builds its verdict line by hand. | The helper with an optional mode. | none if byte for byte |
| D17 | scenario.ps1:103 | dead code | `$metrics = $null` has no effect. | Delete. | none |
| D18 | baseline.ps1:191-193 | bug | `-Compare` joins `"$bodies $bones"`; when neither side has hashes both are `" "` and the scenario is listed as "same hashes". `Compare-RunHashes` guards against it. | Same only when both are non-empty. | possible: only for a broken run |
| D19 | suite.ps1:145-146 | bug | A `known_failure` scenario is set aside whenever `pass` is false, even when it gave no result (crash, no metrics): a broken known failure leaves the suite green. | A known failure only when its metrics were read. | possible: only when that scenario cannot run |
| D20 | grab-pulls.ps1:331 with 359 | bug | With `-Enforce`, a broken pull table exits 1 but `ok` in `grab_pulls.json` stays true. | `ok` includes the table under `-Enforce`. | possible: only with `-Enforce` and a failing table |
| D21 | push-matrix.ps1:273,313,323 | dead code | Nothing sets `verdict` to `'pending'`, yet a `pending` count is kept, printed in every row and stored. | Delete. | possible: the printed rows and `matrix.json` lose an always-0 field |
| D22 | sweep.ps1:171,186-189; swing-lag.ps1:189,257 | bug | `SWEEP DONE` / `SWING LAG` first even when runs gave no result (exit 2 at the end). | Decide before the first line. | yes: the first line, only in runs that already exit 2 |
| D23 | surface-friction.ps1:30-40 | duplication | The tool spells the NPC's body out (mesh, asset, grooms) where the others read `Scenarios/stand_npc.json`; every body switch had to edit it by hand, and it ignores `SANDBOX_NPC`. | Copy `body` from `stand_npc.json`. | yes: the generated file's bytes (same values) |
| D24 | common.ps1:471,484,702,730,770 | quality standard | `QUEUE WARNING` lines go to the output stream, so callers that take the first line skip `^QUEUE ` themselves. A note. | Leave it. | yes if changed |

## Checked and fine

- All 40 tracked scripts parse; every function in `common.ps1` has a caller; `pool.ps1 -Status` is the documented default action.
- `build.ps1` judges by UBT's exit code (UBT writes no JSON); the others by result files; exit codes 0/1/2 but D1.
- Every tool that writes a result first deletes the previous one.
- Scenario files are written with `ConvertTo-Json` and an explicit encoding; `Tools/batch_warmup.json` and `batch_keep.json` agree with the bodies the scenarios name.
- `check-links.ps1` runs its self-test first and writes `links.json` in every outcome but the self-test's.
- `head_compare.py` and `head_track_overlay.py` are hand-run Blender tools with their command line in the docstring; not dead.
