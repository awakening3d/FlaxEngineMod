#include "MetaballPlane.h"

void MetaballPlane::Prepare()
{
    MetaballElement::Prepare();
    SetRadius(Radius);
    _aabb = BoundingBox(
        Vector3(-SizeX, -SizeY, -Radius),
        Vector3(SizeX, SizeY, Radius));
    UpdateWorldAABB();
}

float MetaballPlane::Evaluate(const Vector3& worldPoint) const
{
    Vector3 local = ToLocal(worldPoint);
    float dz = Math::Max(0.0f, Math::Abs(local.Z) - Radius);
    float n = dz * _invRadius;
    if (n >= 1.0f) return 0.0f;
    float w = 1.0f - n * n;
    return Stiffness * w * w;
}

#if USE_EDITOR
#include "Engine/Debug/DebugDraw.h"

void MetaballPlane::DebugDraw(const Transform* parentTransform) const
{
    const Color color = Stiffness < 0.0f ? Color::Red : Color::Green;
}
#endif
