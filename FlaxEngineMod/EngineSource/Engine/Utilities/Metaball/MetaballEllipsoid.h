#pragma once

#include "MetaballElement.h"

API_CLASS(NoSpawn) class FLAXENGINE_API MetaballEllipsoid : public MetaballElement
{
    DECLARE_SCRIPTING_TYPE_NO_SPAWN(MetaballEllipsoid);

    explicit MetaballEllipsoid()
        : MetaballElement(SpawnParams(Guid::New(), TypeInitializer))
    {
    }

    explicit MetaballEllipsoid(const SpawnParams& params)
        : MetaballElement(params)
    {
    }

public:
    /// <summary>The ellipsoid half-axes (size_x, size_y, size_z).</summary>
    API_FIELD(Attributes="EditorOrder(60), EditorDisplay(\"Metaball\")")
    Vector3 Size = Vector3(1.0f);

    MetaballElementType GetType() const override { return MetaballElementType::Ellipsoid; }
    float GetInfluenceRadius() const override { return Math::Max(Size.X, Math::Max(Size.Y, Size.Z)) * _Radius; }
    void Prepare() override;
    float Evaluate(const Vector3& worldPoint) const override;
#if USE_EDITOR
    void DebugDraw(const Transform* parentTransform = nullptr, float threshold = DEFAULT_Threshold) const override;
#endif
};
