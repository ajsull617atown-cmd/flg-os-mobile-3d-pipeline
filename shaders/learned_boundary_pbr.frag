#version 450
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outColor;

layout(push_constant) uniform PC {
    float roughness;
    float max_emit;
    float dark_contrast;
    float time;
} pc;

vec3 evalBoundaryField(vec2 uv, vec2 c, int maxIter) {
    vec2 z = uv * 2.4 - 1.2;
    int i = 0;
    for (; i < maxIter && dot(z, z) <= 4.0; ++i) {
        z = vec2(z.x * z.x - z.y * z.y, 2.0 * z.x * z.y) + c;
    }
    float t = float(i) / float(maxIter);
    return mix(vec3(0.04, 0.08, 0.14), vec3(0.15, 0.85, 1.0), smoothstep(0.0, 0.85, t));
}

void main() {
    vec2 c = vec2(-0.745 + 0.04 * sin(pc.time * 0.5), 0.113 + 0.04 * cos(pc.time * 0.5));
    vec3 field = evalBoundaryField(vUV, c, 32);
    float spec = pow(max(0.0, 1.0 - abs(vUV.y - 0.5) * 2.0), mix(16.0, 2.0, clamp(pc.roughness, 0.05, 1.0)));
    vec3 base = pow(field, vec3(1.0 + pc.dark_contrast));
    vec3 emissive = base * pc.max_emit + vec3(spec * (1.0 - pc.roughness));
    outColor = vec4(emissive / (1.0 + emissive * 0.25), 1.0);
}
