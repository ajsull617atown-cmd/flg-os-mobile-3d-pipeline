# FLG Procedural Pillar 04: UV-Free Triplanar Mapping & Screen-Space Bump Normals
## Seamless Triplanar Projection for Parametric CAD
- Blend `XY`, `XZ`, and `YZ` procedural samples using sharp power weights of world normal `N`:
  `vec3 w = pow(abs(N), vec3(4.0)); w /= (w.x + w.y + w.z + 1e-5);`
  `vec3 color = texYZ * w.x + texXZ * w.y + texXY * w.z;`
## Zero-Extra-Sample Height-to-Normal (`dFdx` / `dFdy`)
- Perturb surface normal `N` from any procedural height scalar `H` without extra noise taps:
  `vec3 dPdx = dFdx(worldPos), dPdy = dFdy(worldPos);`
  `float dHdx = dFdx(H), dHdy = dFdy(H);`
  `vec3 r1 = cross(dPdy, N), r2 = cross(N, dPdx);`
  `float det = dot(dPdx, r1);`
  `vec3 perturbedN = normalize(abs(det) * N - sign(det) * (dHdx * r1 + dHdy * r2));`
