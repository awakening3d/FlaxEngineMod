#pragma once

#include "Engine/Core/Types/BaseTypes.h"

API_ENUM()
enum class MetaballElementType : uint8
{
    Ball = 0,
    Capsule,
    Ellipsoid,
    Cube,
    Plane,
};
