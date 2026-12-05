#pragma once
#include <Mlib/Array/Fixed_Array.hpp>
#include <Mlib/Initialization/Default_Uninitialized_Vector.hpp>
#include <Mlib/Map/Map.hpp>
#include <Mlib/Map/Unordered_Map.hpp>
#include <Mlib/Map/Verbose_Map.hpp>
#include <Mlib/Math/Fixed_Math.hpp>
#include <Mlib/Math/Interp.hpp>
#include <Mlib/Scene_Config/Scene_Precision.hpp>
#include <cstdint>
#include <list>
#include <map>
#include <memory>
#include <set>
#include <string>

namespace Mlib {

template <class T>
class VariableAndHash;
template <typename TData, size_t... tshape>
class FixedArray;
template <class TData, size_t... tshape>
class OrderableFixedArray;
class SceneNodeResources;
template <class TPos>
class TriangleList;
struct ResourceInstanceDescriptor;
struct StreetRectangle;
struct ObjectResourceDescriptor;
class ResourceNameCycle;
enum class DrivingDirection: uint32_t;
struct Node;
struct Way;
enum class WayPointSandbox;
struct AngleWay;
struct NeighborWay;
struct AngleCurb;
struct HoleWaypoint;
struct NodeWayInfo;
struct OsmTriangleLists;
struct OsmRectangle2D;
template <class TPos>
struct ColoredVertex;
struct WayInfo;
struct NodeHoleVertex;
class NodeHeightBinding;
enum class RoadType: uint32_t;
template <class TPos>
class ColoredVertexArray;
struct StreetWayPoint;
class BatchResourceInstantiator;
class RacingLineBvh;
struct OsmResourceConfig;

struct DrawStreetsInput {
    const OsmResourceConfig& config;
    SceneNodeResources& scene_node_resources;
    OsmTriangleLists& ground_triangles;
    OsmTriangleLists& air_triangles;
    BatchResourceInstantiator& bri;
    std::list<StreetRectangle>& street_rectangles;
    std::map<OrderableFixedArray<CompressedScenePos, 2>, NodeHeightBinding>& node_height_bindings;
    VerboseMap<WayPointSandbox, std::list<std::pair<StreetWayPoint, StreetWayPoint>>>& way_point_edge_descriptors;
    UUVector<FixedArray<ColoredVertex<float>, 3>>& tunnel_pipe_triangles;
    UUVector<FixedArray<ColoredVertex<float>, 3>>& tunnel_bdry_triangles;
    std::list<FixedArray<CompressedScenePos, 2, 2>>& way_segments;
    const RacingLineBvh& racing_line_bvh;
    const Map<RoadType, VariableAndHash<std::string>>& street_surface_central_resource_names;
    const Map<RoadType, VariableAndHash<std::string>>& street_surface_endpoint0_resource_names;
    const Map<RoadType, VariableAndHash<std::string>>& street_surface_endpoint1_resource_names;
    const Map<RoadType, VariableAndHash<std::string>>& street_bumps_central_resource_names;
    const Map<RoadType, VariableAndHash<std::string>>& street_bumps_endpoint0_resource_names;
    const Map<RoadType, VariableAndHash<std::string>>& street_bumps_endpoint1_resource_names;
    const std::map<std::string, Node>& nodes;
    const std::map<std::string, Way>& ways;
    float scale;
    const std::map<RoadType, float>& uv_scales;
    float uv_scale_crossings;
    const UnorderedMap<RoadType, float>& default_street_width;
    float default_lane_width;
    float default_tunnel_pipe_width;
    CompressedScenePos default_tunnel_pipe_height;
    bool only_raceways_and_walls;
    const std::string& name_pattern;
    const std::set<std::string>& excluded_highways;
    const std::set<std::string>& path_tags;
    const std::set<std::string>& included_aeroways;
    float curb_alpha_;
    float curb2_alpha_;
    FixedArray<float, 2> curb_uv = fixed_nans<float, 2>();
    FixedArray<float, 2> curb2_uv = fixed_nans<float, 2>();
    FixedArray<float, 3> curb_color_ = fixed_nans<float, 3>();
    float racing_line_width_x;
    float racing_line_scale_y;
    ResourceNameCycle& stop_signs;
    bool with_height_bindings;
    DrivingDirection driving_direction;
    Interp<double> layer_heights;
    bool use_terrain_holes;
};

class DrawStreets: private DrawStreetsInput {
public:
    explicit DrawStreets(const DrawStreetsInput& in);
    ~DrawStreets();
private:
    void initialize_arrays();
    void calculate_neighbors();
    void draw_streets();
    void draw_holes();
    void draw_streets_add_waypoints(
        const OsmRectangle2D& rect,
        float curb_alpha,
        float curb2_alpha,
        unsigned int nlanes,
        float lane_shift,
        const std::string& node_id,
        const AngleWay& angle_way);
    void draw_streets_draw_ways(
        const OsmRectangle2D& rect,
        const std::string& node_id,
        const AngleWay& angle_way);
    void draw_streets_find_hole_contours(
        const OsmRectangle2D& rect,
        const std::string& node_id,
        const AngleWay& angle_way,
        float node_angle);
    void draw_streets_find_hole_waypoints(
        const OsmRectangle2D& rect,
        const std::string& node_id,
        const AngleWay& angle_way,
        float curb_alpha,
        float curb2_alpha,
        float lane_shift);
        VariableAndHash<std::string> auto_model_name(
        const std::string& node_id,
        const AngleWay& angle_way,
        const Map<RoadType, VariableAndHash<std::string>>& central_resource_names,
        const Map<RoadType, VariableAndHash<std::string>>& endpoint0_resource_names,
        const Map<RoadType, VariableAndHash<std::string>>& endpoint1_resource_names) const;
    std::map<std::string, WayInfo> way_infos;
    std::map<std::string, std::map<float, AngleWay>> node_angles;
    std::map<std::string, std::map<std::string, NeighborWay>> node_neighbors;
    std::map<std::string, std::map<AngleCurb, NodeHoleVertex>> node_hole_contours;
    std::map<std::string, std::map<AngleCurb, NodeHoleVertex>> air_support_node_hole_contours;
    std::map<std::string, std::map<AngleCurb, NodeHoleVertex>> tunnel_node_hole_contours;
    VerboseMap<WayPointSandbox, std::map<std::string, HoleWaypoint>> node_hole_waypoints;
    std::map<std::string, NodeWayInfo> node_way_info;
};

}
