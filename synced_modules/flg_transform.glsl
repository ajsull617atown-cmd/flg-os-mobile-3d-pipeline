layout(push_constant) uniform FlgObjectTransform {
    vec4 position;
    vec4 rotation;
    vec4 scale;
} flgObject;

vec3 flgRotateXYZ(vec3 p, vec3 r) {
    float cx = cos(r.x), sx = sin(r.x);
    float cy = cos(r.y), sy = sin(r.y);
    float cz = cos(r.z), sz = sin(r.z);

    p = vec3(p.x, cx*p.y - sx*p.z, sx*p.y + cx*p.z);
    p = vec3(cy*p.x + sy*p.z, p.y, -sy*p.x + cy*p.z);
    p = vec3(cz*p.x - sz*p.y, sz*p.x + cz*p.y, p.z);
    return p;
}
