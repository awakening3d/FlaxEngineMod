// Metaball field sampling for GPU particles (custom engine extension).
// The layout of MetaballFieldData must match MetaballFieldGpuData in MetaballFieldSampler.h.

#define METABALL_FIELD_MAX_ELEMENTS 64

// Must match MetaballElementType in Engine/Utilities/Metaball/MetaballTypes.h
// (Ball = 0, Capsule, Ellipsoid, Cube, Plane)
#define METABALL_TYPE_BALL      0
#define METABALL_TYPE_CAPSULE   1
#define METABALL_TYPE_ELLIPSOID 2
#define METABALL_TYPE_CUBE      3
#define METABALL_TYPE_PLANE     4

struct MetaballFieldElement
{
    float4 PosType;     // xyz: position (field local space), w: type
    float4 Rot;         // quaternion xyzw
    float4 ScaleR;      // xyz: Scale, w: invRadius^2
    float4 SizeStiff;   // xyz: Size, w: Stiffness
    float4 InvScale;    // xyz: 1/abs(Scale)
};

struct MetaballFieldData
{
    uint ElementCount;
    float Threshold;
    float2 Padding;
    MetaballFieldElement Elements[METABALL_FIELD_MAX_ELEMENTS];
};

// Kernel distance: mirrors MetaballBall/Capsule/Ellipsoid/Cube/Plane::Evaluate on CPU
float3 MetaballCoreDist(const in MetaballFieldElement e, float3 posLocal)
{
    const uint type = (uint)e.PosType.w;
    const float3 size = e.SizeStiff.xyz;

    if (type == METABALL_TYPE_CUBE)
        return posLocal - clamp(posLocal, -size, size);
    if (type == METABALL_TYPE_PLANE)
        return float3(max(0.0f, abs(posLocal.x) - size.x), max(0.0f, abs(posLocal.y) - size.y), posLocal.z);
    if (type == METABALL_TYPE_CAPSULE)
        return float3(posLocal.x - clamp(posLocal.x, -size.x, size.x), posLocal.y, posLocal.z);
    if (type == METABALL_TYPE_ELLIPSOID)
        return posLocal / size;   // size 各轴 > 0 由填充侧保证

    return posLocal;              // METABALL_TYPE_BALL
}

// Field value at position: >0 inside, 0 on iso-surface, <0 outside (Threshold already subtracted)
float SampleMetaballField(const in MetaballFieldData data, float3 position)
{
    float sum = 0.0f;

    [loop]
    for (uint i = 0; i < data.ElementCount; i++)
    {
        const MetaballFieldElement e = data.Elements[i];

        // Mirror of CPU EvalKernel: invalid radius (<= 0) contributes nothing.
        // Without this guard n2 becomes 0 -> w = 1 -> full stiffness everywhere.
        const float invRadius2 = e.ScaleR.w;
        if (invRadius2 <= 0.0f)
            continue;

        // Inverse rotation = conjugate (rotation is normalized on fill side)
        const float3 local = QuatRotateVector(float4(-e.Rot.xyz, e.Rot.w), position - e.PosType.xyz) * e.InvScale.xyz;
        const float3 d = MetaballCoreDist(e, local);

        const float n2 = dot(d, d) * invRadius2;
        const float w = 1.0f - n2;
        if (w > 0.0f)
            sum += e.SizeStiff.w * w * w * w;      // Stiffness * w^3
    }
	
    return sum - data.Threshold;
}
