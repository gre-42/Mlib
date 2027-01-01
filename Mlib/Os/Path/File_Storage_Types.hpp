#pragma once
#include <Mlib/Iterator/Generator.hpp>
#include <Mlib/Os/Path/Utf8_Path.hpp>

namespace Mlib {

class Url;

enum class FileStorageLocationTypes {
    NONE = 0,
    CACHE = 1 << 0,
    EXTERNAL = 1 << 1,
    RESOURCES = 1 << 2,
    WWW_DIR = 1 << 3,
    TMP_DATA = 1 << 4,
    REMOTE = 1 << 5,
    LOCAL = CACHE | EXTERNAL | RESOURCES | WWW_DIR | TMP_DATA
};

inline FileStorageLocationTypes operator & (FileStorageLocationTypes a, FileStorageLocationTypes b) {
    return (FileStorageLocationTypes)((int)a & (int)b);
}

inline FileStorageLocationTypes operator | (FileStorageLocationTypes a, FileStorageLocationTypes b) {
    return (FileStorageLocationTypes)((int)a | (int)b);
}

inline bool any(FileStorageLocationTypes s) {
    return s != FileStorageLocationTypes::NONE;
}

enum class FileStorageLocationType {
    CACHE = (int)FileStorageLocationTypes::CACHE,
    EXTERNAL = (int)FileStorageLocationTypes::EXTERNAL,
    RESOURCES = (int)FileStorageLocationTypes::RESOURCES,
    WWW_DIR = (int)FileStorageLocationTypes::WWW_DIR,
    TMP_DATA = (int)FileStorageLocationTypes::TMP_DATA,
};

inline FileStorageLocationTypes operator & (FileStorageLocationTypes a, FileStorageLocationType b) {
    return (FileStorageLocationTypes)((int)a & (int)b);
}

struct OverlayMountPoint{
    FileStorageLocationType location_type;
    Utf8Path path;
};

Generator<OverlayMountPoint> get_mount_points(FileStorageLocationTypes filter);
OverlayMountPoint get_first_mount_point(FileStorageLocationTypes filter);

#ifdef __ANDROID__
// Do nothing
#elif __EMSCRIPTEN__
void set_fetch_url(Url url);
const Url& get_fetch_url();
#endif

void append_mount_point(OverlayMountPoint mount_point);

}
