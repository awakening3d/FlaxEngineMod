#include "MetaballBall.h"

void MetaballBall::Prepare()
{
    MetaballElement::Prepare();
    SetRadius(Radius);
    _aabb = BoundingBox(-Vector3(Radius), Vector3(Radius));
    UpdateWorldAABB();
}

float MetaballBall::Evaluate(const Vector3& worldPoint) const
{
    Vector3 local = ToLocal(worldPoint);
    float n = local.Length() * _invRadius;
    if (n >= 1.0f) return 0.0f;
    float w = 1.0f - n * n;
    return Stiffness * w * w;
}

#if USE_EDITOR
    #include "Engine/Debug/DebugDraw.h"
    #include "Engine/Core/Math/Matrix.h"

void MetaballBall::DebugDraw(const Transform* parentTransform) const
{
    Vector3 worldPos = Position;
    Quaternion worldRot = Rotation;
    Vector3 worldScale = Scale;

    if (parentTransform != nullptr)
        CombineWithParent(*parentTransform, worldPos, worldRot, worldScale);

    const Color color = Stiffness < 0.0f ? Color::Red : Color::Green;

    // 完整变换：缩放（椭球半轴）-> 旋转 -> 平移
    const Vector3 ellipsoidScale = worldScale * Radius;
    const Matrix worldMatrix = Matrix::Scaling(ellipsoidScale)
        * Matrix::RotationQuaternion(worldRot)
        * Matrix::Translation(worldPos);

    // Center 传零、Radius 传 1，单位球顶点经矩阵完整变换到世界椭球
    DebugDraw::DrawWireSphereTransformed(BoundingSphere(Vector3::Zero, 1.0f), color, 0.0f, true, &worldMatrix);
}

#endif
