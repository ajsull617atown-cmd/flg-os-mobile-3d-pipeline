import math
from typing import Dict, Tuple

PIPE_SCHEDULES_IN = {
    "0.5":  {"od": 0.840,  "sch10": 0.083, "sch40": 0.109, "sch80": 0.147},
    "0.75": {"od": 1.050,  "sch10": 0.083, "sch40": 0.113, "sch80": 0.154},
    "1":    {"od": 1.315,  "sch10": 0.109, "sch40": 0.133, "sch80": 0.179},
    "1.5":  {"od": 1.900,  "sch10": 0.109, "sch40": 0.145, "sch80": 0.200},
    "2":    {"od": 2.375,  "sch10": 0.109, "sch40": 0.154, "sch80": 0.218},
    "3":    {"od": 3.500,  "sch10": 0.120, "sch40": 0.216, "sch80": 0.300},
    "4":    {"od": 4.500,  "sch10": 0.120, "sch40": 0.237, "sch80": 0.337},
    "6":    {"od": 6.625,  "sch10": 0.134, "sch40": 0.280, "sch80": 0.432},
    "8":    {"od": 8.625,  "sch10": 0.148, "sch40": 0.322, "sch80": 0.500},
    "10":   {"od": 10.750, "sch10": 0.165, "sch40": 0.365, "sch80": 0.500},
    "12":   {"od": 12.750, "sch10": 0.180, "sch40": 0.375, "sch80": 0.500},
}

FITTING_TAKEOFFS_IN = {
    "1":   {"90_lr": 1.50,  "90_sr": 1.00,  "45_lr": 0.88, "tee_c": 1.50, "reducer": 2.00},
    "1.5": {"90_lr": 2.25,  "90_sr": 1.50,  "45_lr": 1.12, "tee_c": 2.25, "reducer": 2.50},
    "2":   {"90_lr": 3.00,  "90_sr": 2.00,  "45_lr": 1.38, "tee_c": 2.50, "reducer": 3.00},
    "3":   {"90_lr": 4.50,  "90_sr": 3.00,  "45_lr": 2.00, "tee_c": 3.38, "reducer": 3.50},
    "4":   {"90_lr": 6.00,  "90_sr": 4.00,  "45_lr": 2.50, "tee_c": 4.12, "reducer": 4.00},
    "6":   {"90_lr": 9.00,  "90_sr": 6.00,  "45_lr": 3.75, "tee_c": 5.62, "reducer": 5.50},
    "8":   {"90_lr": 12.00, "90_sr": 8.00,  "45_lr": 5.00, "tee_c": 7.00, "reducer": 6.00},
    "10":  {"90_lr": 15.00, "90_sr": 10.00, "45_lr": 6.25, "tee_c": 8.50, "reducer": 7.00},
    "12":  {"90_lr": 18.00, "90_sr": 12.00, "45_lr": 7.50, "tee_c": 10.00, "reducer": 8.00},
}

FLANGE_150_IN = {
    "2":  {"od": 6.00,  "bcd": 4.75,  "bolts": 4,  "stud_dia": 0.625, "thk": 0.75},
    "3":  {"od": 7.50,  "bcd": 6.00,  "bolts": 4,  "stud_dia": 0.625, "thk": 0.94},
    "4":  {"od": 9.00,  "bcd": 7.50,  "bolts": 8,  "stud_dia": 0.625, "thk": 0.94},
    "6":  {"od": 11.00, "bcd": 9.50,  "bolts": 8,  "stud_dia": 0.750, "thk": 1.00},
    "8":  {"od": 13.50, "bcd": 11.75, "bolts": 8,  "stud_dia": 0.750, "thk": 1.12},
    "10": {"od": 16.00, "bcd": 14.25, "bolts": 12, "stud_dia": 0.875, "thk": 1.19},
    "12": {"od": 19.00, "bcd": 17.00, "bolts": 12, "stud_dia": 0.875, "thk": 1.25},
}

def get_pipe_spec(nps: str, schedule: str = "sch40", metric: bool = True) -> Dict[str, float]:
    row = PIPE_SCHEDULES_IN[str(nps).replace('"', '').strip()]
    wall = row[schedule.lower()]
    od = row["od"]
    inner = od - 2.0 * wall
    wt_lb_ft = 10.69 * (od - wall) * wall
    scale = 25.4 if metric else 1.0
    return {
        "od": round(od * scale, 4),
        "id": round(inner * scale, 4),
        "wall": round(wall * scale, 4),
        "weight_lb_ft": round(wt_lb_ft, 3),
        "weight_kg_m": round(wt_lb_ft * 1.48816, 3),
    }

def solve_rolling_offset(rise: float, roll: float, elbow_deg: float = 45.0) -> Dict[str, float]:
    true_offset = math.hypot(rise, roll)
    rad = math.radians(elbow_deg)
    return {
        "true_offset": round(true_offset, 4),
        "travel": round(true_offset / math.sin(rad), 4),
        "advance": round(true_offset / math.tan(rad), 4),
    }

