# FLG P&ID Pillar 02: Control Valve Sizing (Cv), Cavitation & Piping Reducers
## Liquid Flow Coefficient (`Cv`) & Valve Authority
- Required Liquid `Cv`: `Cv = Q_gpm * sqrt(SG / delta_P_psi)` (`SG = 1.0` for water at 60F).
- Size control valves to operate between `20%` and `80%` stroke at normal flow (typically 1 line size smaller than header pipe, using concentric reducers upstream and eccentric flat-on-top reducers downstream for liquids to prevent air pockets).
- Choked Flow / Cavitation Check: When `delta_P >= F_L^2 * (P_1 - F_F * P_vapor)`, liquid flashes into vapor bubbles that implode downstream, destroying trim; mitigate with multi-stage anti-cavitation trim or downstream orifice plates.
