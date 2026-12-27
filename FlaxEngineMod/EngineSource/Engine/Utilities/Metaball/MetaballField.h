#pragma once

#include "MetaballElement.h"
#include "Engine/Core/Collections/Dictionary.h"

class MetaballField
{
public:
    Array<MetaballElement*> Elements;
    float Threshold = 0.6f;

    ~MetaballField();

    /// <summary>加载后调用：算 AABB、建网格哈希。只在初始化时调一次。</summary>
    void Prepare();

    /// <summary>只读、线程安全。粒子 job 里并行调。</summary>
    bool IsInside(const Vector3& worldPoint) const;

    /// <summary>返回场值，用于粒子受力平滑过渡。</summary>
    float EvaluateField(const Vector3& worldPoint) const;

    /// <summary>获取整个家族的世界空间包围盒（所有元素 WorldAABB 合并）。</summary>
    API_PROPERTY()
        const BoundingBox& GetBounds() const { return _bounds; }

#if USE_EDITOR
    /// <summary>
    /// Draws the metaball field as sampled points for editor debugging.
    /// </summary>
    void DebugDraw(const Transform* parentTransform) const;
#endif

private:
    /// <summary>三个 int32 格子坐标打包成一个 uint64 键（各 21 位，范围 ±1048576 格）。</summary>
    static FORCE_INLINE uint64 PackCell(int32 x, int32 y, int32 z)
    {
        const uint64 ux = (uint64)(x + 1048576) & 0x1FFFFF;
        const uint64 uy = (uint64)(y + 1048576) & 0x1FFFFF;
        const uint64 uz = (uint64)(z + 1048576) & 0x1FFFFF;
        return (ux << 42) | (uy << 21) | uz;
    }

    static FORCE_INLINE uint64 PackCell(const Vector3& p, float invCellSize)
    {
        return PackCell(
            (int32)Math::Floor(p.X * invCellSize),
            (int32)Math::Floor(p.Y * invCellSize),
            (int32)Math::Floor(p.Z * invCellSize));
    }

    float _cellSize = 1.0f;
    float _invCellSize = 1.0f;
    BoundingBox _bounds;
    Dictionary<uint64, Array<int32>> _grid;

    void BuildGrid();
    const Array<int32>* FindCellElements(const Vector3& p) const;
};
