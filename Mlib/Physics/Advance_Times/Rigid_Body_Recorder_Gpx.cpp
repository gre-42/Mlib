#include "Rigid_Body_Recorder_Gpx.hpp"
#include <Mlib/Geography/Scaled_Web_Mercator.hpp>
#include <Mlib/Math/Fixed_Rodrigues.hpp>
#include <Mlib/Memory/Object_Pool.hpp>
#include <Mlib/Physics/Advance_Times/Countdown_Physics.hpp>
#include <Mlib/Physics/Misc/Track_Element.hpp>
#include <Mlib/Physics/Rigid_Body/Rigid_Body_Vehicle.hpp>
#include <Mlib/Scene_Graph/Elements/Scene_Node.hpp>
#include <stdexcept>

using namespace Mlib;

RigidBodyRecorderGpx::RigidBodyRecorderGpx(
    const std::string& filename,
    const DanglingBaseClassRef<SceneNode>& recorded_node,
    const DanglingBaseClassRef<RigidBodyVehicle>& rb,
    const GeographicMapping* geographic_coordinates,
    const CountdownPhysics* countdown_start)
    : countdown_start_{ countdown_start }
    , recorded_node_{ recorded_node.ptr() }
    , rb_{ rb.ptr() }
    , geographic_coordinates_{ geographic_coordinates }
    , track_writer_{ filename }
    , start_time_{ std::chrono::steady_clock::now() }
{
    recorded_node_->clearing_observers.add({ *this, CURRENT_SOURCE_LOCATION });
}

RigidBodyRecorderGpx::~RigidBodyRecorderGpx() {
    on_destroy.clear();
}

void RigidBodyRecorderGpx::advance_time(float dt, const StaticWorld& world) {
    if (recorded_node_ == nullptr) {
        return;
    }
    if ((countdown_start_ != nullptr) && countdown_start_->counting()) {
        return;
    }
    if (geographic_coordinates_ == nullptr) {
        throw std::runtime_error("RigidBodyRecorderGpx::advance_time without geographic mapping");
    }
    track_writer_.write(geographic_coordinates_->transform(rb_->rbp_.abs_position().casted<double>()));
}

void RigidBodyRecorderGpx::notify_destroyed(SceneNode& destroyed_object) {
    rb_ = nullptr;
    recorded_node_ = nullptr;
    global_object_pool.remove(this);
}
