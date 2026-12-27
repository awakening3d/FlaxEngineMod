#pragma once

#include "MetaballElement.h"

API_CLASS(NoSpawn) class FLAXENGINE_API MetaballCapsule : public MetaballElement
{
    DECLARE_SCRIPTING_TYPE_NO_SPAWN(MetaballCapsule);

    explicit MetaballCapsule()
        : MetaballElement(SpawnParams(Guid::New(), TypeInitializer))
    {
    }

    explicit MetaballCapsule(const SpawnParams& params)
        : MetaballElement(params)
    {
    }

public:
    /// <summary>The capsule radius.</summary>
    API_FIELD(Attributes="EditorOrder(60), EditorDisplay(\"Metaball\")")
    float Radius = 1.0f;

    /// <summary>The capsule half-length along local X axis.</summary>
    API_FIELD(Attributes="EditorOrder(61), EditorDisplay(\"Metaball\")")
    float SizeX = 1.0f;

    MetaballElementType GetType() const override { return MetaballElementType::Capsule; }
    float GetInfluenceRadius() const override { return SizeX + Radius; }
    void Prepare() override;
    float Evaluate(const Vector3& worldPoint) const override;
#if USE_EDITOR
    void DebugDraw(const Transform* parentTransform = nullptr) const override;
#endif
};
