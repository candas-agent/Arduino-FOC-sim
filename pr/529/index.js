replays([
 {
  "pr": 529,
  "title": "Avoid reevaluating arguments in _round, _constrain, _sign.",
  "sha": "309c2940a6",
  "tests": [
   {
    "suite": "examples",
    "group": "velocity_encoder",
    "count": 52,
    "id": "velocity_encoder/alignment",
    "why": "setup_timeout (peak 30) +5 more",
    "kind": "breaks"
   },
   {
    "suite": "examples",
    "group": "startup_hub_encoder",
    "count": 19,
    "id": "startup_hub_encoder/alignment",
    "why": "setup_timeout (peak 30) +6 more",
    "kind": "breaks"
   },
   {
    "suite": "examples",
    "group": "startup_drone_encoder",
    "count": 18,
    "id": "startup_drone_encoder/alignment",
    "why": "setup_timeout (peak 30) +6 more",
    "kind": "breaks"
   },
   {
    "suite": "examples",
    "group": "startup_gimbal_encoder",
    "count": 18,
    "id": "startup_gimbal_encoder/alignment",
    "why": "setup_timeout (peak 30) +6 more",
    "kind": "breaks"
   },
   {
    "suite": "examples",
    "group": "angle_openloop",
    "count": 13,
    "id": "angle_openloop/gimbal/half",
    "why": "p1 T3.1416 angle delta_error -3.142 (limit 0.15) +3 more",
    "kind": "breaks"
   },
   {
    "suite": "examples",
    "group": "stepper_velocity_encoder",
    "count": 11,
    "id": "stepper_velocity_encoder/nema17_load/ramp_10",
    "why": "setup_timeout (peak 30) +5 more",
    "kind": "breaks"
   },
   {
    "suite": "examples",
    "group": "stepper_openloop_position",
    "count": 8,
    "id": "stepper_openloop_position/nema17/step",
    "why": "p1 T6.2832 angle delta_error -6.283 (limit 0.15) +3 more",
    "kind": "breaks"
   },
   {
    "suite": "examples",
    "group": "encoder_16384",
    "count": 3,
    "id": "encoder_16384/gimbal_load/fast",
    "why": "setup_timeout (peak 30) +5 more",
    "kind": "breaks"
   },
   {
    "suite": "examples",
    "group": "encoder_2048",
    "count": 3,
    "id": "encoder_2048/gimbal_load/fast",
    "why": "setup_timeout (peak 30) +5 more",
    "kind": "breaks"
   },
   {
    "suite": "examples",
    "group": "encoder_500",
    "count": 3,
    "id": "encoder_500/alignment",
    "why": "setup_timeout (peak 30) +5 more",
    "kind": "breaks"
   },
   {
    "suite": "targeted",
    "group": "Current sense, 2 sensors",
    "count": 44,
    "id": "current_sense_2/gimbal/AB_AC_+-",
    "why": "current of phase C, voltage on A: read 0.187 A, true -0.187 A (tolerance 0.011)",
    "kind": "breaks"
   },
   {
    "suite": "targeted",
    "group": "Current sense, 3 sensors",
    "count": 40,
    "id": "current_sense_3/gimbal/ABC_++-",
    "why": "current of phase C, voltage on A: read 0.187 A, true -0.187 A (tolerance 0.011)",
    "kind": "breaks"
   },
   {
    "suite": "targeted",
    "group": "Encoder index search",
    "count": 16,
    "id": "encoder_index/gimbal/enc_index0.2_reversed0",
    "why": "monitor setup_timeout: setup() did not return within setup_max seconds: first at 12.000 s, peak 12",
    "kind": "breaks"
   },
   {
    "suite": "targeted",
    "group": "Current sense, hybrid stepper, 2 sensors",
    "count": 12,
    "id": "current_sense_hybrid_2/hybrid/AB_AC_+-",
    "why": "current of phase C, voltage on A: read 1.429 A, true -1.429 A (tolerance 0.031)",
    "kind": "breaks"
   },
   {
    "suite": "targeted",
    "group": "Current sense, hybrid stepper, 3 sensors",
    "count": 12,
    "id": "current_sense_hybrid_3/hybrid/ABC_++-",
    "why": "current of phase C, voltage on A: read 1.428 A, true -1.429 A (tolerance 0.031)",
    "kind": "breaks"
   },
   {
    "suite": "targeted",
    "group": "Extreme values and accuracy",
    "count": 1,
    "id": "extremes/basic",
    "why": "_sign [usual]: 2 of 2 values wrong, first: 1: 0, 1 expected",
    "kind": "breaks",
    "still": true
   },
   {
    "suite": "targeted",
    "group": "does not compile",
    "count": 1,
    "id": "integer_macros/integers",
    "why": "compiles: sketches/targeted_integers/targeted_integers.ino:23:46: error: no matching function for call to ‘_round(volatile int&)’",
    "kind": "breaks",
    "still": true
   }
  ],
  "dev": "ae7b3add93b7ddb863cbb21ed31aae44330ae216"
 }
])
