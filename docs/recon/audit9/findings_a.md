# Audit 9, area A: Source/SandboxBody

Written by the area's agent (reading only, no engine run; saved here by the lead). 48 findings, each confirmed in the code: 10 bugs
(2 in measuring, 8 latent or reached by no scenario), 9 dead code, 14 duplication, 11 doc-code mismatch, 2 needless complexity, 2
quality standard. Only A41, A47 and A48 can move a body's hash. Line numbers of commit `18a241d`; "Ctl" is
`Source/SandboxBody/Private/SandboxBodyController.cpp`, "Ctl.h" its header.

| id | file:line | kind | what is wrong | proposed fix | risk to hashes |
| --- | --- | --- | --- | --- | --- |
| A1 | Ctl:6355, 6479, 6491, 6522, 6528, 6611 (`UpdateGetUp`) | dead code | `const bool bLed = IsLed();` is always true there (the function returns earlier unless GetUp and not `bCarryBroken`), so `bPaceByForce = bLed` is too; the arms `HoldForceN > 0 && PressedN >= HoldForceN`, `: OwnRate`, `: PressedN` never run; `bBehind` is an alias of `bHeldDown`. | Keep only the led arms. | none: only branches that never run |
| A2 | Ctl:10711-10726 | duplication | The mass-weighted RMS rest test copies `IsAtRest()` term for term. | `IsAtRest()`. | none: same operations, same order |
| A3 | Ctl:5703, 5729, 5770, 6039, 6107 | duplication | "The holder places the limb itself" written five times. | One static predicate. | none: boolean only |
| A4 | Ctl:10476-10480 (`MeasureFallSign`) | dead code | `FallSignS >= 0 && State == Standing` cannot hold. | Remove. | none: measuring only |
| A5 | Ctl:14510-14525, 14562-14589 | bug (measuring) | With `balance.clip_lead_feet_held` 1 the authority, the assist load and the overlay count springs the solver never gets (`PushTuningToControls` zeroes them). | One helper for the slot as handed to the solver. | none to bodies; figures only with the switch at 1 (0 in the files) |
| A6 | Ctl:9606, 9614; Ctl.h:2766-2769 | doc-code mismatch | `+ 0.05` called "a tick past its end" (a tick is 1/90 s). | "0.05 s past its end". | none |
| A7 | Ctl:13707 | doc-code mismatch | "nothing here reads it" of `StiffnessNmPerRad`: `GiveWeightTorque` and `EnterState` do. | Correct. | none |
| A8 | Ctl:9718 | doc-code mismatch | `FellByNs` "Measuring only": it sets the rest before a get-up and the fall's curl. | Correct. | none |
| A9 | Ctl:52 | doc-code mismatch | An orphaned doc comment above `WholeSoleToleranceCm`. | Delete. | none |
| A10 | Ctl:7346-7348 | doc-code mismatch | A comment two blocks away from its code; a needless brace scope. | Move it. | none |
| A11 | Ctl.h:1669-1671 | doc-code mismatch | "OutAxis is ..." of a function with no such parameter. | Delete. | none |
| A12 | Ctl.h:1364-1371 (`FGetUpRun`) | doc-code mismatch | The clip "waits while [the pelvis] does not" keep up: since R2's rest it stops only for a press. | Reword. | none |
| A13 | Ctl.h:2925-2929 | doc-code mismatch | "and the time it was chosen": no such member. | Drop. | none |
| A14 | Ctl.h:764 | doc-code mismatch | "States: Standing, Flinch, Falling, Lying" leaves out Stagger and GetUp. | All six. | none |
| A15 | SandboxBody.Build.cs:5 | doc-code mismatch | "Later: balance controller, state machine, reactions": built. | Delete. | none |
| A16 | SandboxClipPose.h:83, 161; .cpp:70, 254 | dead code | `IsMirrored()` has no caller; `bMirrored` is read only by it. | Remove. | none |
| A17 | SandboxPosePrior.cpp:6 | dead code | `#include "HAL/FileManager.h"` unused. | Remove. | none |
| A18 | Ctl:8535 (`UpdateLed`) | dead code | `DeltaTime` never read. | Drop. | none |
| A19 | Ctl:11682-11683 | dead code | `Chest` fetched only for a null test the callee repeats. | Remove. | none |
| A20 | `ESandboxGiveUp::Hit`, `::Other` | dead code | Never given; they survive as zero keys in result files. | Keep while the result layout should not change. | none; the JSON would lose two keys |
| A21 | Ctl:3618, 3700 | needless complexity | `bAny` is always `Found > 0`. | Return `Found > 0`. | none |
| A22 | Ctl:967 | needless complexity | `FallRun.bThing = false;` inside a per-side loop. | Move out. | none |
| A23 | Ctl:13855-13857, 13873-13875, 11748-11762 | duplication | "Goal toward a point, clamp, `StepGaze`" three times. | One helper. | none |
| A24 | Ctl:1289-1300 against `ArmPoleAcross` | duplication | The fall's catch pole repeats `ArmPoleAcross`. | Call it. | none |
| A25 | Ctl:1176-1182 against `ReferenceArmCm` | duplication | The same arm length twice; `UpdateTablePalms` recomputes it every tick. | One helper and the cache. | none |
| A26 | Ctl:1442 and ten more | duplication | "Merge a turn into `Turns`" about ten times, two of them normalising. | One helper with the flag per site. | none if kept per site |
| A27 | Ctl:1625-1646 against 1658-1675 | duplication | The standing and lying flinch's give blocks. | One helper. | none |
| A28 | Ctl:13181-13209 against `FindTrunkSurface` | duplication | `FindTrunkSurface` copied. | Call it. | none |
| A29 | Ctl:4520-4523 and 14073-14074 | duplication | The plank rule twice. | `IsPlank()`. | none: measuring only |
| A30 | Ctl:593-594, 622-625, 11435-11436 | duplication | The fall's way over the floor three times; `LeanPerMps = 0.5` twice. | One helper and one constant. | none |
| A31 | Ctl:2697, 2721, 2743, 2795 | duplication | The projection onto the support's axes four times. | A lambda. | none |
| A32 | Ctl:3149-3161, 3476-3491, 3741-3752 and others | duplication | The start-of-attempt resets, the hold and press measures, the `bEased` block three times each. | Helpers. | none |
| A33 | Ctl:7376 and others | duplication | Re-anchoring a foot's assist, the capture point moved by the held push, the pelvis assist lookup, five times each. | Helpers. | none |
| A34 | Ctl: `Hands[2]` 29 times; `HeldChain` copied | duplication | Bone-name tables repeated. | File-scope tables. | none |
| A35 | SandboxCarry.cpp:13-20; Ctl:33-42; SandboxGrabJoint.cpp:19; SandboxWorldSpring.cpp:13 | duplication | `StrengthForSpring`, 1e4 and the drive scale 1.5 in four files. | One SandboxCore header. | none |
| A36 | SandboxClipPose.cpp:355, 436-479 | duplication | The `Pelvis` track holds the same transforms as `BodyTracks[0]`; three samplers repeat Locate + Slerp + Lerp. | Drop it; one helper. | none; confirm by the suite |
| A37 | SandboxAnimInstance.cpp (several) | duplication | Identical loops; constants declared twice; a lambda written five times; shadowed names. | Helpers, renames. | none |
| A38 | SandboxBodyProbe.cpp:152 | quality standard | `Mesh ? Mesh->Constraints : TArray<...>()` copies the constraint array for every foot, every frame. | Early return. | none |
| A39 | Ctl:3515, 12506-12509 | quality standard | `foot_l`, `foot_r`, `pelvis` hard-coded where `Tuning.Rig.*` exists. | The rig's names. | none with today's rig |
| A40 | SandboxBodyTuning.h:1074-1080 and others | quality standard | The muscle-group count 5 bare in about ten places. | A named constant. | none |
| A41 | Ctl:14299 (`CarrySupport`) | bug | `LandedSole` is shifted with a moving support only during a swing, and read only when no swing is under way. | Shift it in the settle window. | yes, when something carries the feet just after a landing |
| A42 | Ctl:3411-3463 (`StartClip`) | bug (latent) | `GetUpRun.bTablePush` set only inside `start_blend_s > 0`; at 0 the table get-up runs at the wrong rate and lets both palms go. `start_blend_s` is 0.3. | Set it outside, or refuse the combination. | none at today's values |
| A43 | Ctl:2077-2106 (`SetClipPose`) | bug (latent) | The yaw block turns against an identity transform when the pelvis was not reached. | Guard it. | none |
| A44 | Ctl:11025 (`UpdateWeight`) | bug (latent) | An early `return` skips the clearing of the push arrays. | `continue`. | none in practice |
| A45 | Ctl:12598 (`UpdateCoverPalms`) | bug (latent) | `TrunkOwnWays`'s return ignored; it writes near-zero vectors before returning false. | Temporaries. | none in practice |
| A46 | SandboxPosePrior.cpp:50-100 | bug (latent) | `Init` appends without resetting; each call today is on a fresh object. | Reset first. | none: measuring only |
| A47 | SandboxCarry.h:19-23 against .cpp:183, 279-285 | doc-code mismatch | "Nothing is ever pushed down": the damping term still pushes a body rising faster than its reference; `carry_max_up_weights` 0 passes the range and becomes "no cap". (Wrong, found in step 37: Physics Control reads a per-axis multiplier of 0 as no force on that axis, so 0 is no vertical pull at all.) | Correct the comment; refuse 0. | none for the comment |
| A48 | SandboxCarry.cpp:21 | quality standard | `CarryGravityMps2 = 9.81` where the controller takes g from the world. | Document. | yes if changed |

