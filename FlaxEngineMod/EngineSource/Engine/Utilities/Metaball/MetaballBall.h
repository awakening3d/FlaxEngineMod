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
    MetaballElementType GetType() const override { return MetaballElementType::Ball; }
    float GetInfluenceRadius() const override { return _Radius; }
    void Prepare() override;
    float Evaluate(const Vector3& worldPoint) const override;
#if USE_EDITOR
    void DebugDraw(const Transform* parentTransform = nullptr, float threshold = DEFAULT_Threshold) const override;
#endif
};
