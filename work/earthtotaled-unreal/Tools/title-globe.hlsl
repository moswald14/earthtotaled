// M_TitleGlobe custom expression body (float4). This is a shaded sphere on a
// transparent Canvas quad, not a screenshot or a WebView.
// Inputs: UV, EarthTexture, CenterLongitude, CenterLatitude,
//         AnimationTime (seconds), AnimateConflict (0/1).
// EarthTextureSampler is supplied by Unreal for the texture-object input.
const float ET_TITLE_PI = 3.14159265358979323846;
const float ET_TITLE_RADIANS = ET_TITLE_PI / 180.0;
float2 screen = float2((UV.x - 0.5) / 0.467, (0.5 - UV.y) / 0.467);
float radius2 = dot(screen, screen);
float edgeWidth = max(fwidth(radius2), 0.001);
if (radius2 >= 1.0)
{
    return float4(0.0, 0.0, 0.0, 0.0);
}

// Inverse orthographic projection; these are also the HUD pin conventions.
float forward = sqrt(max(0.0, 1.0 - radius2));
float cameraLatitude = clamp(CenterLatitude, -89.0, 89.0) * ET_TITLE_RADIANS;
float cameraSin = sin(cameraLatitude);
float cameraCos = cos(cameraLatitude);
float latitude = asin(clamp(screen.y * cameraCos + forward * cameraSin, -1.0, 1.0));
float longitude = atan2(screen.x, forward * cameraCos - screen.y * cameraSin)
    + CenterLongitude * ET_TITLE_RADIANS;
float2 earthUV = float2(frac(longitude / (2.0 * ET_TITLE_PI) + 0.5), 0.5 - latitude / ET_TITLE_PI);
float3 terrain = Texture2DSampleLevel(EarthTexture, EarthTextureSampler, earthUV, 0).rgb;
float lighting = clamp(0.36 + dot(float3(screen, forward), float3(-0.45, 0.45, 0.78)) * 0.76,
    0.25, 1.16);
float3 color = terrain * lighting;
float latitudeScale = max(cos(latitude), 0.2);
float2 degrees = float2(earthUV.x * 360.0 - 180.0, 90.0 - earthUV.y * 180.0);

// Fixed decorative territories from the approved title prototype. These do not
// claim to be other players, online activity, or simulated campaign state.
const float2 citySites[15] = {
    float2(-122,39), float2(-87,43), float2(-74,40), float2(-99,19),
    float2(-46,-23), float2(0,51), float2(14,49), float2(32,54),
    float2(31,30), float2(77,29), float2(115,39), float2(121,31),
    float2(139,36), float2(151,-33), float2(18,-34)
};
[unroll]
for (int city = 0; city < 15; ++city)
{
    float2 delta = degrees - citySites[city];
    delta.x = (frac(delta.x / 360.0 + 0.5) - 0.5) * 360.0 * latitudeScale;
    float distance2 = dot(delta, delta);
    [branch]
    if (distance2 < 49.0)
    {
        float envelope = saturate(1.0 - distance2 / 49.0);
        float2 cell = floor(delta * 1.8);
        float2 tile = abs(frac(delta * 1.8) - 0.5);
        float occupancy = frac(sin(dot(cell + city * 11.0, float2(127.1,311.7))) * 43758.5453);
        float buildings = (1.0 - step(0.31, tile.x)) * (1.0 - step(0.34, tile.y))
            * step(0.28, occupancy);
        float roads = 1.0 - smoothstep(0.015, 0.055, min(tile.x, tile.y));
        float glow = envelope * envelope * (0.13 + buildings * 0.75 + roads * 0.08);
        color += float3(0.11, 0.51, 0.82) * glow;
    }
}

const float2 hiveSites[12] = {
    float2(-40,15), float2(-31,-20), float2(-115,5), float2(-155,-25),
    float2(-76,-34), float2(3,14), float2(25,-12), float2(64,-27),
    float2(90,8), float2(161,20), float2(109,-42), float2(-17,55)
};
[unroll]
for (int hive = 0; hive < 12; ++hive)
{
    float2 delta = degrees - hiveSites[hive];
    delta.x = (frac(delta.x / 360.0 + 0.5) - 0.5) * 360.0 * latitudeScale;
    float distance2 = dot(delta, delta);
    [branch]
    if (distance2 < 64.0)
    {
        float distance = sqrt(max(distance2, 0.0001));
        float angle = atan2(delta.y, delta.x);
        float envelope = saturate(1.0 - distance2 / 64.0);
        float tendrils = pow(saturate(0.5 + 0.5 * cos(angle * 7.0 + distance * 0.8 + hive)), 10.0);
        float chambers = pow(saturate(0.5 + 0.5 * cos(distance * 3.2 + angle * 2.0)), 6.0);
        float glow = envelope * envelope * (0.1 + tendrils * 0.5 + chambers * 0.23);
        color += float3(0.72, 0.24, 0.06) * glow;
    }
}

const float2 battleSites[8] = {
    float2(-35,24), float2(-43,-22), float2(8,25), float2(30,5),
    float2(84,19), float2(135,25), float2(-102,21), float2(-142,-16)
};
[unroll]
for (int battle = 0; battle < 8; ++battle)
{
    float2 delta = degrees - battleSites[battle];
    delta.x = (frac(delta.x / 360.0 + 0.5) - 0.5) * 360.0 * latitudeScale;
    float distance2 = dot(delta, delta);
    [branch]
    if (distance2 < 9.0)
    {
        float pulse = pow(saturate(sin(AnimationTime * 1.2 + battle * 2.8)), 5.0)
            * saturate(AnimateConflict);
        float glow = pow(saturate(1.0 - distance2 / 9.0), 3.0) * pulse;
        color += float3(0.9, 0.46, 0.14) * glow * 0.65;
    }
}

// Never brighten the whole screen; only the finite, opaque planetary disk.
float opacity = saturate((1.0 - radius2) / edgeWidth);
// Restrained color precision belongs to the sphere; text and the wordmark stay native.
return float4(round(saturate(color) * 63.0) / 63.0, opacity);