Smaller items: `MeasureFallSign(float)` where its siblings take `double`; `FName("pelvis")` built every tick (1800-1801);
`SandboxAnimInstance.h:161-165` says bones a new pose does not list go back to the reference (they keep their old `From`);
`SandboxAnimInstance.h:17, 200` say "leg" for a placement arms use too; `SandboxBodyProbe.h:88` calls the capture point "later";
three test files put includes outside `WITH_DEV_AUTOMATION_TESTS`.

Behaviour numbers hard-coded in C++ (CLAUDE.md wants them in `Config/Tuning`; moving each with the same value is no risk, but each
new tuning name is a public name: the owner's): `SideMin` 0.1 (1531), `TrunkRadiusCm` 12 (620), the 0.1 s smoothing of
`HeldByWorldN` (14079) and of the palm's press (12356), the 0.95 reach (12615), the 30 cm look-out of `FindSurface` (12161, 12534,
13199), `0.6 * LoadN` (11096), the elbow weights (12301), `StraightCos` 0.1 and the 5 cm and 0.3 limits (9034-9089), 0.5 (9028),
`KeepS` 1.0 (8596), `MaxFollows` 2 (9267), the finger shares (SandboxFingerRig.cpp:11-15); in decisions 243 to 245's trials at 0:
0.3 s (2118), 0.1 s and 1.5 cm (2473-2478), `0.2 * WeightN` (6805), `1/30` and `/ 0.5` (6777, 6820).

## Deletion candidates behind switches (owner's decision)

None proposed: every tuning field `VisitValues` names is read outside the tuning file and the tests; every private controller method
has a caller; no member written and never read.

## Checked and fine

Every name in the public headers grepped across `Source/`, `Tools/`, `Scenarios/`; every declared method defined; `TObjectPtr` on
every `UPROPERTY`, `override` on every virtual; no nonzero defaults in the tuning structs; `Start`, `TickComponent`'s order,
`EnterState`, `UpdateLimbClaims`, the push collection; `VisitValues`, `FromParams`, `Validate`, `Mirrored`; every division for a zero
divisor and every left/right index of the `[2]` and `[4]` arrays.
