#include "MetaballElement.h"

void MetaballElement::Prepare()
{
    _invRotation = Quaternion::Invert(Rotation);

    // Blender 导出镜像对象时 Scale 会出现负值，倒数必须按绝对值取；
    // 各形状关于自身轴对称，镜像不改变形状。0 仍然保持 0 的语义。
    const Vector3 aScale(Math::Abs(Scale.X), Math::Abs(Scale.Y), Math::Abs(Scale.Z));
    _invScale = Vector3(
        aScale.X > ZeroTolerance ? 1.0f / aScale.X : 0.0f,
        aScale.Y > ZeroTolerance ? 1.0f / aScale.Y : 0.0f,
        aScale.Z > ZeroTolerance ? 1.0f / aScale.Z : 0.0f);
}


void MetaballElement::CombineWithParent(const Transform& parent, Vector3& outPosition, Quaternion& outRotation, Vector3& outScale) const
{
    // 世界位置 = 父位置 + 父旋转 * (父缩放 * 元素位置)
    outPosition = parent.Translation + parent.Orientation * (Position * parent.Scale);
    // 世界旋转 = 父旋转 * 元素旋转
    outRotation = parent.Orientation * Rotation;
    // 世界缩放 = 父缩放 * 元素缩放
    outScale = Scale * parent.Scale;
}

void MetaballElement::UpdateWorldAABB()
{
    const Vector3 corners[8] = {
        Vector3(_aabb.Minimum.X, _aabb.Minimum.Y, _aabb.Minimum.Z),
        Vector3(_aabb.Maximum.X, _aabb.Minimum.Y, _aabb.Minimum.Z),
        Vector3(_aabb.Minimum.X, _aabb.Maximum.Y, _aabb.Minimum.Z),
        Vector3(_aabb.Maximum.X, _aabb.Maximum.Y, _aabb.Minimum.Z),
        Vector3(_aabb.Minimum.X, _aabb.Minimum.Y, _aabb.Maximum.Z),
        Vector3(_aabb.Maximum.X, _aabb.Minimum.Y, _aabb.Maximum.Z),
        Vector3(_aabb.Minimum.X, _aabb.Maximum.Y, _aabb.Maximum.Z),
        Vector3(_aabb.Maximum.X, _aabb.Maximum.Y, _aabb.Maximum.Z),
    };

    bool first = true;
    BoundingBox box;
    for (int32 i = 0; i < 8; i++)
    {
        const Vector3 world = Position + Rotation * (corners[i] * Scale);
        if (first) { box.Minimum = box.Maximum = world; first = false; }
        else
        {
            box.Minimum = Vector3::Min(box.Minimum, world);
            box.Maximum = Vector3::Max(box.Maximum, world);
        }
    }
    _worldAABB = box;
}


float MetaballElement::SurfaceRadiusFromThreshold(float radius, float stiffness, float threshold)
{
    if (radius <= 0.0f)
        return 0.0f;
    if (threshold <= 0.0f)
        return radius;

    const float s = Math::Abs(stiffness);
    if (s <= threshold)
        return 0.0f;

    const float k = 1.0f - Math::Pow(threshold / s, 1.0f / 3.0f);
    return radius * Math::Sqrt(Math::Max(0.0f, k));
}

