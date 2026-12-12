#version 450

layout(push_constant) uniform StudioPBRBaseline {
    float target_roughness;     // 0.362
    float safe_max_emission;    // 2.17
    float dark_studio_contrast; // 0.46
    float max_albedo;           // 0.85
} pc;

layout(location = 0) in vec3 inNormal;
layout(location = 1) in vec3 inViewDir;
layout(location = 2) in vec3 inBaseColor;
layout(location = 3) in float inEmitStrength;

layout(location = 0) out vec4 outColor;

void main() {
    vec3 albedo = min(inBaseColor, vec3(pc.max_albedo));
    float roughness = clamp(pc.target_roughness, 0.05, 0.85);
    float emit = min(inEmitStrength, pc.safe_max_emission);

    vec3 N = normalize(inNormal);
    vec3 V = normalize(inViewDir);
    float ndotv = max(dot(N, V), 0.0);

    float rim = pow(1.0 - ndotv, 3.0) * pc.dark_studio_contrast;
    vec3 lit = albedo * (ndotv + rim) + (albedo * emit);

    outColor = vec4(lit / (1.0 + lit), 1.0);
}
