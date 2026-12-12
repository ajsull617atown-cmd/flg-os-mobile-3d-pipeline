# FLG CAD Pillar 10: Pipefitter Trig, Rolling Offsets & Port Mates
## Rolling Offset & Cut-Length Equations
- `True_Offset (C) = sqrt(Rise^2 + Roll^2)`
- `Travel (T) = C / sin(theta)` (`C * 1.41421356` for 45°) | `Advance (R) = C / tan(theta)` (`C` for 45°).
- `Cut_Length = Center_to_Center - Takeoff_1 - Takeoff_2 - Root_Gap_1 - Root_Gap_2`.
## Port Mate Algebra
- Every fitting port exposes `(origin, normal, up)`. Valid mate requires `dot(normal_A, normal_B) == -1.0` and `dist(origin_A, origin_B) == weld_gap`.
