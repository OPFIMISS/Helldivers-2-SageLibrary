#include "hellforge_shader_transparent.hlsli"
#include "singularity_common.hlsli"

Out main(In i)
{
    float2 p = (hf_uv(i) * 2.0 - 1.0) * 3.35;
    float r = length(p);
    float2 dx = ddx(i.obj.xz), dy = ddy(i.obj.xz);
    float localStep = max(length(dx) + length(dy), 0.00001);
    float scale = (length(ddx(i.world)) + length(ddy(i.world))) / localStep;
    float progress = saturate(scale / 1.8);
    float fade = (1.0 - progress) * (1.0 - progress);
    float angle = atan2(p.y, p.x);
    float rim = sg_band(r - 1.9, 0.035 + progress * 0.07);
    float halo = sg_band(r - 1.85, 0.18) * 0.15;
    float rays = pow(saturate(sin(angle * 23.0 + sg_noise(p * 4.0) * 3.0)), 16.0);
    rays *= sg_band(r - 1.65, 0.55) * 0.35;
    float flash = 0.1 / (r * r + 0.006);
    flash *= saturate(1.0 - scale * 5.0);
    float streak = sg_band(p.y, 0.018) * sg_band(p.x, 1.3) * saturate(1.0 - scale * 4.0);
    float brightness = (rim + halo + rays) * fade + flash + streak;
    clip(brightness - 0.003);
    return hf_transparent(i, SG_WHITE * 6.0, saturate(brightness) * hf_soft(i, 0.15));
}
