# R4 step 2 (the fifth window): the sets of the relaxed standing tone, for sweep.ps1 -Sets. Prints the -Sets string.
# Every set has tone.upright_only 1 and a brace from 10 N*s (the braced level is today's stiffness). The first sweep (w5_r4_tone)
# had the neck's weight carried as well; w5_r4_tone2 showed that the neck's weight share, not its softness, failed three scenarios.
param([int]$Round = 2)
$base = 'tone.upright_only=1,tone.brace_from_ns=10'
$neck = 'tone.relaxed.neck.stiffness=0.6,tone.standing.neck=1'
$armsW = 'muscles.arms.weight_share=1'
if ($Round -eq 1) {
    $sets = @('tone.upright_only=1', "$base,$neck,muscles.neck.weight_share=1")
} else {
    $sets = @(
        "$base,$neck",
        "$base,$neck,tone.relaxed.arms.stiffness=0.5,tone.standing.arms=1",
        "$base,$neck,tone.relaxed.arms.stiffness=0.25,tone.standing.arms=1",
        "$base,$neck,tone.relaxed.arms.stiffness=0.5,tone.standing.arms=1,$armsW",
        "$base,$neck,tone.relaxed.arms.stiffness=0.25,tone.standing.arms=1,$armsW"
    )
}
'|' + ($sets -join '|')
