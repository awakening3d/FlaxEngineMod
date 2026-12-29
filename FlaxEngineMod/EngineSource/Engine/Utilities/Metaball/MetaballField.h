#pragma once

#include "MetaballElement.h"
#include "Engine/Core/Collections/Dictionary.h"

class MetaballField
{
public:
    Array<MetaballElement*> Elements;
    float Threshold = DEFAULT_Threshold;

    ~MetaballField();

    /// <summary>加载后调用：算 AABB、建网格哈希。只在初始化时调一次。</summary>
    void Prepare(bool bAutoCellSize = true);

    /// <summary>只读、线程安全。粒子 job 里并行调。</summary>
    bool IsInside(const Vector3& worldPoint) const;

    /// <summary>返回场值，用于粒子受力平滑过渡。</summary>
    float EvaluateField(const Vector3& worldPoint) const;

    /// <summary>获取整个家族的世界空间包围盒（所有元素 WorldAABB 合并）。</summary>
    const BoundingBox& GetBounds() const { return _bounds; }

    /// <summary>返回格子尺寸，格子用于加速查询。
    /// 元球稀疏网格加速：把空间切为立方体格子。预处理将每个元球登记进所有被它包围盒覆盖的格子。
    /// 采样求值时，只查采样点所在格子内登记的元球做密度累加，跳过其余元球；用 64 位整数编码格子坐标存哈希字典，空格子不存储，减少遍历开销。
    /// </summary>
    float GetCellSize() const { return _cellSize; }
    /// <summary>
    /// 设置格子大小，最小强制0.1
    /// 注意：调用SetCellSize之后，必须调用 Prepare() 网格才会真正更新
    /// Prepare()缺省会自动计算cellsize，如果不想被覆盖，Prepare(false)
    /// </summary>
    void SetCellSize(float value);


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

    float _cellSize = 100.0f;
    float _invCellSize = 1.0f/100.0f;
    BoundingBox _bounds;
    Dictionary<uint64, Array<int32>> _grid;

    void BuildGrid();
    const Array<int32>* FindCellElements(const Vector3& p) const;
};
