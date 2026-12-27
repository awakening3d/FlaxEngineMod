#include "MetaballField.h"

MetaballField::~MetaballField()
{
    for (auto* e : Elements)
        Delete(e);
    Elements.Clear();
}

void MetaballField::Prepare()
{
    if (Elements.IsEmpty())
    {
        _bounds = BoundingBox();
        _grid.Clear();
        return;
    }

    // 元素预处理 + 合并世界包围盒 + 找最小影响半径
    bool first = true;
    float minRadius = MAX_float;
    for (auto* e : Elements)
    {
        e->Prepare();
        const BoundingBox& box = e->GetWorldAABB();
        if (first) { _bounds = box; first = false; }
        else _bounds.Merge(box);
        minRadius = Math::Min(minRadius, e->GetInfluenceRadius());
    }

    // 格子大小取最小影响半径，避免一个元素跨太多格
    _cellSize = Math::Max(minRadius, 0.1f);
    _invCellSize = 1.0f / _cellSize;

    BuildGrid();
}

void MetaballField::BuildGrid()
{
    _grid.Clear();

    for (int32 i = 0; i < Elements.Count(); i++)
    {
        const BoundingBox& box = Elements[i]->GetWorldAABB();

        // 该元素 AABB 覆盖的所有格子
        const int32 minX = (int32)Math::Floor(box.Minimum.X * _invCellSize);
        const int32 minY = (int32)Math::Floor(box.Minimum.Y * _invCellSize);
        const int32 minZ = (int32)Math::Floor(box.Minimum.Z * _invCellSize);
        const int32 maxX = (int32)Math::Floor(box.Maximum.X * _invCellSize);
        const int32 maxY = (int32)Math::Floor(box.Maximum.Y * _invCellSize);
        const int32 maxZ = (int32)Math::Floor(box.Maximum.Z * _invCellSize);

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
                    color = Color::Lerp(colorZero, colorInside, 1);
                }
                else
                {
                    const float t = Math::Saturate(field / Math::Max(Threshold, 0.001f));
                    color = Color::Lerp(colorOutside, colorZero, 0);
                }

                DEBUG_DRAW_POINT(worldPos, MetaballDebugPointRadius, color, 0, true);
            }
        }
    }
}

#endif
