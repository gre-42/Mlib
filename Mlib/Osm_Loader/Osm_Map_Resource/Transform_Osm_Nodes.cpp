#include "Transform_Osm_Nodes.hpp"
#include <Mlib/Math/Transformation/Transformation_Matrix.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Elements/Elements.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Elements/Nodes_And_Ways.hpp>

using namespace Mlib;

void Mlib::transform_osm_nodes(
    NodesAndWays& naws,
    const TransformationMatrix<double, double, 2>& trafo0,
    const EquirectangularProjection& trafo1)
{
    while (!naws.geo_nodes.empty()) {
        auto it = naws.geo_nodes.begin();
        const auto& node = it->second;
        auto p = trafo0.transform(trafo1.transform(node.position)).casted<CompressedScenePos>();
        if (!naws.nodes.try_emplace(it->first, p, node.tags).second) {
            throw std::runtime_error(std::format("Duplicate node ID: \"{}\"", it->first));
        }
        naws.geo_nodes.erase(it);
    }
}
