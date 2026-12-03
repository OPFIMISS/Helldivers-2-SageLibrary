#include "hellforge_shader_refract.hlsli"
#include "singularity_common.hlsli"

Out main(In i)
{
    float2 local = (hf_uv(i) * 2.0 - 1.0) * 3.35;
    float2 p = sg_orient(local);
    float r = length(p);
    clip(3.3 - r);
    float time = fmod(hf_time(), 512.0);
    float aa = max(fwidth(r), 0.003);
    float2 screen = hf_screen(i);

    // Convert local lens displacement into screen UV using the billboard's derivatives.
    float2 lx = ddx(local), ly = ddy(local);
    float determinant = lx.x * ly.y - lx.y * ly.x;
    determinant = (determinant < 0.0 ? -1.0 : 1.0) * max(abs(determinant), 0.00000001);
    float2 du = (ddx(screen) * ly.y - ddy(screen) * lx.y) / determinant;
    float2 dv = (ddy(screen) * lx.x - ddx(screen) * ly.x) / determinant;
    float falloff = (1.0 - smoothstep(1.25, 3.1, r));
    float bend = 0.36 * falloff / max(r * r, 0.65);
    float2 offset = (local.x * du + local.y * dv) * bend;
    float2 bent = hf_bend(i, screen, offset);
    float3 scene = hf_scene(bent);
#if SG_DETAIL == 2
    if (r > 0.87 && r < 1.65)
    {
        float2 fringe = offset * 0.022;
        scene.r = hf_scene(hf_bend(i, screen, offset + fringe)).r;
        scene.b = hf_scene(hf_bend(i, screen, offset - fringe)).b;
    }
#endif
    // The horizon is truly black and the thin photon ring is independent of scene lighting.
    float shadow = smoothstep(0.855 - aa, 0.885 + aa, r);
    scene *= shadow * (1.0 - 0.24 * sg_band(r - 1.02, 0.20));
    float photon = sg_band(r - 0.898, max(0.007, aa * 0.7));
    float glow = sg_band(r - 0.918, 0.034);
    scene += SG_WHITE * photon * 3.4 + SG_GOLD * glow * 0.24;

    // Direct disc, and its rear image bent over/under the event horizon.
    float inclination = clamp(0.30 + abs(hf_camera_forward().z) * 0.48, 0.30, 0.78);
    float discY = p.y + 0.12 - p.x * 0.075;
    float2 d = float2(p.x, discY / inclination);
    float dr = length(d);
    float angle = atan2(d.y, d.x);
    float density;
    float3 disc = sg_disc(dr, angle, time, density);
    float front = 1.0 - smoothstep(-0.035, 0.04, discY);
    float visible = lerp(shadow, 1.0, front);
    float beaming = 1.0 + 0.30 * clamp(p.x / max(dr, 0.1), -1.0, 1.0);
    scene *= 1.0 - density * visible * 0.62;
    scene += disc * beaming * visible * 1.15;

    float arcR = length(float2(p.x, p.y * 0.97));
    float arcAngle = atan2(p.y, p.x);
    float upper = smoothstep(-0.02, 0.32, p.y);
    float3 rear;
#if SG_DETAIL > 0
    float arcDensity;
    rear = sg_disc(1.06 + (arcR - 0.92) * 7.0, arcAngle, time, arcDensity);
#else
    rear = SG_WHITE * sg_band(arcR - 1.035, 0.09);
#endif
    scene += rear * upper * shadow * 0.64;
    // Only a faint secondary image below: no bright vertical "wire hoop".
    float lower = sg_band(arcR - 0.96, 0.012 + aa) * smoothstep(0.1, 0.65, -p.y);
    scene += SG_GOLD * lower * 0.12;

    // A low-energy, anisotropic halo avoids turning the whole effect into a white ball.
    float halo = sg_band(length(float2(p.x * 0.5, p.y * 2.8)) - 1.05, 0.56);
    scene += SG_GOLD * halo * 0.025 * shadow;
    return hf_refract(i, scene);
}
