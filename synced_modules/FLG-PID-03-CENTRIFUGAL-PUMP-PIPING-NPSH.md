# FLG P&ID Pillar 03: Centrifugal Pump Skid Piping, NPSH & Reducer Orientation
## Mandatory Pump Suction & Discharge Piping Rules
- Suction Straight Run: Provide at least `5 * D` to `10 * D` straight pipe before the pump suction nozzle; NEVER bolt a 90° elbow directly onto a horizontal end-suction pump inlet (causes uneven impeller loading and cavitation).
- Suction Eccentric Reducer Orientation: ALWAYS install eccentric reducers on horizontal pump suction lines **Flat-Side-Up (FOT / Top-Flat)** to prevent air/vapor pockets from accumulating at the high point and slugging the impeller.
- Discharge Stack Order: Pump Discharge Nozzle -> Eccentric/Concentric Increaser -> Check Valve (protects pump from reverse water-hammer) -> Isolation Gate/Ball Valve -> Pressure Gauge (`PI` with isolation root valve).
## Net Positive Suction Head (NPSHa) & Hydraulic Power
- `NPSHa (ft) = P_atm_ft + Z_static_ft - h_friction_suction_ft - P_vapor_ft` (must exceed manufacturer `NPSHr` by `>= 3.0 ft` safety margin).
- Hydraulic Brake Horsepower (`BHP`): `BHP = (Q_gpm * Head_ft * SG) / (3960.0 * Pump_Efficiency)`.
