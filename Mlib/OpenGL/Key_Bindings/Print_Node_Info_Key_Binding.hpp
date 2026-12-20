#pragma once
#include <Mlib/Memory/Dangling_Base_Class.hpp>
#include <Mlib/Memory/Destruction_Functions.hpp>
#include <Mlib/OpenGL/Ui/Button_Press.hpp>
#include <cstddef>
#include <functional>

namespace Mlib {

class SceneNode;
class GeographicMapping;

struct PrintNodeInfoKeyBinding {
    std::function<DanglingBaseClassPtr<SceneNode>()> dynamic_node;
    ButtonPress button_press;
    const GeographicMapping* geographic_mapping;
    DestructionFunctionsRemovalTokens on_destroy_key_bindings;
};

}
