# The headset's frame: the optimisation plan

Planned on 5 December 2026 after the audit of the GPU's frame (the owner: "вместо 90fps имеем 45fps в шлеме... Выполни
тщательный аудит производительности... Проработай план оптимизации"). The measurements, the stand and every figure's
source are in [`docs/testing.md`, "The headset's frame taken apart"](testing.md#the-headsets-frame-taken-apart-5-december-2026-1635-to-1805);
this page is the plan alone. **On since decision 390 (5 December, the owner: "Сегодня все оптимизации которые очевидны"),
for the headset's runs only and before his look in the headset: step 1 and one shadow for the whole character
(`Config\HeadsetCVars.txt`, which since decision 581 also holds DLSS, preset E at 77%). Measured in the headset on 9 December 2026: 4.7 ms of the GPU a frame for 8.3 without it, 90 frames
a second held; the lenses' mask (decision 538) given to the engine and saving 0 to 0.3 ms ([`docs/testing.md`](testing.md#the-headsets-frame-in-the-headset-9-december-2026)).**

## Where things stand

- **11 December 2026, in the headset, SteamVR at about 120% (3728 x 3800 an eye), the cooked game, `vr_room_perf`:** TAA 10.24 ms of
  GPU time a frame (p99 12.55, the interval's p99 12.99; a session dropped to 58 frames a second with the face up close); **DLSS
  preset E at 77% 8.18 ms (p99 10.18, the interval's p99 11.44), 90 a second held; on for every run in the headset by the owner's
  yes (decision 581)**, who saw no difference in the picture between two unnamed sessions. The editor's frame in the headset is
  the cooked game's (10.20 ms).
- **11 December 2026, the second audit (decision 580), on the stand:** the frame is the GPU's (a trace: the GPU's frames back to
  back, the render thread's time mostly a wait for it); the cooked game's frame is the editor's, without the editor's hitches; DLSS
  installed and off, preset E at 77% 6.80 ms at the face for TAA's 7.98, at 66.7% 5.92. Figures: [`docs/testing.md`](testing.md),
  "The headset's frame, the second audit". At SteamVR's 100% in the headset the 99th percentile was 11.2 to 11.4 ms, at its 120%
  frames doubled: the size the eye is rendered at is the lever, and D3 with DLSS (D8 below) pulls it on the heavy frames only.
- **9 December 2026, in the headset, `vr_room_perf`: 4.71 to 4.75 ms of GPU time a frame with decision 390's values and the
  lenses' mask, 4.75 to 5.01 without the mask, 8.31 with the values before 390; the frame's interval 11.12 ms, 90 a second. The GPU
  holds 42% of the 11.1 ms a frame has.** Since decision 539 (the same day) the engine renders at the size SteamVR asks for, its
  resolution setting deciding it (`xr.SecondaryScreenPercentage.HMDRenderTarget` 100 for 85); at SteamVR's 120%, the headset on the owner, 9.6 to 10.0 ms (12.1
  to 12.7 at the 99th percentile) for 7.07 at 85 in the same session: a view in the headset is where the headset looks, so only
  runs of one session compare; the owner then set SteamVR's slider to 100% (3400 x 3472 an eye): 8.16 to 8.19 ms, 11.2 to 11.4
  at the 99th percentile. What follows is
  how it stood before.
- In the headset (PlayStation VR2 through SteamVR, the target 2 x 3169 x 3230 at 85%): 12.25 ms of GPU time a frame on
  4 December 2026, against the 11.1 ms of 90 frames a second and the 9 ms of the budget. SteamVR runs the session at
  half rate, 45 frames a second.
- On the desktop stand (the engine's emulated stereo at the same target): 11.6 ms with the camera 1.4 m off, 13.3 ms at
  60 cm from the face, 11.1 ms in the session's scene with the body simulated.
- M1's frame was 7.1 ms on 22 November, with the first character, which had no hair.

## The causes, by what they cost (the view at the face, 13.3 ms)

| Cause | ms | What it is |
| --- | --- | --- |
| Hair strands | 4.6 | the hair's occlusion of the skin, a pass over the whole view for each eye, 2.0; visibility and voxels 1.65; shadow masks and the hair's light 0.9. Either groom brings almost all of it: the brows alone cost nearly what the whole hair does |
| Screen-space ambient occlusion | 2.15 | two passes an eye, whatever is in view |
| The stationary lamp's shadows | 1.2 | five per-object projections an eye: body, face, clothes, two grooms |
| Subsurface scattering | 0.86 | |
| Everything else | 4.5 | base pass, the lamp's light, TAA, post-processing, reflections, translucency |

The room with nothing in it already costs 7.0 ms at 20 megapixels, 2.3 of it the occlusion.

## The steps

Each step is taken by the owner's look in the headset; the order is by what a step saves for what it costs the picture.
The figures are the stand's, far / at the face / the session's scene; the headset's are an estimate by the stand's ratio.

| Step | What changes | Stand, ms | Saved | Headset, estimate | The picture |
| --- | --- | --- | --- | --- | --- |
| Today | | 11.6 / 13.3 / 11.1 | | 12.25 (measured) | |
| 1 | `r.HairStrands.SkyAO=0`, `r.AmbientOcclusionMaxQuality=20`, `r.SSS.HalfRes=1` | 8.1 / 9.1 / 7.5 | about 31% | about 8.5 | 1.4 of 255 on the face in the mean; nothing the eye finds on the pictures |
| 1 and one shadow (**on**, decision 390) | step 1 and `sandbox.CharacterShadow=2`: the character's parts cast the lamp's shadow as one group, the grooms none | 7.3 / 7.85 / 6.95 | about 40% | about 7.5 | 0.27 of 255 on the face against step 1; the body keeps its shadow |
| 2 | step 1 and `r.HairStrands.Voxelization=0` | 7.55 / 8.4 / 7.0 | about 36% | about 8.0 | to be looked at on the hair against light |
| 3 | step 1 and `r.Shadow.PerObject=0` | 7.1 / 7.8 / 6.95 | about 40% | about 7.5 | the body's shadow from the lamp goes; it is faint today |
| 2 and 3 | both | 6.6 / 7.2 / 6.45 | about 44% | about 6.8 | no dynamic shadow is left |
| Reserve | the target at 80% for 85, on top of 2 and 3 | 6.0 / 6.5 / 5.85 | about 49% | about 6.2 | softer |

1. **Step 1: three values, no loss seen.** Expected to bring the headset under the 11.1 ms of 90 frames a second with
   about 2.5 ms to spare, at the edge of the 9 ms budget (in November 7.5 ms held 90 steadily and 10.6 ms was at the
   limit). If frames still drop, step 2 or 3 follows.
2. **Step 2: the hair's voxels off.** 0.6 ms more.
3. **Step 3: the stationary lamp's per-object shadows off.** 1.0 to 1.3 ms more than step 1, but only 0.05 to 0.17 ms
   more than one shadow for the whole character, which is on (`sandbox.CharacterShadow=2`: `bLightAttachmentsAsGroup`
   on the body's mesh, the grooms casting none; five projections an eye become one, 0.7 to 1.1 ms): nothing is left
   in this step worth the body's shadow.
4. **The lenses' hidden area.** On 22 November the engine's log said "Failed to create all visibility mask meshes": the
   corners of each eye are shaded for nothing. It still said so on 1 December: SteamVR lists the extension and answers
   the plugin's one question, on the first frame, with no triangles; the plugin asks again only if the runtime says the
   mask changed, and logs nothing when that works. A run in the headset now says it: `xr.hidden_area_mesh` in
   `metrics.json`, and the headset's line of `Tools\scenario.ps1`. Measured and built since: D2 below (decision 538).
5. **Reserve: the target at 80%.**

## How a step is tried in the headset

The owner in the headset, SteamVR up (a run in the headset is never started unattended):

- the figure with what is on (decision 390): `powershell -ExecutionPolicy Bypass -File Tools\scenario.ps1 -Name vr_room_perf -VR`
- the frame as it was before, for the comparison: the same with
  `-CVars "r.HairStrands.SkyAO=1,r.AmbientOcclusionMaxQuality=100,r.SSS.HalfRes=0,sandbox.CharacterShadow=0"`
- a further step's figure: the first with `-CVars "r.HairStrands.Voxelization=0"` for step 2
- the session with things to take (decision 512): `powershell -ExecutionPolicy Bypass -File Tools\play.ps1 -VR -File Tools\play_props.json`,
  in the session room, lit as the test room is (the stand: 7.92 ms at the character, the view `props` of `Tools\frame_budget.json`;
  the stand's room with the table, `GetUpRoom`, two stationary lamps, took 9.6 ms and is not for the headset)
- the look: `powershell -ExecutionPolicy Bypass -File Tools\play.ps1 -VR`, with the same `-CVars` for the picture as it was
  or for a further step

After the owner's yes the step's values become the default of every run in the headset, a line each in
`Config\HeadsetCVars.txt` (read by `Invoke-Editor -VR`; a run's own `-CVars` come after them and win; the desktop's runs
and films keep today's values, why in [`docs/testing.md`](testing.md#the-headsets-frame-what-could-be-made-ready-without-the-headset-5-december-2026-to-1820)),
the decision gets its row in [`docs/decisions.md`](decisions.md), and the frame is measured again in the headset. Each
run prints the values it ran with ("the headset plan's values").

## The deeper plan

Asked by the owner on 5 December 2026 ("глубокую оптимизацию... GPU и VRAM без существенного снижения качества видео").
The figures are [`docs/testing.md`'s](testing.md#the-headsets-frame-memory-on-the-card-and-the-internal-size-5-december-2026-1847-to-1901);
D1 is built; D2, D7 and D8 are on (decisions 538, 537, 581); D3 is built and off; D4, D5 and D6 are not built. After decision 390 the stand's frame at the face is 7.85 ms: the hair 2.3, everything that is paid
per pixel whatever is in view about 4.5, the character's shadow 0.3. So two things are left worth the work: **fewer
pixels shaded, and the hair**. Memory is not a limit (4.7 GB of the card's 16) and goes down with the pixels.

| | What | Saves | Costs the picture | Needs |
| --- | --- | --- | --- | --- |
| D1, **built** (`Tools\frame-budget.ps1`, decision 393) | **A budget that is checked.** The stand into `Tools\` as a tool with a verdict: the frame far, at the face and in the session's scene, and the memory, against limits, run after every change to the character, the room or the renderer | nothing by itself: it keeps what is won. The hair's 4.6 ms came in unseen between M1 and December | none | no headset |
| D2, **built, on, seen in the headset on 9 December: the mask taken, 22.5% of each eye, 0 to 0.3 ms saved** (decision 538; its measurement `Tools\lens-mask.ps1`) | **The lenses' hidden area.** SteamVR gave the plugin no mask. The plugin asks for the visible area first and the hidden one only if the visible one came, and gives both up when either is missing; `Source/SandboxXR` sits between it and the runtime: the runtime's hidden area with the whole view as the visible one where the runtime has none, a word to the engine when a mask comes later, and the log of what the runtime answered with the hidden share (printed by `Tools\scenario.ps1 -VR`); every headset's own mask, from its runtime. A runtime with no mask at all is left as it is (`sandbox.XR.VisibilityMask` 0: the runtime's answers as they are) | every pass loses the corners: by other headsets 10 to 20% of the pixels, to be measured before it is built | none: what is cut is never seen | the headset, to measure the share |
| D3, **built, off** (`sandbox.DynamicResolution`, decision 393) | **Dynamic resolution.** The engine lowers the internal size only on frames that would miss 9 ms (the face filling the view) and renders at full size otherwise | holds 90 by itself; its floor is 75% of the size (`sandbox.DynamicResolution.MinPercent`); at a fixed 77% a frame of 7.85 ms is 5.65 | softer for the moments it is low; none otherwise | the headset. The engine's own refuses in stereo, so it is a state of our own; on the stand it held a budget of 6.5 ms at 75 to 80% of the size on 5 December (a scenario run no longer turns it on, AQ-7) |
| D4 | **A fixed smaller internal size**, if D3 cannot be had: 85% | 18% (7.85 to 6.34); memory about 0.6 GB | edges 7% softer on the stand's stills; the target is still 1.35 times the panel's own 2000 x 2040 | the owner's look |
| D5 | **The hair's voxels off** (the old step 2) | 0.2 to 0.6 ms | the hair against light | the owner's look |
| D6 | **The hair as cards beyond about 2 m**, strands near. The haircut's far levels are empty today, which is why the strands are forced at every distance | up to 2.3 ms on a body that is far, where the frame is already the lightest | the hair from afar, if the cards are good; a visible switch if not | asset work on the groom; last |
| D8, **on in the headset** (decisions 580, 581; `Tools\dlss.ps1` installs NVIDIA's plugin from the owner's download) | **DLSS as the upscaler**, preset E: the smaller internal size brought up by DLSS, not TAA; with D3, its largest size `sandbox.DynamicResolution.MaxPercent` | 77%: 7.98 to 6.80 ms at the face, memory 4.90 to 4.46 GB; 66.7%: 5.92 ms, 3.94 GB | the stills nearer TAA at 100% than TAA at the same size; softer pores and single hairs at 67% | the owner's look in the headset, motion and hair included |
| D7, **on** (decision 537) | **Memory, by what is wasted**: the body's two 8192 maps under the uniform capped at 4096 by their texture groups, `Config/DefaultDeviceProfiles.ini` (128 MB; 2048 would have saved 32 MB more and needs a change to the assets after every build); the outfit's first camouflage (33 MB) is sampled by the bought outfit's own materials and stays; the GPU particles' buffers (10 MB measured) stay | 128 MB of 4.7 GB | the finest creases of the knuckles a little softer at 30 cm; nothing elsewhere | none; it holds after every build of the character |

**The order.** D1 is built (decision 393). Done since: decision 390's values measured in the headset (9 December), D2
(538), D7 (537), D8 (581). Held in reserve, not needed at 90 a second: D3, D5 and the target at 80%. D4 only if D3 does not
work; D6 only if far bodies drop frames, which the figures do not suggest.

**What it adds up to, on the stand at the face:** 13.3 ms before, 7.85 now, about 6.7 with the mask at 15%, and a floor
of about 4.8 on the heaviest frames with dynamic resolution; in the headset by the same ratio about 7.5, 6.4 and 4.6 ms
against the budget of 9.

**Looked at and not in the plan:** TSR as the upscaler (it costs more than it saves; the smaller sizes above are brought up by DLSS in the headset, D8, and by TAA on the desktop),
foveation by variable-rate shading (slower in the deferred renderer; the headset's eye tracking does not reach the PC),
forward shading (the strands and the skin are the deferred renderer's), a lighter TAA history (the engine keeps float
RGBA), the hair's two whole-view passes, 0.74 ms that do not depend on the hair (no switch in the engine; the engine is
the launcher's and is not patched).

**For a session in the headset** (the owner there, SteamVR up; the sessions of 9 and 11 December 2026 ran these, kept as the
commands to measure again; 4 and 5 are the reserve), in this order:

1. `powershell -ExecutionPolicy Bypass -File Tools\lens-mask.ps1`: the share of each eye the lenses hide, no engine.
2. `Tools\scenario.ps1 -Name vr_room_perf -VR`: the frame with decision 390's values and the lenses' mask of decision 538 (the
   lines under the headset's say what SteamVR answered for each eye and the share hidden; "the lenses' hidden area: given by the
   runtime" if the engine took it); then with `-CVars "sandbox.XR.VisibilityMask=0"`, the frame without it; then with the values
   before decision 390 (the list is in "How a step is tried in the headset").
3. `Tools\play.ps1 -VR`: the owner's look at decision 390's picture.
4. Dynamic resolution, to see it act while the frame is under its budget, with a budget set low:
   `Tools\play.ps1 -VR -CVars "sandbox.DynamicResolution=1,sandbox.DynamicResolution.BudgetMs=6"`; the figure is the
   session's own: its log gives the rendered size's range every 900 frames (a scenario run never turns dynamic resolution on, AQ-7).
5. The hair's voxels: `Tools\play.ps1 -VR -CVars "r.HairStrands.Voxelization=0"`.

Added by decision 580 (the cooked game staged first on the desktop, `Tools\stage.ps1`, about 10 minutes the first time, 2 to 3 after a small change; a `-Cooked` run brings the game's code, the tuning, the specs and the scenarios up to date itself, but the content is the stage's: after a change to an asset or a map, stage again):

6. The cooked game against the editor, with a trace: `Tools\scenario.ps1 -Name vr_room_perf -VR -Cooked -Insights`, then the same
   without `-Cooked`; `Tools\play.ps1 -VR -Cooked -Insights` for a session, its frame's heaviest scopes printed at the end.
7. DLSS (D8): `Tools\play.ps1 -VR -Cooked -CVars "r.NGX.DLSS.Enable=1,r.NGX.DLSS.Preset=5,r.ScreenPercentage=77"`, the owner's look
   at the face and the hair in motion; the figure by `Tools\scenario.ps1 -Name vr_room_perf -VR -Cooked` with the same `-CVars`.
8. D3 with D8, the size following the GPU from 77% down to 50% on the heavy frames, at SteamVR's 100% and then its 120%:
   `-CVars "r.NGX.DLSS.Enable=1,r.NGX.DLSS.Preset=5,sandbox.DynamicResolution=1,sandbox.DynamicResolution.MaxPercent=77,sandbox.DynamicResolution.MinPercent=50"`;
   the session's log says the rendered size's range every 900 frames.

On the desktop, after a change to the character, the room or the renderer:
`powershell -ExecutionPolicy Bypass -File Tools\frame-budget.ps1` (alone: another engine process at work spoils its times).

## Tried and not offered

- Nothing gained: `r.ShadowQuality` 3 and 2, `r.Shadow.MaxResolution=1024`, the hair's samples a pixel 2 and 1, its
  deep shadow at 1024, `r.SkeletalMeshLODBias=1`, no translucency volume, no contact shadows.
- Worse: the hair's compute rasteriser (+0.95 ms), GTAO at full size (+0.6 ms), fixed foveation by variable-rate
  shading (+0.4 to +0.6 ms: in the deferred renderer it reaches the base pass, the occlusion and the reflections only).
- Not tried, for what they would cost the look: forward shading with MSAA (the hair strands and the skin are made for
  the deferred renderer), hair cards in place of strands (the hair and the brows up close). Instanced stereo gained
  nothing at M1.

## What the stand cannot see

SteamVR's own compositor, the lenses' hidden area and reprojection: the headset's figures will differ somewhat from the
estimates above, which is why each step ends with a measurement there.
