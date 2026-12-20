# AI Generator — procedural animation + scenery hooks

## Animation blending
Adapted from `rwengine/src/engine/Animator.hpp` ("blend all active animations together").

- `AIAnim.blend(target, dt, stiffness)` — critically-damped spring pose blender.
  Avatar arms/gun photo pose targets (idle/walk/sprint/aim/fire/reload) are
  blended, generating smooth in-between poses instead of snapping. Fire uses
  higher stiffness (220) for snappy recoil; other states 90.
- `drawMoveFrame` generated pose interpolation: smoothstep crossfade between
  adjacent generated photo frames plus slight drift/scale toward the next
  frame, so in-betweens read as motion, not dissolves.
- Alien walk cycles and detail frames use the same interpolation.

This is procedural interpolation of generated photo poses — not a neural
network running per frame. Real-time diffusion generation is not feasible
on a phone (seconds per frame); pre-generated poses + procedural blending
is the feasible version.

## Scenery generation hooks
`window.OpenRWGen` in the web player:

- `OpenRWGen.around(x, y)` — deterministic seeded detail generation around
  the player (grass, rubble, gravel, puddles, shrubs, branches), cached per
  6 m cell, house/porch/path kept clear. Same place = same scenery.
- `OpenRWGen.register(fn)` — custom generator hook. `fn(seed, x, y)` returns
  `[snapType, x, y, scale]` or `null`; snapType must exist in `SNAP_DEF`.
- Generated detail is non-colliding ground detail; solid scenery keeps its
  existing collision.

## Limits
Fixed-angle photo poses flatten very close/side-on. Blending smooths motion
but cannot invent unseen angles. Full GTA engine in browser (WASM port)
still pending; this is the playable web player.
