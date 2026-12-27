#pragma once

#include "MetaballElement.h"

API_CLASS(NoSpawn) class FLAXENGINE_API MetaballBall : public MetaballElement
{
    DECLARE_SCRIPTING_TYPE_NO_SPAWN(MetaballBall);

    explicit MetaballBall()
        : MetaballElement(SpawnParams(Guid::New(), TypeInitializer))
    {
    }

    explicit MetaballBall(const SpawnParams& params)
        : MetaballElement(params)
    {
    }

public:
    /// <summary>The ball radius.</summary>
    API_FIELD(Attributes = "EditorOrder(60), EditorDisplay(\"Metaball\")")
        float Radius = 1.0f;

    MetaballElementType GetType() const override { return MetaballElementType::Ball; }
    float GetInfluenceRadius() const override { return Radius; }
    void Prepare() override;
    float Evaluate(const Vector3& worldPoint) const override;
#if USE_EDITOR
    void DebugDraw(const Transform* parentTransform = nullptr) const override;
#endif
};
