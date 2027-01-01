#pragma once
#include <map>

namespace Mlib {

class Utf8Path;
enum class FileStorageLocationTypes;
struct Node;
struct Way;
class OsmBounds;

void save_osm_xml(
    const Utf8Path& filename,
    const OsmBounds& bounds,
    const std::map<std::string, Node>& nodes,
    const std::map<std::string, Way>& ways,
    FileStorageLocationTypes location_types);

}
