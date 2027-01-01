#include "MetaballFieldSampler.h"
#include "Engine/Core/Math/Quaternion.h"
#include "Engine/Core/Math/Math.h"

MetaballFieldSource* MetaballFieldSampler::Active = nullptr;

float MetaballFieldSampler::Evaluate(const MetaballFieldGpuData& data, const Vector3& position)
{
    float sum = 0.0f;
    const uint32 count = data.ElementCount < METABALL_FIELD_MAX_ELEMENTS ? data.ElementCount : METABALL_FIELD_MAX_ELEMENTS;
    for (uint32 i = 0; i < count; i++)
    {
        const MetaballFieldElementData& e = data.Elements[i];

        // 逆旋转 = 共轭（填充侧已归一化），等价于 HLSL 的 QuatRotateVector(conj(rot), v)
        const Quaternion invRot(-e.Rot.X, -e.Rot.Y, -e.Rot.Z, e.Rot.W);
        Vector3 local = invRot * (position - Vector3(e.PosType.X, e.PosType.Y, e.PosType.Z));
        local = Vector3(local.X * e.InvScale.X, local.Y * e.InvScale.Y, local.Z * e.InvScale.Z);

        const float sizeX = e.SizeStiff.X, sizeY = e.SizeStiff.Y, sizeZ = e.SizeStiff.Z;
        const int32 type = (int32)e.PosType.W;
        Vector3 d;
        switch (type)
        {
        case 1: // Capsule
            d = Vector3(local.X - Math::Clamp(local.X, -sizeX, sizeX), local.Y, local.Z);
            break;
        case 2: // Ellipsoid
            d = Vector3(local.X / sizeX, local.Y / sizeY, local.Z / sizeZ);
            break;
        case 3: // Cube
            d = Vector3(local.X - Math::Clamp(local.X, -sizeX, sizeX),
                local.Y - Math::Clamp(local.Y, -sizeY, sizeY),
                local.Z - Math::Clamp(local.Z, -sizeZ, sizeZ));
            break;
        case 4: // Plane
            d = Vector3(Math::Max(0.0f, Math::Abs(local.X) - sizeX),
                Math::Max(0.0f, Math::Abs(local.Y) - sizeY),
                local.Z);
            break;
        default: // Ball
            d = local;
            break;
        }

        const float n2 = Vector3::Dot(d, d) * e.ScaleR.W;
        const float w = 1.0f - n2;
        if (w > 0.0f)
            sum += e.SizeStiff.W * w * w * w;
    }
    return sum - data.Threshold;
}
