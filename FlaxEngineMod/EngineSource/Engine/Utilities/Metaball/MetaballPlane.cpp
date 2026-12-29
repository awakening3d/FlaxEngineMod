#include "MetaballPlane.h"

void MetaballPlane::Prepare()
{
    MetaballElement::Prepare();
    // Blender：plane 是 expx/expy += rad，expz = rad（影响边界，网格要覆盖衰减范围）
    _aabb = BoundingBox(
        Vector3(-SizeX - _Radius, -SizeY - _Radius, -_Radius),
        Vector3(SizeX + _Radius, SizeY + _Radius, _Radius));
    UpdateWorldAABB();
}

float MetaballPlane::Evaluate(const Vector3& worldPoint) const
{
    const Vector3 local = ToLocal(worldPoint);
    // Blender：x/y 夹到 ±Size（有限板），z 不夹（核零厚度，靠 Radius 衰减）
    const float ex = Math::Max(0.0f, Math::Abs(local.X) - SizeX);
    const float ey = Math::Max(0.0f, Math::Abs(local.Y) - SizeY);
    return EvalKernel(Vector3(ex, ey, local.Z));
}

#if USE_EDITOR
#include "Engine/Debug/DebugDraw.h"
#include "Engine/Core/Math/Matrix.h"

void MetaballPlane::DebugDraw(const Transform* parentTransform, float threshold) const
{
    Vector3 worldPos = Position;
    Quaternion worldRot = Rotation;
    Vector3 worldScale = Scale;

    if (parentTransform != nullptr)
        CombineWithParent(*parentTransform, worldPos, worldRot, worldScale);

    // 只取缩放的大小：负缩放只是镜像，但盒的半尺寸必须为正，否则 BoundingBox(min,max) 会反
    const Vector3 absScale(
        Math::Abs(worldScale.X),
        Math::Abs(worldScale.Y),
        Math::Abs(worldScale.Z));

    // 半轴已含缩放，矩阵只做旋转 + 平移（与 Cube 一致）
    const Matrix worldMatrix = Matrix::RotationQuaternion(worldRot)
        * Matrix::Translation(worldPos);

    // 等值面半径（把 Radius 从影响半径 R 换成真正的面半径 r_s）
    const float rSurf = MetaballElement::SurfaceRadiusFromThreshold(_Radius, Stiffness, threshold);

    // ---- 外框：精确包住所有 inside 的点（等值面盒，不是影响盒）----
    // X/Y = Size + r_s；Z 只有 r_s（核零厚度）
    const Color boxColor = Stiffness < 0.0f ? NegativeStiffnessColor : PositiveStiffnessColor;
    const Vector3 boxHalf(
        (SizeX + rSurf) * absScale.X,
        (SizeY + rSurf) * absScale.Y,
        rSurf * absScale.Z);
    const BoundingBox outerBox(-boxHalf, boxHalf);
    DebugDraw::DrawWireBoxTransformed(outerBox, boxColor, 0.0f, true, &worldMatrix);

    // ---- 核：单独颜色，局部 XY 上的零厚度矩形（薄在局部 Z）----
    const Vector3 coreHalf(SizeX * absScale.X, SizeY * absScale.Y, 0.0f);

    const Vector3 coreCorners[4] =
    {
        Vector3(-coreHalf.X, -coreHalf.Y, 0.0f),
        Vector3(coreHalf.X, -coreHalf.Y, 0.0f),
        Vector3(coreHalf.X, coreHalf.Y, 0.0f),
        Vector3(-coreHalf.X, coreHalf.Y, 0.0f),
    };

    for (int32 i = 0; i < 4; i++)
    {
        const Vector3 a = Vector3::Transform(coreCorners[i], worldMatrix);
        const Vector3 b = Vector3::Transform(coreCorners[(i + 1) % 4], worldMatrix);
        DebugDraw::DrawLine(a, b, MetaballCoreColor, 0.0f, true);
    }
}



#endif
