#pragma once
#include <Mlib/Array/Fixed_Array.hpp>
#include <Mlib/Geometry/Mesh/Colored_Vertex_Array_Filter.hpp>
#include <Mlib/Hashing/Variable_And_Hash.hpp>
#include <Mlib/Memory/Dangling_Base_Class.hpp>
#include <Mlib/Physics/Rigid_Body/Rigid_Body_Vehicle_Flags.hpp>
#include <Mlib/Physics/Rigid_Body/Rigid_Body_Vehicle_Flags_Local.hpp>
#include <Mlib/Scene/Load_Physics_Scene_Instance_Function.hpp>
#include <Mlib/Scene_Config/Scene_Precision.hpp>
#include <cstddef>
#include <optional>
#include <string>

namespace Mlib {

struct LoadSceneJsonUserFunctionArgs;
template <class TDir, class TPos, size_t n>
class TransformationMatrix;
enum class CollidableMode;
class RigidBodyVehicle;
enum class LimitSources;

struct CreateRigidCuboidArgs {
    const VariableAndHash<std::string>& node;
    const std::string& name;
    const std::string& asset_id;
    float mass;
    FixedArray<float, 3> size;
    FixedArray<float, 3> com;
    FixedArray<float, 3> v;
    FixedArray<float, 3> w;
    FixedArray<float, 3> I_rotation;
    LimitSources limit_sources;
    const TransformationMatrix<double, double, 3>* geographic_coordinates;
    RigidBodyVehicleFlags flags = RigidBodyVehicleFlags::NONE;
    RigidBodyVehicleFlagsLocal flags_local = RigidBodyVehicleFlagsLocal::NONE;
    CompressedScenePos waypoint_dy = (CompressedScenePos)0.f;
    std::optional<VariableAndHash<std::string>> hitboxes;
    ColoredVertexArrayFilter hitbox_filter;
    CollidableMode collidable_mode;
};

class CreateRigidCuboid: public LoadPhysicsSceneInstanceFunction {
public:
    explicit CreateRigidCuboid(PhysicsScene& physics_scene);
    DanglingBaseClassRef<RigidBodyVehicle> operator () (const CreateRigidCuboidArgs& args) const;
    void execute(const LoadSceneJsonUserFunctionArgs& args) const;
};

}
