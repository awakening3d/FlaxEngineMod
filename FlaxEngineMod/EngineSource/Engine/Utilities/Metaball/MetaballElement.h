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
        Vector3 Position;

    /// <summary>The element rotation in world space.</summary>
    API_FIELD(Attributes = "EditorOrder(30), EditorDisplay(\"Metaball\")")
        Quaternion Rotation;

    /// <summary>The element scale in world space.</summary>
    API_FIELD(Attributes = "EditorOrder(40), EditorDisplay(\"Metaball\")")
        Vector3 Scale;

    /// <summary>The element stiffness. Negative value means negative influence.</summary>
    API_FIELD(Attributes = "EditorOrder(50), EditorDisplay(\"Metaball\")")
        float Stiffness = 1.0f;

protected:
    float _invRadius = 1.0f;
    Vector3 _invScale = Vector3::One;
    Quaternion _invRotation;
    BoundingBox _aabb;
    BoundingBox _worldAABB;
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
    virtual void DebugDraw(const Transform* parentTransform=nullptr) const = 0;
#endif

protected:
    void UpdateWorldAABB();

    Vector3 ToLocal(const Vector3& worldPoint) const
    {
        Vector3 local = _invRotation * (worldPoint - Position);
        return local * _invScale;
    }

    void SetRadius(float radius)
    {
        _invRadius = radius > ZeroTolerance ? 1.0f / radius : 0.0f;
    }

    /// <summary>
    /// Combines the parent transform with this element's local transform.
    /// Only the direct parent is considered (no chain traversal).
    /// </summary>
    void CombineWithParent(const Transform& parent, Vector3& outPosition, Quaternion& outRotation, Vector3& outScale) const;

};
