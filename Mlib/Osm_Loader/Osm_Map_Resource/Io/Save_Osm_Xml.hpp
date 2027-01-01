#pragma once
#include <map>
#include <optional>
#include <set>
#include <string>

namespace Mlib {

class Utf8Path;
enum class FileStorageLocationTypes;
struct Node;
struct Way;
class OsmBounds;

void save_osm_xml(
    const Utf8Path& filename,
    FileStorageLocationTypes location_types,
    const OsmBounds& bounds,
    const std::map<std::string, Node>& nodes,
    const std::map<std::string, Way>& ways,
    const std::optional<std::set<std::string>>& preserved_tags);

}
