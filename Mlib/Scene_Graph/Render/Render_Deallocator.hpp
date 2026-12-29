#pragma once
#include <Mlib/Memory/Deallocators.hpp>

#ifdef _MSC_VER
#ifdef MlibSceneGraph_EXPORTS
#define MLIB_SCENE_GRAPH_API __declspec(dllexport)
#else
#define MLIB_SCENE_GRAPH_API __declspec(dllimport)
#endif
#else
#define MLIB_SCENE_GRAPH_API
#endif

namespace Mlib {

MLIB_SCENE_GRAPH_API extern Deallocators render_deallocator;

}
