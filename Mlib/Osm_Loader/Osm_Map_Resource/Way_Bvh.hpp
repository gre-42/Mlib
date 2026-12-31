#pragma once
#include <Mlib/Geometry/Primitives/Bvh.hpp>
#include <Mlib/Iterator/Sized_Forward_Range.hpp>
#include <Mlib/Scene_Config/Scene_Precision.hpp>

namespace Mlib {

struct Node;
enum class WayNotFoundBehavior;

class WayBvh {
    using Line2d = FixedArray<CompressedScenePos, 2, 2>;
public:
    WayBvh();
    explicit WayBvh(const SizedForwardRange<const Line2d&>& way_segments);
    ~WayBvh();
    void add_path(const SizedForwardRange<const FixedArray<CompressedScenePos, 2>&>& path);
    [[nodiscard]] bool nearest_way(
        const FixedArray<CompressedScenePos, 2>& position,
        CompressedScenePos max_dist,
        FixedArray<double, 2>& dir,
        CompressedScenePos& distance) const;
    FixedArray<CompressedScenePos, 2> project_onto_way(
        const std::string& node_id,
        const Node& node,
        double scale,
        WayNotFoundBehavior way_not_found_behavior) const;
private:
    Bvh<CompressedScenePos, 2, Line2d> bvh_;
};

}
