#pragma once

#include "MetaballElement.h"

API_CLASS(NoSpawn) class FLAXENGINE_API MetaballCube : public MetaballElement
{
    DECLARE_SCRIPTING_TYPE_NO_SPAWN(MetaballCube);

    explicit MetaballCube()
        : MetaballElement(SpawnParams(Guid::New(), TypeInitializer))
    {
    }

    explicit MetaballCube(const SpawnParams& params)
        : MetaballElement(params)
    {
    }

public:
    /// <summary>The cube half-extents (size_x, size_y, size_z).</summary>
    API_FIELD(Attributes="EditorOrder(60), EditorDisplay(\"Metaball\")")
    Vector3 Size = Vector3(1.0f);

    /// <summary>The falloff radius.</summary>
    API_FIELD(Attributes="EditorOrder(61), EditorDisplay(\"Metaball\")")
    float Radius = 1.0f;

    MetaballElementType GetType() const override { return MetaballElementType::Cube; }
    float GetInfluenceRadius() const override
    {
        return Math::Max(Size.X, Math::Max(Size.Y, Size.Z)) + Radius;
    }
    void Prepare() override;
    float Evaluate(const Vector3& worldPoint) const override;
#if USE_EDITOR
    void DebugDraw(const Transform* parentTransform = nullptr) const override;
#endif
};
