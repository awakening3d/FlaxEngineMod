#pragma once

#include "Engine/Core/Types/BaseTypes.h"

#define DEFAULT_Threshold 0.6f
#define DEFAULT_Stiffness 2.0f
#define DEFAULT_Radius 2.0f


#if USE_EDITOR
    #include "Engine/Core/Math/Color.h"

    const Color NegativeStiffnessColor = Color::Red;
    const Color PositiveStiffnessColor = Color::Green;
    const Color MetaballCoreColor = Color::Orange;
#endif



API_ENUM()
enum class MetaballElementType : uint8
{
    Ball = 0,
    Capsule,
    Ellipsoid,
    Cube,
    Plane,
};
