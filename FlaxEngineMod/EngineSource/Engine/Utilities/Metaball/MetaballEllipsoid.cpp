#include "MetaballEllipsoid.h"
#if USE_EDITOR
#include "Engine/Debug/DebugDraw.h"
#include "Engine/Core/Math/Matrix.h"
#endif

void MetaballEllipsoid::Prepare()
{
    MetaballElement::Prepare();
    _invScale = Vector3(
        Size.X > ZeroTolerance ? 1.0f / Size.X : 0.0f,
        Size.Y > ZeroTolerance ? 1.0f / Size.Y : 0.0f,
        Size.Z > ZeroTolerance ? 1.0f / Size.Z : 0.0f);
    _aabb = BoundingBox(-Size, Size);
    UpdateWorldAABB();
}

float MetaballEllipsoid::Evaluate(const Vector3& worldPoint) const
{
    Vector3 local = _invRotation * (worldPoint - Position);
    Vector3 normalized(local.X * _invScale.X, local.Y * _invScale.Y, local.Z * _invScale.Z);
    float n = normalized.Length();
    if (n >= 1.0f) return 0.0f;
    float w = 1.0f - n * n;
    return Stiffness * w * w;
}

#if USE_EDITOR
void MetaballEllipsoid::DebugDraw(const Transform* parentTransform) const
{
    Vector3 worldPos = Position;
    Quaternion worldRot = Rotation;
    Vector3 worldScale = Scale;

    if (parentTransform != nullptr)
        CombineWithParent(*parentTransform, worldPos, worldRot, worldScale);

    const Color color = Stiffness < 0.0f ? Color::Red : Color::Green;

    // 椭球半轴 = 元素 Size（局部半轴）* 世界缩放
    const Vector3 ellipsoidScale = Size * worldScale;

    // 完整变换：缩放（半轴）-> 旋转 -> 平移
    const Matrix worldMatrix = Matrix::Scaling(ellipsoidScale)
        * Matrix::RotationQuaternion(worldRot)
        * Matrix::Translation(worldPos);

    // Center 传零、Radius 传 1，单位球顶点经矩阵变换到世界椭球
    DebugDraw::DrawWireSphereTransformed(BoundingSphere(Vector3::Zero, 1.0f), color, 0.0f, true, &worldMatrix);
}
#endif
