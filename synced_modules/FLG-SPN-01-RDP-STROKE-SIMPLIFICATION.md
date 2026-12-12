# FLG S Pen Pillar 01: Ramer-Douglas-Peucker (RDP) Polyline Simplification
## Converting Raw 240 Hz Stylus Points into Clean Pipe Centerlines
- Raw S Pen strokes contain micro-jitter at 240 Hz; simplify the stroke into clean straight pipe segments and sharp elbow vertices using the Ramer-Douglas-Peucker (RDP) algorithm.
- Algorithm: Find the point `P_max` with maximum perpendicular distance `d_perp` to the chord `P_start -> P_end`. If `d_perp > epsilon` (e.g., `4.0 px` or `3.0 mm` screen-space), recursively split at `P_max`; otherwise collapse the span to a single straight line segment.
- Pre-Filter: Drop duplicate samples closer than `1.5 px` before running RDP to cut point count by 60% in O(N) time.
