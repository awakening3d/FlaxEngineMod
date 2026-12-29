#include "MetaballBall.h"
#include "Engine/Core/Math/BoundingSphere.h"

void MetaballBall::Prepare()
{
    MetaballElement::Prepare();
    _aabb = BoundingBox(-Vector3(_Radius), Vector3(_Radius));
    UpdateWorldAABB();
}

float MetaballBall::Evaluate(const Vector3& worldPoint) const
{
    return EvalKernel(ToLocal(worldPoint));          // 球：到中心的距离
}

#if USE_EDITOR
#include "Engine/Debug/DebugDraw.h"
#include "Engine/Core/Math/Matrix.h"

void MetaballBall::DebugDraw(const Transform* parentTransform, float threshold) const
{
    Vector3 worldPos = Position;
    Quaternion worldRot = Rotation;
    Vector3 worldScale = Scale;

    if (parentTransform != nullptr)
        CombineWithParent(*parentTransform, worldPos, worldRot, worldScale);

    const Color color = Stiffness < 0.0f ? NegativeStiffnessColor : PositiveStiffnessColor;

    // 线框 = 影响边界（贡献降为 0 处）。可见等值面半径 = Radius * sqrt(1 - (Threshold/Stiffness)^(1/3))，
    // 默认 s=2、Threshold=0.6 时约为 0.575 * Radius。

    // 完整变换：缩放（椭球半轴）-> 旋转 -> 平移
    const Vector3 ellipsoidScale = worldScale * _Radius;

    // LOD 用 sphere.Radius 估屏幕尺寸，传 1 会永远落到 LOD2（8 段），球越大越像多边形。
    // 把最大世界半轴提到 sphere.Radius、其余比例留在矩阵里，几何不变：
    //   (v * safeRadius) * Scaling(ellipsoidScale / safeRadius) == v * ellipsoidScale
    const float worldRadius = Math::Max(
        Math::Max(Math::Abs(ellipsoidScale.X), Math::Abs(ellipsoidScale.Y)),
        Math::Abs(ellipsoidScale.Z));
    const float safeRadius = Math::Max(worldRadius, 0.0001f);

    const Matrix worldMatrix = Matrix::Scaling(ellipsoidScale / safeRadius)
        * Matrix::RotationQuaternion(worldRot)
        * Matrix::Translation(worldPos);

    DebugDraw::DrawWireSphereTransformed(BoundingSphere(Vector3::Zero, safeRadius), color, 0.0f, true, &worldMatrix);
}

#endif
