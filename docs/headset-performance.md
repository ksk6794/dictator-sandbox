# The headset's frame: the optimisation plan

Planned on 5 December 2026 after the audit of the GPU's frame (the owner: "вместо 90fps имеем 45fps в шлеме... Выполни
тщательный аудит производительности... Проработай план оптимизации"). The measurements, the stand and every figure's
source are in [`docs/testing.md`, "The headset's frame taken apart"](testing.md#the-headsets-frame-taken-apart-5-december-2026-1635-to-1805);
this page is the plan alone. **On since decision 390 (5 December, the owner: "Сегодня все оптимизации которые очевидны"),
for the headset's runs only and before his look in the headset: step 1 and one shadow for the whole character
(`Config\HeadsetCVars.txt`). Not yet measured in the headset.**

## Where things stand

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
   `metrics.json`, and the headset's line of `Tools\scenario.ps1`. If it is false, the share of the view the mask would
   take is measured before anything is built. Its saving is not in the table.
5. **Reserve: the target at 80%.**

## How a step is tried in the headset

The owner in the headset, SteamVR up (a run in the headset is never started unattended):

- the figure with what is on (decision 390): `powershell -ExecutionPolicy Bypass -File Tools\scenario.ps1 -Name vr_room_perf -VR`
- the frame as it was before, for the comparison: the same with
  `-CVars "r.HairStrands.SkyAO=1,r.AmbientOcclusionMaxQuality=100,r.SSS.HalfRes=0,sandbox.CharacterShadow=0"`
- a further step's figure: the first with `-CVars "r.HairStrands.Voxelization=0"` for step 2
- the look: `powershell -ExecutionPolicy Bypass -File Tools\play.ps1 -VR`, with the same `-CVars` for the picture as it was
  or for a further step

After the owner's yes the step's values become the default of every run in the headset, a line each in
`Config\HeadsetCVars.txt` (read by `Invoke-Editor -VR`; a run's own `-CVars` come after them and win; the desktop's runs
and films keep today's values, why in [`docs/testing.md`](testing.md#the-headsets-frame-what-could-be-made-ready-without-the-headset-5-december-2026-to-1820)),
the decision gets its row in [`docs/decisions.md`](decisions.md), and the frame is measured again in the headset. Each
run prints the values it ran with ("the headset plan's values").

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
