# FLG Math Pillar 14: Odd-Angle Elbows, Miter Turns & Branch Saddle Cuts
## Odd-Angle Elbow Cut-Back & Mitered Turns
- Custom Elbow Takeoff (`R = 1.5 * NPS`, angle `theta`): `Takeoff = R * tan(theta / 2.0)`.
- N-Weld Mitered Turn of total angle `alpha`: `Miter_Cut_Angle = alpha / (2.0 * N)`.
## Branch Saddle Intersection & Pipe Grade
- Header radius `R`, branch radius `r`, intersection angle `alpha`, circumferential angle `beta`:
  `y(beta) = (1.0 / sin(alpha)) * (sqrt(R^2 - (r * sin(beta))^2) - r * cos(beta) * cos(alpha))`.
- Pipe Grade: `1/4" per foot = 0.020833 slope = 1.193 deg` (`0.02083 rad`).
