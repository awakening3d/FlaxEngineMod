#pragma once

#include "Engine/Level/Actor.h"
#include "MetaballField.h"
#include "MetaballElement.h"


/// <summary>
/// Metaball family actor. Holds a list of metaball elements and provides point-inside queries.
/// </summary>
API_CLASS() class FLAXENGINE_API Metaball : public Actor
{
    DECLARE_SCENE_OBJECT(Metaball);
private:
    MetaballField* _field = nullptr;
    bool _dirty = true;

public:
    /// <summary>
    /// Gets the global threshold. Point is inside when accumulated field value >= threshold.
    /// </summary>
    API_PROPERTY(Attributes = "EditorOrder(10), DefaultValue( 0.6f ), Limit(0.0f, 100.0f, 0.01f), EditorDisplay(\"Metaball\")")
    FORCE_INLINE float GetThreshold() const
    {
        return _field != nullptr ? _field->Threshold : DEFAULT_Threshold;
    }

    /// <summary>
    /// Sets the global threshold.
    /// </summary>
    API_PROPERTY() void SetThreshold(float value);


    ~Metaball();

    /// <summary>Gets the combined world-space bounding box of all elements.</summary>
    API_PROPERTY()
        BoundingBox GetFamilyBounds() const
    {
        PrepareIfDirty();
        return _field != nullptr ? _field->GetBounds() : BoundingBox();
    }

    // ==================== 元素管理 ====================

    /// <summary>
    /// Adds a new element of the given type. Ownership transfers to this actor.
    /// </summary>
    API_FUNCTION()
        MetaballElement* AddElement(MetaballElementType type);

    /// <summary>
    /// Removes the element at index. Returns true if removed.
    /// </summary>
    API_FUNCTION()
        bool RemoveElement(int32 index);

    /// <summary>
    /// Removes the given element instance. Returns true if found and removed.
    /// </summary>
    bool RemoveElement(MetaballElement* element);

    /// <summary>
    /// Removes all elements.
    /// </summary>
    API_FUNCTION()
        void ClearElements();

    /// <summary>
    /// Gets the number of elements.
    /// </summary>
    API_PROPERTY()
        int32 GetElementCount() const;

    /// <summary>
    /// Gets the element at index, or null.
    /// </summary>
    API_FUNCTION()
        MetaballElement* GetElement(int32 index) const;

    /// <summary>
    /// Marks the field dirty so the next query rebuilds AABB/grid.
    /// Call after modifying an element's transform or parameters directly.
    /// </summary>
    API_FUNCTION()
        void MarkDirty();

    // ==================== 查询 ====================

    /// <summary>
    /// Returns true if the world-space point is inside the metaball volume.
    /// Thread-safe read-only once prepared.
    /// </summary>
    API_FUNCTION()
        bool IsInside(const Vector3& worldPoint) const;

    /// <summary>
    /// Returns the accumulated field value at the world-space point.
    /// </summary>
    API_FUNCTION()
        float EvaluateField(const Vector3& worldPoint) const;

    /// <summary>
    /// Gets the underlying field for direct read-only access (e.g. from particle jobs).
    /// </summary>
    const MetaballField* GetField() const;

    /// <summary>
    /// Rebuilds cached AABB/grid from current elements. Called automatically on query if dirty.
    /// </summary>
    void PrepareIfDirty() const;

protected:
    // [Actor]
    void OnEnable() override;
    void OnDisable() override;
    void OnTransformChanged() override;
#if USE_EDITOR
    BoundingBox GetEditorBox() const override;
    void OnDebugDraw() override;
    void OnDebugDrawSelected() override;
    void DrawElementWires();
#endif
    void Serialize(SerializeStream& stream, const void* otherObj) override;
    void Deserialize(DeserializeStream& stream, ISerializeModifier* modifier) override;
};
