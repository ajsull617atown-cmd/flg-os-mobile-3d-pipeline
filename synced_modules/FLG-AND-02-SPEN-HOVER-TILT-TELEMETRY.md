# FLG Android Pillar 02: S Pen 10mm Hover, Tilt & Barrel-Button Input Plumbing
## Stylus MotionEvent Extraction Rules
- Filter strictly for stylus input: `event.getToolType(0) == MotionEvent.TOOL_TYPE_STYLUS` (rejects accidental palm/finger touches while resting hand on screen).
- Capture mid-air hover via `View.OnHoverListener` (`MotionEvent.ACTION_HOVER_ENTER`, `ACTION_HOVER_MOVE`, `ACTION_HOVER_EXIT`):
  - Hover height: `event.getAxisValue(MotionEvent.AXIS_DISTANCE)` (`0.0` at glass contact up to `~10-14 mm` mid-air).
  - Pen tilt & azimuth: `event.getAxisValue(MotionEvent.AXIS_TILT)` (radians from Z-normal) and `event.getAxisValue(MotionEvent.AXIS_ORIENTATION)`.
  - Barrel button state: `(event.getButtonState() & MotionEvent.BUTTON_STYLUS_PRIMARY) != 0` (triggers 3D orbit/snap/port-mate lock).
- Always drain `event.getHistorySize()` (`getHistoricalX/Y/Pressure`) at 240 Hz sampling so CAD spline strokes and S Pen air gestures never stair-step at 60/120 Hz UI frames.
