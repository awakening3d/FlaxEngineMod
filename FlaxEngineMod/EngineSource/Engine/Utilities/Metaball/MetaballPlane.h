#pragma once

#include "MetaballElement.h"

API_CLASS(NoSpawn) class FLAXENGINE_API MetaballPlane : public MetaballElement
{
    DECLARE_SCRIPTING_TYPE_NO_SPAWN(MetaballPlane);

    explicit MetaballPlane()
        : MetaballElement(SpawnParams(Guid::New(), TypeInitializer))
    {
    }

    explicit MetaballPlane(const SpawnParams& params)
        : MetaballElement(params)
    {
    }

public:
    /// <summary>The plane half-size along local X axis.</summary>
    API_FIELD(Attributes="EditorOrder(60), EditorDisplay(\"Metaball\")")
    float SizeX = 1.0f;

    /// <summary>The plane half-size along local Y axis.</summary>
    API_FIELD(Attributes="EditorOrder(61), EditorDisplay(\"Metaball\")")
    float SizeY = 1.0f;

    /// <summary>The falloff radius.</summary>
    API_FIELD(Attributes="EditorOrder(62), EditorDisplay(\"Metaball\")")
    float Radius = 1.0f;

    MetaballElementType GetType() const override { return MetaballElementType::Plane; }
    float GetInfluenceRadius() const override { return Math::Max(SizeX, SizeY) + Radius; }
    void Prepare() override;
    float Evaluate(const Vector3& worldPoint) const override;
#if USE_EDITOR
    void DebugDraw(const Transform* parentTransform = nullptr) const override;
#endif
};
