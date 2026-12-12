# FLG Robotics Pillar 04: Trapezoidal Velocity, Quaternion SLERP & Path Blending
## Constant-Speed Weld Trajectory & SLERP Interpolation
- Linear Cartesian Interpolation (`MOVL`): Interpolate TCP position linearly `P(s) = (1 - s)*P_0 + s*P_1` while interpolating tool orientation via Spherical Linear Interpolation (`SLERP`):
  `q(s) = (sin((1 - s)*omega)/sin(omega))*q_0 + (sin(s*omega)/sin(omega))*q_1`.
- Trapezoidal Velocity Profile: Ramp velocity smoothly with bounded acceleration `a_max` (`t_accel = v_cruise / a_max`) so weld travel speed (`mm/s`) stays constant across the active weld zone.
- Continuous Fly-By Blending (`CNT` / `Z10`): Round sharp non-stop approach transitions with parabolic blends of radius `R_blend`, while enforcing `FINE` (exact stop) at weld start (`Arc On`) and weld crater fill (`Arc Off`).
