#include "MetaballEllipsoid.h"
#if USE_EDITOR
#include "Engine/Debug/DebugDraw.h"
#include "Engine/Core/Math/Matrix.h"
#include "Engine/Core/Math/BoundingSphere.h"
#endif

void MetaballEllipsoid::Prepare()
{
    MetaballElement::Prepare();
    const Vector3 extent = Size * Vector3(_Radius);      // 影响半轴 = Size × Radius
    _aabb = BoundingBox(-extent, extent);
    UpdateWorldAABB();
}

float MetaballEllipsoid::Evaluate(const Vector3& worldPoint) const
{
    const Vector3 local = ToLocal(worldPoint);
    if (Size.X <= ZeroTolerance || Size.Y <= ZeroTolerance || Size.Z <= ZeroTolerance)
        return 0.0f;
    // Blender：先按 size 归一，再除以 radius → 影响半轴 = Size × Radius
    return EvalKernel(Vector3(local.X / Size.X, local.Y / Size.Y, local.Z / Size.Z));
}

#if USE_EDITOR
void MetaballEllipsoid::DebugDraw(const Transform* parentTransform, float threshold) const
{
    Vector3 worldPos = Position;
    Quaternion worldRot = Rotation;
    Vector3 worldScale = Scale;

    if (parentTransform != nullptr)
        CombineWithParent(*parentTransform, worldPos, worldRot, worldScale);

    const Color color = Stiffness < 0.0f ? NegativeStiffnessColor : PositiveStiffnessColor;

    // 影响半轴 = Size（无量纲比值）× Radius（长度）× 世界缩放
    // 与 Prepare() 里的 _aabb = ±(Size * _Radius) 乘上 Scale 一致
    const Vector3 ellipsoidScale = Size * Vector3(_Radius) * worldScale;

    // DrawWireSphereTransformed 用 sphere.Radius 估屏幕尺寸选 LOD，
    // 半径传 1 会永远落在最粗档（8 段），所以把最大半轴传进去、矩阵里除回来
    const float safeR = Math::Max(ellipsoidScale.X, Math::Max(ellipsoidScale.Y, ellipsoidScale.Z));
    const float invSafeR = safeR > ZeroTolerance ? 1.0f / safeR : 0.0f;

    const Matrix worldMatrix = Matrix::Scaling(ellipsoidScale * invSafeR)
        * Matrix::RotationQuaternion(worldRot)
        * Matrix::Translation(worldPos);

    // Center 传零、Radius 传 safeR：单位球顶点 × safeR ×(ellipsoidScale/safeR) = 世界椭球
    DebugDraw::DrawWireSphereTransformed(BoundingSphere(Vector3::Zero, safeR), color, 0.0f, true, &worldMatrix);
}
#endif
