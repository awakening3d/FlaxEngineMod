#pragma once

#include "MetaballField.h"
#include "Engine/Particles/MetaballFieldSampler.h"

/// <summary>
/// MetaballField 的 GPU 数据源包装：把场的元素打包成粒子采样用的常量缓冲数据。
/// 不持有场（裸指针），场销毁前必须把 MetaballFieldSampler::Active 清空。
/// </summary>
class FLAXENGINE_API MetaballFieldGpuSource : public MetaballFieldSource
{
private:
    MetaballField* _field = nullptr;
    mutable bool _overflowWarned = false;

public:
    /// <summary>创建数据源，可立即绑定一个场。</summary>
    explicit MetaballFieldGpuSource(MetaballField* field = nullptr)
        : _field(field)
    {
    }

    /// <summary>切换 / 清空绑定的场（传 nullptr 表示无场）。</summary>
    void SetField(MetaballField* field)
    {
        _field = field;
        _overflowWarned = false;
    }

    /// <summary>获取当前绑定的场。</summary>
    MetaballField* GetField() const
    {
        return _field;
    }

    /// <summary>把场打包成 GPU 数据（无效元素直接跳过并紧凑排布）。</summary>
    void FillGpuData(MetaballFieldGpuData& data) const override;
};
