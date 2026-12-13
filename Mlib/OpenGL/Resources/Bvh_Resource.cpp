#include "Bvh_Resource.hpp"
#include <Mlib/Geometry/Colored_Vertex.hpp>
#include <Mlib/Geometry/Mesh/Colored_Vertex_Array.hpp>
#include <Mlib/Geometry/Physics_Material.hpp>
#include <Mlib/Geometry/Primitives/Bvh.hpp>
#include <Mlib/Math/Fixed_Math.hpp>
#include <Mlib/OpenGL/Resources/Colored_Vertex_Array_Resource.hpp>
#include <Mlib/Scene_Config/Bvh_Config.hpp>
#include <Mlib/Scene_Config/Scene_Precision.hpp>
#include <Mlib/Scene_Graph/Elements/Make_Scene_Node.hpp>
#include <Mlib/Scene_Graph/Elements/Scene_Node.hpp>
#include <Mlib/Scene_Graph/Instantiation/Child_Instantiation_Options.hpp>

using namespace Mlib;

BvhResource::BvhResource(
    const std::list<std::shared_ptr<ColoredVertexArray<float>>>& cvas)
    : ISceneNodeResource{"BvhResource"}
    , cvas_{ cvas }
    , bvh_{ {0.5f, 0.5f, 0.5f}, BVH_LEVELS_05 }
{
    for (const auto& cva : cvas) {
        for (const auto& t : cva->triangles) {
            auto aabb = AxisAlignedBoundingBox<float, 3>::empty();
            for (const auto& p : t.flat_iterable()) {
                aabb.extend(p.position);
            }
            bvh_.insert(aabb, BvhResourcePayload{ cva, t });
        }
    }
}

static void instantiate_bvh(
    const VariableAndHash<std::string>& name,
    const DanglingBaseClassRef<SceneNode>& scene_node,
    const FixedArray<float, 3>& position_shift,
    const RenderableResourceFilter& renderable_resource_filter,
    const Bvh<float, 3, BvhResourcePayload>& bvh,
    const ChildInstantiationOptions& options)
{
    if (!bvh.data().empty()) {
        auto aabb = AxisAlignedBoundingBox<float, 3>::empty();
        std::map<std::shared_ptr<ColoredVertexArray<float>>, std::list<const FixedArray<ColoredVertex<float>, 3>*>> cvas;
        bvh.data().visit_all([&](const auto& d){
            cvas[d.payload().cva].push_back(&d.payload().triangle);
            aabb.extend(d.primitive());
            return true;
        });
        auto center = aabb.center();
        auto node = make_unique_scene_node(
            (center - position_shift).casted<ScenePos>(),
            fixed_zeros<float, 3>(),
            1.f,
            std::nullopt,
            PoseInterpolationMode::DISABLED);
        std::list<std::shared_ptr<ColoredVertexArray<float>>> lcvas;
        for (const auto& [mm, cva] : cvas) {
            UUVector<FixedArray<ColoredVertex<float>, 3>> vcva(cva.size());
            for (const auto& tri : cva) {
                auto t = *tri;
                for (auto& p : t->flat_iterable()) {
                    p.position -= center;
                }
                vcva.emplace_back(t);
            }
            lcvas.push_back(std::make_shared<ColoredVertexArray<float>>(
                *name,                                                      // name
                mm->meta.material,                                          // material
                mm->meta.morphology,                                        // physics_material
                ModifierBacklog{},                                          // modifier_backlog
                UUVector<FixedArray<ColoredVertex<float>, 4>>{},            // quads
                std::move(vcva),                                            // triangles
                UUVector<FixedArray<ColoredVertex<float>, 2>>{},            // lines
                UUVector<FixedArray<std::vector<BoneWeight>, 3>>{},         // triangle_bone_weights
                UUVector<FixedArray<float, 3>>{},                           // continuous_triangle_texture_layers
                UUVector<FixedArray<uint8_t, 3>>{},                         // discrete_triangle_texture_layers
                std::vector<UUVector<FixedArray<float, 3, 2>>>(),           // uv1
                std::vector<UUVector<FixedArray<float, 3>>>(),              // cweight
                UUVector<FixedArray<float, 3>>(),                           // alpha
                UUVector<FixedArray<float, 4>>()));                         // interiormap_uvmap
            // lcvas.back()->material.is_small = true;
            // lcvas.back()->material.aggregate_mode = AggregateMode::SORTED_CONTINUOUSLY;
        }
        std::make_shared<ColoredVertexArrayResource>(
                lcvas,
                std::list<std::shared_ptr<ColoredVertexArray<CompressedScenePos>>>{})->
            instantiate_child_renderable(ChildInstantiationOptions{
                .instance_name = VariableAndHash<std::string>{ "renderable_bvh" },
                .scene_node = node.ref(CURRENT_SOURCE_LOCATION),
                .interpolation_mode = options.interpolation_mode,
                .renderable_resource_filter = renderable_resource_filter});
        scene_node->add_child(VariableAndHash<std::string>{*name + "_data"}, std::move(node));
    }
    size_t i = 0;
    for (const auto& c : bvh.children().iterable()) {
        auto node = make_unique_scene_node(
            (c->first.center() - position_shift).casted<ScenePos>(),
            fixed_zeros<float, 3>(),
            1.f,
            std::nullopt,
            PoseInterpolationMode::DISABLED);
        instantiate_bvh(
            name,
            node.ref(CURRENT_SOURCE_LOCATION),
            position_shift + node->position().casted<float>(),
            renderable_resource_filter,
            c->second,
            options);
        scene_node->add_child(VariableAndHash<std::string>{"bvh_" + std::to_string(i)}, std::move(node));
        ++i;
    }
}

void BvhResource::instantiate_child_renderable(const ChildInstantiationOptions& options) const
{
    instantiate_bvh(
        options.instance_name,
        options.scene_node,
        fixed_zeros<float, 3>(),
        options.renderable_resource_filter,
        bvh_,
        options);
}
