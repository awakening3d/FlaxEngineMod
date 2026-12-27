#include "MetaballCube.h"

void MetaballCube::Prepare()
{
    MetaballElement::Prepare();
    SetRadius(Radius);
    const Vector3 extent = Size + Vector3(Radius);
    _aabb = BoundingBox(-extent, extent);
    UpdateWorldAABB();
}

float MetaballCube::Evaluate(const Vector3& worldPoint) const
{
    Vector3 local = ToLocal(worldPoint);
    Vector3 d(
        Math::Max(0.0f, Math::Abs(local.X) - Size.X),
        Math::Max(0.0f, Math::Abs(local.Y) - Size.Y),
        Math::Max(0.0f, Math::Abs(local.Z) - Size.Z));
    float n = d.Length() * _invRadius;
    if (n >= 1.0f) return 0.0f;
    float w = 1.0f - n * n;
    return Stiffness * w * w;
}

#if USE_EDITOR
#include "Engine/Debug/DebugDraw.h"

void MetaballCube::DebugDraw(const Transform* parentTransform) const
{
    const Color color = Stiffness < 0.0f ? Color::Red : Color::Green;
}
#endif
