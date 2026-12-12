# FLG Robotics Pillar 03: 6-DOF Denavit-Hartenberg (DH) & Inverse Kinematics
## Homogeneous Transform & DH Parameter Chain
- Each robot joint `i` transforms frame `i-1` to `i` via 4 standard DH parameters `(theta_i, d_i, a_i, alpha_i)`:
  `T_i = Rot_Z(theta_i) * Trans_Z(d_i) * Trans_X(a_i) * Rot_X(alpha_i)`.
- Forward Kinematics TCP Pose: `T_base_to_tcp = T_1 * T_2 * T_3 * T_4 * T_5 * T_6 * T_tool_offset`.
## Pieper Wrist-Decoupled Inverse Kinematics (6-DOF Spherical Wrist)
- Step 1 (Wrist Center `P_wc`): Subtract wrist length `d_6` along desired TCP approach vector `z_tcp`:
  `P_wc = P_tcp - d_6 * z_tcp`.
- Step 2 (Base & Arm `theta_1, theta_2, theta_3`): Solve `theta_1 = atan2(P_wc.y, P_wc.x)`, then solve planar 2-link elbow-up/elbow-down triangle (`a_2, a_3`) using Law of Cosines for `theta_2` and `theta_3`.
- Step 3 (Spherical Wrist `theta_4, theta_5, theta_6`): Compute `R_3_6 = transpose(R_0_3) * R_0_6` and extract ZYZ Euler angles; guard against wrist singularity when `sin(theta_5) -> 0` (`theta_5 ~ 0 deg`).
