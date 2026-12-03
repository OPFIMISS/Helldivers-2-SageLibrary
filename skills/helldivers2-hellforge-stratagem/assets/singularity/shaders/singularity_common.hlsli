#ifndef LIULI_SINGULARITY_COMMON
#define LIULI_SINGULARITY_COMMON
#ifndef SG_DETAIL
#define SG_DETAIL 2
#endif

static const float SG_PI = 3.14159265359;
static const float3 SG_GOLD = float3(1.0, 0.68, 0.27);
static const float3 SG_WHITE = float3(1.0, 0.94, 0.76);

float sg_hash(float2 p)
{
    p = frac(p * float2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return frac(p.x * p.y);
}

float sg_noise(float2 p)
{
    float2 cell = floor(p), f = frac(p);
    f = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(sg_hash(cell), sg_hash(cell + float2(1, 0)), f.x),
                lerp(sg_hash(cell + float2(0, 1)), sg_hash(cell + 1), f.x), f.y);
}

float sg_filtered_noise(float2 p)
{
    float footprint = max(length(ddx(p)), length(ddy(p)));
    return lerp(sg_noise(p), 0.5, smoothstep(0.45, 1.6, footprint));
}

float sg_band(float distance, float width)
{
    float a = distance / max(width, 0.0001);
    return exp2(-a * a * 1.442695);
}

// Periodic angular coordinates keep the flowing texture continuous at atan2's seam.
float3 sg_disc(float r, float angle, float time, out float density)
{
    // Bounded shear avoids ever-finer bands as the mission clock grows.
    float flow = angle + time * 0.72 + sin(time * 0.4 + r * 2.8) * 0.46;
    float2 orbit = float2(cos(flow), sin(flow));
    float turbulence = sg_noise(orbit * 2.8 + r * float2(2.9, 4.1));
    float warp = (turbulence - 0.5) * 0.24;
    float clumps = turbulence;
#if SG_DETAIL > 0
    clumps = sg_noise(orbit * 5.0 + r * float2(6.0, 1.7));
#endif
    float bands = sg_filtered_noise(float2((r + warp) * 15.0, orbit.x * 3.2));
    bands *= sg_filtered_noise(float2((r + warp) * 9.0, orbit.y * 3.2));
#if SG_DETAIL > 0
    float fine = sg_filtered_noise(float2((r + warp) * 36.0, orbit.x * 6.0 + orbit.y * 3.0));
    bands = bands * 0.74 + fine * fine * 0.26;
#endif
    float strands = smoothstep(0.18, 0.63, bands);
    float radial = smoothstep(1.01, 1.15, r) * (1.0 - smoothstep(2.1, 3.16, r + warp * 1.8));
    float haze = (0.32 + 0.68 * turbulence) * (0.42 + clumps * 0.58);
    density = saturate(radial * (haze * 0.52 + strands * 0.70));
    float hot = saturate(0.32 + (2.8 - r) * 0.22 + strands * 0.52);
    float3 color = lerp(SG_GOLD * 0.38, SG_WHITE, hot);
    return color * radial * (haze * 0.70 + strands * (0.95 + clumps * 2.5));
}

float2 sg_orient(float2 p)
{
    float2 up = float2(hf_camera_right().z, hf_camera_up().z);
    up *= rsqrt(max(dot(up, up), 0.0001));
    return float2(dot(p, float2(up.y, -up.x)), dot(p, up));
}
#endif
