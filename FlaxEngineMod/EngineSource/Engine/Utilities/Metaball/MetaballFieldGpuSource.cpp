#include "MetaballFieldGpuSource.h"
#include "MetaballCube.h"
#include "MetaballPlane.h"
#include "MetaballCapsule.h"
#include "MetaballEllipsoid.h"
#include "Engine/Core/Log.h"

void MetaballFieldGpuSource::FillGpuData(MetaballFieldGpuData& data) const
{
    Platform::MemoryClear(&data, sizeof(data));
    if (_field == nullptr)
        return;

    data.Threshold = _field->Threshold;

    uint32 count = 0;
    const int32 elementsCount = _field->GetElementCount();
    for (int32 i = 0; i < elementsCount; i++)
    {
        const MetaballElement* e = _field->GetElement(i);
        if (e == nullptr)
            continue;

        // Radius 无效的元素在 CPU 端贡献恒为 0，直接剔除
        const float radius = e->GetRadius();
        if (radius <= ZeroTolerance)
            continue;

        // Size 口径按类型取（与各子类 Evaluate 对应）
        const MetaballElementType type = e->GetType();
        Vector3 size = Vector3::Zero;
        switch (type)
        {
        case MetaballElementType::Ball:
            break;
        case MetaballElementType::Cube:
            size = static_cast<const MetaballCube*>(e)->Size;
            break;
        case MetaballElementType::Plane:
        {
            const auto plane = static_cast<const MetaballPlane*>(e);
            size = Vector3(plane->SizeX, plane->SizeY, 0.0f);
            break;
        }
        case MetaballElementType::Capsule:
            size = Vector3(static_cast<const MetaballCapsule*>(e)->SizeX, 0.0f, 0.0f);
            break;
        case MetaballElementType::Ellipsoid:
            size = static_cast<const MetaballEllipsoid*>(e)->Size;
            // CPU 端 Size 任一轴 <= 0 时该元素贡献 0；shader 里会除零，必须剔除
            if (size.X <= ZeroTolerance || size.Y <= ZeroTolerance || size.Z <= ZeroTolerance)
                continue;
            break;
        default:
            continue;
        }

        if (count >= METABALL_FIELD_MAX_ELEMENTS)
        {
            if (!_overflowWarned)
            {
                _overflowWarned = true;
                LOG(Warning, "Metaball field has more than {0} elements, GPU particles sampling ignores the rest (field bounds: {1})", METABALL_FIELD_MAX_ELEMENTS, _field->GetBounds().ToString());
            }
            break;
        }

        // 逆旋转在 shader 端用共轭，要求旋转已归一化
        Quaternion rot = e->Rotation;
        rot.Normalize();

        // 逆缩放按绝对值取（与 MetaballElement::Prepare 同口径）
        const Vector3 absScale(Math::Abs(e->Scale.X), Math::Abs(e->Scale.Y), Math::Abs(e->Scale.Z));
        const Vector3 invScale(
            absScale.X > ZeroTolerance ? 1.0f / absScale.X : 0.0f,
            absScale.Y > ZeroTolerance ? 1.0f / absScale.Y : 0.0f,
            absScale.Z > ZeroTolerance ? 1.0f / absScale.Z : 0.0f);

        const float invRadius = 1.0f / radius;
        const float invRadius2 = invRadius * invRadius;

        MetaballFieldElementData& dst = data.Elements[count++];
        dst.PosType = Float4(e->Position, (float)type);
        dst.Rot = Float4(rot.X, rot.Y, rot.Z, rot.W);
        dst.ScaleR = Float4(e->Scale, invRadius2);
        dst.SizeStiff = Float4(size, e->Stiffness);
        dst.InvScale = Float4(invScale, 0.0f);
    }

    data.ElementCount = count;
}
