#pragma once

#include "Engine/Core/Types/BaseTypes.h"
#include "Engine/Core/Math/Vector4.h"
#include "Engine/Core/Math/Vector3.h"

/// <summary>GPU 侧每元素容量上限（shader 循环次数来自运行时 ElementCount）。</summary>
#define METABALL_FIELD_MAX_ELEMENTS 64

/// <summary>
/// 单个元素的 GPU 数据。布局必须与 Source/Shaders/Utils/MetaballField.hlsl 的 MetaballFieldElement 严格一致（5 x float4 = 80 B）。
/// </summary>
struct MetaballFieldElementData
{
    Float4 PosType;     // xyz = 位置(场局部空间), w = 类型 (0 Ball 1 Cube 2 Plane 3 Capsule 4 Ellipsoid)
    Float4 Rot;         // 四元数 xyzw
    Float4 ScaleR;      // xyz = Scale, w = invRadius^2
    Float4 SizeStiff;   // xyz = Size, w = Stiffness
    Float4 InvScale;    // xyz = 1/abs(Scale)（与 MetaballElement::Prepare 同口径）
};

/// <summary>常量缓冲内容，与 shader 的 MetaballFieldData 严格一致。</summary>
struct MetaballFieldGpuData
{
    uint32 ElementCount;
    float Threshold;
    uint32 Padding0;
    uint32 Padding1;
    MetaballFieldElementData Elements[METABALL_FIELD_MAX_ELEMENTS];
};

/// <summary>
/// 项目侧（MetaballField）实现的数据源接口。引擎只持指针，不参与其生命周期维护。
/// </summary>
class MetaballFieldSource
{
public:
    virtual ~MetaballFieldSource() = default;

    /// <summary>把当前场打包成 GPU 数据（实现方负责紧凑排布，ElementCount 写有效个数）。</summary>
    virtual void FillGpuData(MetaballFieldGpuData& data) const = 0;
};

/// <summary>Metaball 场采样器的全局指针持有者。</summary>
class FLAXENGINE_API MetaballFieldSampler
{
public:
    /// <summary>当前粒子采样使用的场。nullptr 时采样结果为“场外”。</summary>
    static MetaballFieldSource* Active;

    /// <summary>填充常量缓冲数据；无场时全部清零（ElementCount=0, Threshold=0）。</summary>
    static void Fill(MetaballFieldGpuData& data)
    {
        if (Active == nullptr)
        {
            Platform::MemoryClear(&data, sizeof(data));
            return;
        }
        Active->FillGpuData(data);
    }

    /// <summary>CPU 侧求值，与 Shaders/Utils/MetaballField.hlsl 的 SampleMetaballField 逐行对应（供 CPU 粒子与对照调试）。</summary>
    static float Evaluate(const MetaballFieldGpuData& data, const Vector3& position);

};
