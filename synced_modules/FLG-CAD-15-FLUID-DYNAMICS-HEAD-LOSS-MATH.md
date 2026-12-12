# FLG Math Pillar 15: Fluid Flow Velocity, Reynolds Number & Pressure Drop
## Continuity & Reynolds Equations
- Velocity (ft/s) from GPM and ID (in): `v = (0.4085 * GPM) / (ID_in^2)`.
- Reynolds Number: `Re = (v * D) / nu` (`Re < 2300` laminar, `Re > 4000` turbulent; water `nu = 1.004e-6 m^2/s` at 20C).
## Darcy-Weisbach & Swamee-Jain Friction Factor
- Head Loss: `h_f = f * (L / D) * (v^2 / (2 * g))`.
- Explicit Friction Factor `f`: `0.25 / (log10((eps / (3.7 * D)) + (5.74 / (Re^0.9))))^2` (`eps`: steel `0.045 mm`, stainless `0.015 mm`).
- Equivalent Length (`L/D`) Minor Losses: 90° LR elbow = `20D`, 45° elbow = `16D`, Tee branch = `60D`, Open gate valve = `8D`.
