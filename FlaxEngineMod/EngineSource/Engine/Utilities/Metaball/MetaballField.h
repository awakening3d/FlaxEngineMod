#pragma once

#include "MetaballElement.h"
#include "Engine/Core/Collections/Dictionary.h"

/// <summary>
/// Metaball 场数据容器：持有元素列表，维护 AABB 与哈希网格缓存，提供点查询。
///
/// 线程约定：只标注两类，二者配对出现，看到 [只读] 才代表可并发。
///  [只读·线程安全] 只读已 prepared 的缓存（_bounds / _grid / 元素自身变换），不触碰本对象之外的
///                  任何状态，可与其它只读调用并发执行；前提是同一时刻没有任何写入或重建在进行。
///  [写入·非线程安全] 修改元素、脏标记或缓存数据，只能在主线程（或确认无并发查询时）调用。
///  其余接口不做标记：它们只在主线程使用（如编辑器调试绘制），不代表可以并发调用。
///
/// 因为查询是并发只读，惰性重建（PrepareIfDirty）绝不能出现在查询路径里，只能由写入侧/主线程入口触发。
/// </summary>
class MetaballField
{
private:
    Array<MetaballElement*> _elements;
    bool _dirty = true;

public:

    /// <summary>[线程安全]等值面阈值：累计场值 ≥ Threshold 视为在内部。
    /// 公开可写字段，允许运行中随时修改。查询是并行执行的，不要求帧内一致：
    /// 各查询线程读到修改前或修改后的值都算合法语义（本项目就是动态调参用法）。
    /// 它不是 std::atomic，标准意义上这类并发读写属 data race；对齐 4 字节 load/store 不会撕裂 </summary>
    float Threshold = DEFAULT_Threshold;

    ~MetaballField();

    // ==================== 元素（外部只读；增删与脏标记由场自己维护） ====================

    /// <summary>[只读·线程安全] 元素数组的只读视图，用于遍历 / 序列化 / GPU 打包。</summary>
    const Array<MetaballElement*>& GetElements() const { return _elements; }

    /// <summary>[只读·线程安全] 元素数量。</summary>
    int32 GetElementCount() const { return _elements.Count(); }

    /// <summary>[只读·线程安全] 取元素，越界返回 nullptr。</summary>
    MetaballElement* GetElement(int32 index) const
    {
        return index >= 0 && index < _elements.Count() ? _elements[index] : nullptr;
    }

    /// <summary>[写入·非线程安全] 加入元素并接管所有权（自动置脏）。</summary>
    void AddElement(MetaballElement* element);

    /// <summary>[写入·非线程安全] 删除并释放指定下标的元素（自动置脏）。</summary>
    bool RemoveElement(int32 index);

    /// <summary>[写入·非线程安全] 清空并释放全部元素（自动置脏）。</summary>
    void ClearElements();

    // ==================== 重建 ====================

    /// <summary>[写入·非线程安全] 标记场数据已变，下次 PrepareIfDirty 会重建。</summary>
    void MarkDirty() { _dirty = true; }

    /// <summary>[写入·非线程安全，不可重入] 脏了才重建 AABB / 哈希网格（写入侧统一入口，未脏时零开销）。</summary>
    void PrepareIfDirty();

    /// <summary>[写入·非线程安全，不可重入] 无条件重建。初始化或强制刷新用；缺省会重算 cellSize，手动设置过的会被覆盖。</summary>
    void Prepare(bool bAutoCellSize = true);

    // ==================== 查询（并发只读，不修改任何状态） ====================

    /// <summary>[只读·线程安全] 世界点是否在等值面内部（判定口径只在这里定义，外层不要重写）。粒子 job 里可并行调。</summary>
    bool IsInside(const Vector3& worldPoint) const;

    /// <summary>[只读·线程安全] 返回原始场值，用于粒子受力平滑过渡。</summary>
    float EvaluateField(const Vector3& worldPoint) const;

    /// <summary>[只读·线程安全] 整个家族的世界空间包围盒（所有元素 WorldAABB 合并，在 Prepare 里算好）。</summary>
    const BoundingBox& GetBounds() const { return _bounds; }

    /// <summary>[只读·线程安全] 返回格子尺寸，格子用于加速查询。
    /// 元球稀疏网格加速：把空间切为立方体格子。预处理将每个元球登记进所有被它包围盒覆盖的格子。
    /// 采样求值时，只查采样点所在格子内登记的元球做密度累加，跳过其余元球；用 64 位整数编码格子坐标存哈希字典，空格子不存储，减少遍历开销。
    /// </summary>
    float GetCellSize() const { return _cellSize; }

    /// <summary>
    /// [写入·非线程安全] 设置格子大小，最小强制 0.1。
    /// 注意：调用 SetCellSize 之后，必须调用 Prepare() 网格才会真正更新。
    /// Prepare() 缺省会自动计算 cellSize，如果不想被覆盖，Prepare(false)。
    /// </summary>
    void SetCellSize(float value);


#if USE_EDITOR
    /// <summary>编辑器调试：把场按采样点画出来。走 DebugDraw 的绘制缓冲，仅编辑器主线程调用。</summary>
    void DebugDraw(const Transform* parentTransform) const;
#endif

private:
    /// <summary>三个 int32 格子坐标打包成一个 uint64 键（各 21 位，范围 ±1048576 格）。无状态纯函数。</summary>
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
    float _invCellSize = 1.0f / 100.0f;
    BoundingBox _bounds;
    Dictionary<uint64, Array<int32>> _grid;

    /// <summary>[写入·非线程安全] 按当前元素重建 _grid（仅由 Prepare 调用）。</summary>
    void BuildGrid();

    /// <summary>查点所在格子登记的元素下标，空格子返回 nullptr。要求已 prepared 且 _grid 未被修改，供查询路径内部使用。</summary>
    const Array<int32>* FindCellElements(const Vector3& p) const;
};
