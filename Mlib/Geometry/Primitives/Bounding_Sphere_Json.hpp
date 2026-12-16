#pragma once
#include <Mlib/Geometry/Primitives/Bounding_Sphere.hpp>
#include <Mlib/Json/Json_View.hpp>
#include <Mlib/Misc/Argument_List.hpp>

namespace Mlib {

namespace BoundingSphereArgs {
BEGIN_ARGUMENT_LIST;
DECLARE_ARGUMENT(center);
DECLARE_ARGUMENT(radius);
}

template <class TData, size_t tndim>
void from_json(const nlohmann::json& j, DefaultUninitialized<BoundingSphere<TData, tndim>>& bs) {
    JsonView jv{ j };
    jv.validate(BoundingSphereArgs::options);
    bs.base().center = jv.at<EFixedArray<TData, tndim>>(BoundingSphereArgs::center);
    bs.base().radius = jv.at<TData>(BoundingSphereArgs::radius);
}

}