def solve_cut_length(center_to_center: float, takeoff_1: float, takeoff_2: float, weld_gap: float = 0.125) -> float:
    return round(center_to_center - takeoff_1 - takeoff_2 - (2.0 * weld_gap), 4)

def flange_bolt_angles_deg(bolt_count: int) -> Tuple[float, ...]:
    step = 360.0 / bolt_count
    start = step / 2.0
    return tuple(round(start + i * step, 4) for i in range(bolt_count))

def grade_student_mate(
    port_a_pos: Tuple[float, float, float],
    port_a_norm: Tuple[float, float, float],
    port_b_pos: Tuple[float, float, float],
    port_b_norm: Tuple[float, float, float],
    expected_gap_mm: float = 3.2,
    pos_tol_mm: float = 0.25,
) -> Dict[str, object]:
    dist = math.dist(port_a_pos, port_b_pos)
    dot = sum(a * b for a, b in zip(port_a_norm, port_b_norm))
    gap_err = abs(dist - expected_gap_mm)
    axial_err = abs(dot + 1.0)
    passed = (gap_err <= pos_tol_mm) and (axial_err <= 1e-3)
    score = max(0.0, 100.0 - (gap_err * 20.0) - (axial_err * 500.0))
    return {
        "passed": passed,
        "score": round(score, 1),
        "measured_gap_mm": round(dist, 4),
        "gap_error_mm": round(gap_err, 4),
        "axial_dot": round(dot, 6),
    }

def rodrigues_rotate(v: Tuple[float, float, float], k: Tuple[float, float, float], angle_deg: float) -> Tuple[float, float, float]:
    rad = math.radians(angle_deg)
    c, s = math.cos(rad), math.sin(rad)
    dot = v[0]*k[0] + v[1]*k[1] + v[2]*k[2]
    cx = k[1]*v[2] - k[2]*v[1]
    cy = k[2]*v[0] - k[0]*v[2]
    cz = k[0]*v[1] - k[1]*v[0]
    return (
        round(v[0]*c + cx*s + k[0]*dot*(1.0 - c), 6),
        round(v[1]*c + cy*s + k[1]*dot*(1.0 - c), 6),
        round(v[2]*c + cz*s + k[2]*dot*(1.0 - c), 6),
    )

def odd_angle_elbow_takeoff(nps: float, angle_deg: float, long_radius: bool = True) -> float:
    r = (1.5 if long_radius else 1.0) * nps
    return round(r * math.tan(math.radians(angle_deg) / 2.0), 4)

def saddle_cut_ordinates(header_od: float, branch_od: float, angle_deg: float = 90.0, steps: int = 8) -> Tuple[float, ...]:
    R, r = header_od / 2.0, branch_od / 2.0
    a = math.radians(angle_deg)
    out = []
    for i in range(steps):
        b = (2.0 * math.pi * i) / steps
        y = (1.0 / math.sin(a)) * (math.sqrt(max(0.0, R**2 - (r * math.sin(b))**2)) - r * math.cos(b) * math.cos(a))
        out.append(round(y, 4))
    return tuple(out)

def darcy_water_pressure_drop_psi(gpm: float, id_in: float, length_ft: float, roughness_in: float = 0.0018) -> Dict[str, float]:
    vel_fps = (0.4085 * gpm) / (id_in ** 2)
    d_ft = id_in / 12.0
    re = (vel_fps * d_ft) / 1.08e-5
    f = 0.25 / (math.log10((roughness_in / (3.7 * id_in)) + (5.74 / (re ** 0.9)))) ** 2
    head_ft = f * (length_ft / d_ft) * ((vel_fps ** 2) / (2.0 * 32.174))
    return {"velocity_fps": round(vel_fps, 3), "reynolds": round(re, 1), "friction_f": round(f, 5), "drop_psi": round(head_ft * 0.4335, 3)}

def barlow_min_wall_in(pressure_psi: float, od_in: float, allowable_stress_psi: float = 20000.0, weld_e: float = 1.0, y_coeff: float = 0.4, corrosion_in: float = 0.0625) -> float:
    tm = (pressure_psi * od_in) / (2.0 * (allowable_stress_psi * weld_e + pressure_psi * y_coeff))
    return round(tm + corrosion_in, 4)

def cnc_feeds_speeds(tool_dia_in: float, sfm: float, flutes: int, chip_load_in: float) -> Dict[str, float]:
    rpm = (sfm * 3.8197) / tool_dia_in
    ipm = rpm * flutes * chip_load_in
    return {"rpm": round(rpm, 1), "feed_ipm": round(ipm, 2), "feed_mm_min": round(ipm * 25.4, 1)}

def rotary_pipe_feed_deg_min(surface_feed_mm_min: float, pipe_od_mm: float) -> float:
    return round((surface_feed_mm_min / (math.pi * pipe_od_mm)) * 360.0, 2)

