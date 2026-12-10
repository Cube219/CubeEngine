#pragma once

#include "Defines.h"
#include "Types.h"

#include <Metal/Metal.h>
#include <QuartzCore/CAMetalLayer.h>

#ifdef CUBE_MODULE_GAPI_METAL
#define CUBE_METAL_EXPORT CUBE_DLL_EXPORT
#else // CUBE_MODULE_GAPI_METAL
#define CUBE_METAL_EXPORT CUBE_DLL_IMPORT
#endif // CUBE_MODULE_GAPI_METAL
