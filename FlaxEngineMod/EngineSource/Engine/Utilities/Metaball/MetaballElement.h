#pragma once

#include "Engine/Scripting/ScriptingObject.h"
#include "Engine/Core/Math/Vector3.h"
#include "Engine/Core/Math/Quaternion.h"
#include "Engine/Core/Math/BoundingBox.h"
#include "Engine/Core/Types/String.h"
#include "Engine/Core/Math/Transform.h"
#include "MetaballTypes.h"

/// <summary>
/// Base class for metaball elements. All types share position/rotation/scale/stiffness; subclasses implement field evaluation.
/// </summary>
API_CLASS(Abstract, NoSpawn) class FLAXENGINE_API MetaballElement : public ScriptingObject
{
    DECLARE_SCRIPTING_TYPE_NO_SPAWN(MetaballElement);

    explicit MetaballElement(const SpawnParams& params)
        : ScriptingObject(params)
    {
    }

public:
    /// <summary>The element name.</summary>
    API_FIELD(Attributes = "EditorOrder(10), EditorDisplay(\"Metaball\")")
        String Name;

    /// <summary>The element position in world space.</summary>
    API_FIELD(Attributes = "EditorOrder(20), EditorDisplay(\"Metaball\")")
        Vector3 Position = Vector3::Zero;

    /// <summary>The element rotation in world space.</summary>
    API_FIELD(Attributes = "EditorOrder(30), EditorDisplay(\"Metaball\")")
        Quaternion Rotation = Quaternion::Identity;

    /// <summary>The element scale in world space.</summary>
    API_FIELD(Attributes = "EditorOrder(40), EditorDisplay(\"Metaball\")")
        Vector3 Scale = Vector3::One;

    /// <summary>The element stiffness. Negative value means negative influence.</summary>
    API_FIELD(Attributes = "EditorOrder(50), DefaultValue(2.0f), Limit(-10.0f, 10.0f, 0.1f), EditorDisplay(\"Metaball\")")
        float Stiffness = 2.0f;


    /// <summary>
    /// Blender 的 rad（缺省 2.0），所有类型共用的衰减尺度。语义按类型不同：
    /// Ball/Capsule/Plane —— 从退化骨架量起的扫掠半径；
    /// Cube —— 实心盒外的皮厚（核 = Size）；
    /// Ellipsoid —— 各轴 Size 的等比放大系数（影响半轴 = Size * Radius）。
    /// </summary>
    API_PROPERTY(Attributes = "EditorOrder(60), DefaultValue(2.0f), Limit(0.0f, 1000.0f, 0.1f), EditorDisplay(\"Metaball\")")
        FORCE_INLINE float GetRadius() const { return _Radius; }
    
    /// <summary>
    /// Sets Radius
    /// </summary>
    API_PROPERTY() void SetRadius(float value)
    {
        _Radius = value;
        _invRadius = _Radius > ZeroTolerance ? 1.0f / _Radius : 0.0f;
    }

protected:
    float _Radius = DEFAULT_Radius;
    float _invRadius = 1.0f/ DEFAULT_Radius;
    Vector3 _invScale = Vector3::One;
    Quaternion _invRotation;
    BoundingBox _aabb;
    BoundingBox _worldAABB;

    /// <summary>
    /// Blender 元球核：s·(1 - r²/R²)³，r 是到元素"核"的距离（核内为 0）。
    /// coreDist 的语义与 Blender densfunc 里的 dvec 完全一致，各子类只负责算出它。
    /// </summary>
    FORCE_INLINE float EvalKernel(const Vector3& coreDist) const
    {
        if (_invRadius <= 0.0f)          // Radius 无效（<=0）时按 0 贡献处理，避免全场 inside
            return 0.0f;
        const float n2 = coreDist.LengthSquared() * (_invRadius * _invRadius);
        const float w = 1.0f - n2;
        return w <= 0.0f ? 0.0f : Stiffness * w * w * w;
    }

public:
    virtual ~MetaballElement() = default;

    /// <summary>Gets the element type.</summary>
    API_PROPERTY()
        virtual MetaballElementType GetType() const = 0;

    /// <summary>Gets the influence radius used for bounds and spatial grid.</summary>
    API_PROPERTY()
        virtual float GetInfluenceRadius() const = 0;

    /// <summary>Prepares cached inverse transform and bounds. Called once after load.</summary>
    virtual void Prepare();

    /// <summary>Evaluates the field contribution at the given world-space point.</summary>
    virtual float Evaluate(const Vector3& worldPoint) const = 0;

    /// <summary>Gets the cached world-space bounding box.</summary>
    API_PROPERTY()
        BoundingBox GetAABB() const { return _aabb; }

    /// <summary>Gets the cached world-space bounding box (recomputed in Prepare).</summary>
    API_PROPERTY()
        BoundingBox GetWorldAABB() const { return _worldAABB; }

#if USE_EDITOR
    virtual void DebugDraw(const Transform* parentTransform = nullptr, float threshold = DEFAULT_Threshold) const = 0;
#endif

protected:
    void UpdateWorldAABB();

    Vector3 ToLocal(const Vector3& worldPoint) const
    {
        Vector3 local = _invRotation * (worldPoint - Position);
        return local * _invScale;
    }

    /// <summary>
    /// Combines the parent transform with this element's local transform.
    /// Only the direct parent is considered (no chain traversal).
    /// </summary>
    void CombineWithParent(const Transform& parent, Vector3& outPosition, Quaternion& outRotation, Vector3& outScale) const;


public:
    /// 等值面半径：field(r) = s·(1 - r²/R²)³ = T  →  r = R·√(1 - (T/s)^(1/3))
    /// T<=0 时等值面退到影响边界 r=R；s 到不了阈值时返回 0。负 stiffness 取 |s|（形状对称）。
    static float SurfaceRadiusFromThreshold(float radius, float stiffness, float threshold);
};
