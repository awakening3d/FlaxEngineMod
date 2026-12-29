#include "MetaballField.h"

MetaballField::~MetaballField()
{
    for (auto* e : Elements)
        Delete(e);
    Elements.Clear();
}


const float MIN_CELLSIZE = 0.1f;

/// 设置格子大小
/// 注意：调用SetCellSize之后，必须调用 Prepare() / BuildGrid() 网格才会真正更新
void MetaballField::SetCellSize(float value)
{
    _cellSize = Math::Max(value, MIN_CELLSIZE);
    _invCellSize = 1.0f / _cellSize;
}

void MetaballField::Prepare(bool bAutoCellSize) 
{
    if (Elements.IsEmpty())
    {
        _bounds = BoundingBox();
        _grid.Clear();
        return;
    }

    // 元素预处理 + 合并世界包围盒 + 找平均影响半径
    bool first = true;
    float sumRadius = 0.0f;
    int count = Elements.Count();
    for (auto* e : Elements)
    {
        e->Prepare();
        const BoundingBox& box = e->GetWorldAABB();
        if (first) { _bounds = box; first = false; }
        else _bounds.Merge(box);
        const Vector3 s = e->Scale;
        const float maxScale = Math::Max(Math::Abs(s.X), Math::Max(Math::Abs(s.Y), Math::Abs(s.Z)));
        sumRadius += e->GetInfluenceRadius() * maxScale;
    }
    float avgRadius = sumRadius / count;

    // 格子大小取平均影响半径，避免一个元素跨太多格
    if (bAutoCellSize)
    {
        _cellSize = Math::Max(avgRadius, MIN_CELLSIZE);
        _invCellSize = 1.0f / _cellSize;
    }
    BuildGrid();
}

void MetaballField::BuildGrid()
{
    _grid.Clear();

    // 1) 格子尺寸必须有效，否则下面所有 floor() 都会坏
    if (!(_invCellSize > 0.0f))
    {
        _cellSize = MIN_CELLSIZE;
        _invCellSize = 1.0f / _cellSize;
    }

    // 2) 单元素每轴最多登记的格子数，超限视为盒/格异常，跳过（否则三重循环会卡死主线程）
    const float MaxCellsPerAxis = 64.0f;
    const float MaxCellIndex = 1048576.0f;      // PackCell 每轴 21 位范围

    for (int32 i = 0; i < Elements.Count(); i++)
    {
        const BoundingBox& box = Elements[i]->GetWorldAABB();

        // 先在 float 域算格子坐标，避免 NaN / 超大值 cast 成 INT_MIN/INT_MAX
        const Vector3 cmin = box.Minimum * _invCellSize;
        const Vector3 cmax = box.Maximum * _invCellSize;
        const Vector3 span = cmax - cmin;

        // !(x >= 0) 同时挡掉 NaN 和负跨度
        if (!(span.X >= 0.0f) || !(span.Y >= 0.0f) || !(span.Z >= 0.0f))
            continue;
        if (span.X > MaxCellsPerAxis || span.Y > MaxCellsPerAxis || span.Z > MaxCellsPerAxis)
            continue;
        if (Math::Abs(cmin.X) > MaxCellIndex || Math::Abs(cmax.X) > MaxCellIndex ||
            Math::Abs(cmin.Y) > MaxCellIndex || Math::Abs(cmax.Y) > MaxCellIndex ||
            Math::Abs(cmin.Z) > MaxCellIndex || Math::Abs(cmax.Z) > MaxCellIndex)
            continue;

        const int32 minX = (int32)Math::Floor(cmin.X);
        const int32 minY = (int32)Math::Floor(cmin.Y);
        const int32 minZ = (int32)Math::Floor(cmin.Z);
        const int32 maxX = (int32)Math::Floor(cmax.X);
        const int32 maxY = (int32)Math::Floor(cmax.Y);
        const int32 maxZ = (int32)Math::Floor(cmax.Z);

        for (int32 x = minX; x <= maxX; x++)
            for (int32 y = minY; y <= maxY; y++)
                for (int32 z = minZ; z <= maxZ; z++)
                {
                    const uint64 key = PackCell(x, y, z);
                    Array<int32>* list = _grid.TryGet(key);
                    if (!list)
                    {
                        Array<int32> fresh;
                        fresh.Add(i);
                        _grid.Add(key, MoveTemp(fresh));
                    }
                    else
                    {
                        list->Add(i);
                    }
                }
    }
}


const Array<int32>* MetaballField::FindCellElements(const Vector3& p) const
{
    const uint64 key = PackCell(p, _invCellSize);
    return _grid.TryGet(key);
}

float MetaballField::EvaluateField(const Vector3& worldPoint) const
{
    if (ContainmentType::Disjoint == _bounds.Contains(worldPoint))
        return 0.0f;

    const Array<int32>* cell = FindCellElements(worldPoint);
    if (!cell)
        return 0.0f;

    float sum = 0.0f;
    for (int32 idx : *cell)
        sum += Elements[idx]->Evaluate(worldPoint);
    return sum;
}

bool MetaballField::IsInside(const Vector3& worldPoint) const
{
    return EvaluateField(worldPoint) >= Threshold;
}

#if USE_EDITOR
#include "Engine/Debug/DebugDraw.h"

namespace
{
    const float MetaballDebugSampleStep = 99.0f;
    const float MetaballDebugPointRadius = 2.0f;
}

void MetaballField::DebugDraw(const Transform* parentTransform) const
{
    if (_grid.IsEmpty())
        return;

    const BoundingBox& bounds = _bounds;
    const Vector3 extent = bounds.Maximum - bounds.Minimum;
    if (extent.X <= ZeroTolerance || extent.Y <= ZeroTolerance || extent.Z <= ZeroTolerance)
        return;

    const float stepSize = 99.0f;
    const int32 stepX = Math::Max(1, (int32)Math::Ceil(extent.X / stepSize));
    const int32 stepY = Math::Max(1, (int32)Math::Ceil(extent.Y / stepSize));
    const int32 stepZ = Math::Max(1, (int32)Math::Ceil(extent.Z / stepSize));

    const Color colorInside = Color::Red;
    const Color colorOutside = Color::Blue;
    const Color colorZero = Color::Yellow;

    for (int32 z = 0; z < stepZ; z++)
    {
        const float wz = bounds.Minimum.Z + z * stepSize;
        for (int32 y = 0; y < stepY; y++)
        {
            const float wy = bounds.Minimum.Y + y * stepSize;
            for (int32 x = 0; x < stepX; x++)
            {
                const float wx = bounds.Minimum.X + x * stepSize;
                const Vector3 worldPos(wx, wy, wz);
                const float field = EvaluateField(worldPos);

                Color color;
                if (field >= Threshold) // inside
                {
                    const float t = Math::Saturate((field - Threshold) / Math::Max(Threshold, 0.001f));
                    color = Color::Lerp(colorZero, colorInside, t);
                    //DEBUG_DRAW_POINT(worldPos, MetaballDebugPointRadius, color, 0, true);
                    // 一点画成一根短线：2 顶点 vs DrawPoint 的 96 顶点，约 44 倍便宜，颜色各自独立
                    DEBUG_DRAW_LINE(worldPos - Vector3(MetaballDebugPointRadius, 0.0f, 0.0f),
                        worldPos + Vector3(MetaballDebugPointRadius, 0.0f, 0.0f),
                        color, 0, true);
                }
                else
                {
                    const float t = Math::Saturate(field / Math::Max(Threshold, 0.001f));
                    color = Color::Lerp(colorOutside, colorZero, 0);
                }

            }
        }
    }
}

#endif
