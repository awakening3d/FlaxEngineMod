#include "MetaballCube.h"

void MetaballCube::Prepare()
{
    MetaballElement::Prepare();
    const Vector3 extent = Size + Vector3(_Radius);
    _aabb = BoundingBox(-extent, extent);
    UpdateWorldAABB();
}

float MetaballCube::Evaluate(const Vector3& worldPoint) const
{
    const Vector3 local = ToLocal(worldPoint);
    const Vector3 d(
        local.X > Size.X ? local.X - Size.X : (local.X < -Size.X ? local.X + Size.X : 0.0f),
        local.Y > Size.Y ? local.Y - Size.Y : (local.Y < -Size.Y ? local.Y + Size.Y : 0.0f),
        local.Z > Size.Z ? local.Z - Size.Z : (local.Z < -Size.Z ? local.Z + Size.Z : 0.0f));
    return EvalKernel(d);                             // 核：半边长为 Size 的实心盒
}

#if USE_EDITOR
#include "Engine/Debug/DebugDraw.h"
#include "Engine/Core/Math/Matrix.h"
#include "Engine/Core/Math/BoundingBox.h"


void MetaballCube::DebugDraw(const Transform* parentTransform, float threshold) const
{
    Vector3 worldPos = Position;
    Quaternion worldRot = Rotation;
    Vector3 worldScale = Scale;

    if (parentTransform != nullptr)
        CombineWithParent(*parentTransform, worldPos, worldRot, worldScale);

    // 只取缩放的大小，负缩放也能画出盒
    const Vector3 absScale(Math::Abs(worldScale.X), Math::Abs(worldScale.Y), Math::Abs(worldScale.Z));

    // 半轴已含缩放，矩阵只做旋转 + 平移
    const Matrix worldMatrix = Matrix::RotationQuaternion(worldRot)
        * Matrix::Translation(worldPos);

    // 等值面半径：把 Radius 从影响半径换成真正的面半径
    const float rSurf = MetaballElement::SurfaceRadiusFromThreshold(_Radius, Stiffness, threshold);

    // ---- 外围：精确包住所有 inside 的点（等值面盒 = Size + r_s）----
    const Color boxColor = Stiffness < 0.0f ? NegativeStiffnessColor : PositiveStiffnessColor;
    const Vector3 outerHalf = (Size + Vector3(rSurf)) * absScale;
    const BoundingBox outerBox(-outerHalf, outerHalf);
    DebugDraw::DrawWireBoxTransformed(outerBox, boxColor, 0.0f, true, &worldMatrix);

    // ---- 核：半边长为 Size 的实心盒，单独颜色 ----
    const Vector3 coreHalf = Size * absScale;
    const BoundingBox coreBox(-coreHalf, coreHalf);
    DebugDraw::DrawWireBoxTransformed(coreBox, MetaballCoreColor, 0.0f, true, &worldMatrix);
}


#endif
