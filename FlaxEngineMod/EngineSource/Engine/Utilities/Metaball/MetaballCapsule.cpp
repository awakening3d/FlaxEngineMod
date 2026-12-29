#include "MetaballCapsule.h"

void MetaballCapsule::Prepare()
{
    MetaballElement::Prepare();
    _aabb = BoundingBox(
        Vector3(-SizeX - _Radius, -_Radius, -_Radius),
        Vector3(SizeX + _Radius, _Radius, _Radius));
    UpdateWorldAABB();
}

float MetaballCapsule::Evaluate(const Vector3& worldPoint) const
{
    const Vector3 local = ToLocal(worldPoint);
    const float cx = Math::Clamp(local.X, -SizeX, SizeX);   // 核：X 轴向线段
    return EvalKernel(Vector3(local.X - cx, local.Y, local.Z));
}

#if USE_EDITOR
#include "Engine/Debug/DebugDraw.h"
#include "Engine/Core/Math/Matrix.h"


void MetaballCapsule::DebugDraw(const Transform* parentTransform, float threshold) const
{
    Vector3 worldPos = Position;
    Quaternion worldRot = Rotation;
    Vector3 worldScale = Scale;

    if (parentTransform != nullptr)
        CombineWithParent(*parentTransform, worldPos, worldRot, worldScale);

    const Color color = Stiffness < 0.0f ? NegativeStiffnessColor : PositiveStiffnessColor;

    // DrawWireCapsule 内部沿局部 Z，元素胶囊沿局部 X
    // 绕 Y 轴 +90°：Z -> X
    const Quaternion axisFix(0.0f, Math::Sqrt(0.5f), 0.0f, Math::Sqrt(0.5f));
    const Quaternion capsuleRot = worldRot * axisFix;

    // 缩放矩阵：内部轴映射到元素轴
    // axisFix 绕 Y +90°：内部 X <- 元素 Z，内部 Y <- 元素 Y，内部 Z <- 元素 X
    const Vector3 capsuleScale(worldScale.Z, worldScale.Y, worldScale.X);
    const Matrix scaleMatrix = Matrix::Scaling(capsuleScale);

    DebugDraw::DrawWireCapsuleTransformed(worldPos, capsuleRot, _Radius, SizeX * 2.0f, color, 0.0f, true, &scaleMatrix);
}


#endif
