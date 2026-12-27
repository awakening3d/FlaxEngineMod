#include "MetaballElement.h"

void MetaballElement::Prepare()
{
    _invRotation = Quaternion::Invert(Rotation);
    _invScale = Vector3(
        Scale.X > ZeroTolerance ? 1.0f / Scale.X : 0.0f,
        Scale.Y > ZeroTolerance ? 1.0f / Scale.Y : 0.0f,
        Scale.Z > ZeroTolerance ? 1.0f / Scale.Z : 0.0f);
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