def planar_2link_ik(x: float, y: float, l1: float, l2: float, elbow_up: bool = True) -> Tuple[float, float]:
    r2 = x * x + y * y
    cos_q2 = max(-1.0, min(1.0, (r2 - l1 * l1 - l2 * l2) / (2.0 * l1 * l2)))
    sin_q2 = math.sqrt(max(0.0, 1.0 - cos_q2 * cos_q2)) * (-1.0 if elbow_up else 1.0)
    q2 = math.atan2(sin_q2, cos_q2)
    q1 = math.atan2(y, x) - math.atan2(l2 * sin_q2, l1 + l2 * cos_q2)
    return (round(math.degrees(q1), 4), round(math.degrees(q2), 4))

def quat_slerp(q0: Tuple[float, float, float, float], q1: Tuple[float, float, float, float], t: float) -> Tuple[float, float, float, float]:
    dot = sum(a * b for a, b in zip(q0, q1))
    if dot < 0.0:
        q1 = tuple(-b for b in q1)
        dot = -dot
    if dot > 0.9995:
        res = tuple(a + t * (b - a) for a, b in zip(q0, q1))
        n = math.sqrt(sum(c * c for c in res))
        return tuple(round(c / n, 6) for c in res)
    omega = math.acos(max(-1.0, min(1.0, dot)))
    so = math.sin(omega)
    w0, w1 = math.sin((1.0 - t) * omega) / so, math.sin(t * omega) / so
    return tuple(round(w0 * a + w1 * b, 6) for a, b in zip(q0, q1))

VALVE_F2F_150_IN = {
    "2": {"gate": 7.00,  "globe": 8.00,  "ball": 7.00,  "check": 8.00,  "butterfly": 1.69},
    "3": {"gate": 8.00,  "globe": 9.50,  "ball": 8.00,  "check": 9.50,  "butterfly": 1.81},
    "4": {"gate": 9.00,  "globe": 11.50, "ball": 9.00,  "check": 11.50, "butterfly": 2.06},
    "6": {"gate": 10.50, "globe": 16.00, "ball": 15.50, "check": 14.00, "butterfly": 2.19},
    "8": {"gate": 11.50, "globe": 19.50, "ball": 18.00, "check": 19.50, "butterfly": 2.38},
}

def control_valve_cv(gpm: float, delta_p_psi: float, sg: float = 1.0) -> float:
    return round(gpm * math.sqrt(sg / max(delta_p_psi, 1e-4)), 3)

def pump_npsh_and_bhp(gpm: float, total_head_ft: float, static_suction_ft: float, suction_friction_ft: float, vapor_head_ft: float = 0.8, atm_head_ft: float = 33.9, efficiency: float = 0.72, sg: float = 1.0) -> Dict[str, float]:
    npsha = atm_head_ft + static_suction_ft - suction_friction_ft - vapor_head_ft
    bhp = (gpm * total_head_ft * sg) / (3960.0 * max(efficiency, 0.05))
    return {"npsha_ft": round(npsha, 2), "brake_hp": round(bhp, 2)}

def rdp_simplify_2d(points: Tuple[Tuple[float, float], ...], epsilon: float = 4.0) -> Tuple[Tuple[float, float], ...]:
    if len(points) < 3:
        return tuple(points)
    x1, y1 = points[0]
    x2, y2 = points[-1]
    dx, dy = x2 - x1, y2 - y1
    denom = math.hypot(dx, dy)
    max_d, idx = -1.0, 0
    for i in range(1, len(points) - 1):
        px, py = points[i]
        d = math.hypot(px - x1, py - y1) if denom < 1e-9 else abs(dy * px - dx * py + x2 * y1 - y2 * x1) / denom
        if d > max_d:
            max_d, idx = d, i
    if max_d > epsilon:
        left = rdp_simplify_2d(points[: idx + 1], epsilon)
        right = rdp_simplify_2d(points[idx:], epsilon)
        return left[:-1] + right
    return (points[0], points[-1])

def snap_fitting_angle_deg(raw_deg: float, tol_deg: float = 12.0) -> float:
    for target in (0.0, 22.5, 30.0, 45.0, 60.0, 90.0):
        if abs(raw_deg - target) <= tol_deg:
            return target
    return round(raw_deg, 2)

def ray_plane_intersect(
    ray_orig: Tuple[float, float, float],
    ray_dir: Tuple[float, float, float],
    plane_pt: Tuple[float, float, float],
    plane_norm: Tuple[float, float, float],
) -> Tuple[float, float, float]:
    denom = sum(d * n for d, n in zip(ray_dir, plane_norm))
    if abs(denom) < 1e-7:
        return plane_pt
    t = sum((p - o) * n for p, o, n in zip(plane_pt, ray_orig, plane_norm)) / denom
    return tuple(round(o + t * d, 4) for o, d in zip(ray_orig, ray_dir))
