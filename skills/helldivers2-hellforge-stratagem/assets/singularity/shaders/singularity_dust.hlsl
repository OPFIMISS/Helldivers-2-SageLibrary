#include "hellforge_shader_transparent.hlsli"
#include "singularity_common.hlsli"

Out main(In i)
{
    float2 p = sg_orient((hf_uv(i) * 2.0 - 1.0) * 3.35);
    float r = length(p);
    clip(r - 1.04);
    clip(3.3 - r);
    float time = fmod(hf_time(), 512.0);
    float angle = atan2(p.y * 2.5, p.x);
    float orbit = length(float2(p.x, p.y * 2.5));
    float spiral = angle + time * 1.25 + log(max(orbit, 0.2)) * 3.0;
    float2 cell = float2(spiral * 6.0, orbit * 4.0 + time * 1.8);
    float2 f = frac(cell) - 0.5;
    float seed = sg_hash(floor(cell));
    float spark = sg_band(f.x, 0.025 + seed * 0.035) * sg_band(f.y, 0.12);
    spark *= smoothstep(0.48, 0.85, seed);
    float wisps = pow(saturate(0.5 + 0.5 * sin(spiral * 8.0 + orbit * 3.0)), 16.0);
    wisps *= 0.025 * sg_band(orbit - 2.15, 0.8);
    float fade = smoothstep(1.1, 1.45, orbit) * (1.0 - smoothstep(2.4, 3.2, orbit));
    float alpha = saturate((spark + wisps) * fade) * hf_soft(i, 0.3);
    return hf_transparent(i, SG_WHITE * 3.0, alpha);
}
