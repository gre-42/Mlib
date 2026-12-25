#pragma once
#include <Mlib/Iterator/Generator.hpp>
#include <Mlib/Strings/Utf8_Path.hpp>

namespace Mlib {

class Url;

enum class FileStorageSourceTypes {
    NONE = 0,
    CACHE = 1 << 0,
    EXTERNAL = 1 << 1,
    RESOURCES = 1 << 2,
    WWW_DIR = 1 << 3,
    REMOTE = 1 << 4,
    LOCAL = CACHE | EXTERNAL | RESOURCES | WWW_DIR
};

inline FileStorageSourceTypes operator & (FileStorageSourceTypes a, FileStorageSourceTypes b) {
    return (FileStorageSourceTypes)((int)a & (int)b);
}

inline FileStorageSourceTypes operator | (FileStorageSourceTypes a, FileStorageSourceTypes b) {
    return (FileStorageSourceTypes)((int)a | (int)b);
}

inline bool any(FileStorageSourceTypes s) {
    return s != FileStorageSourceTypes::NONE;
}

enum class FileStorageDestinationType {
    CACHE = (int)FileStorageSourceTypes::CACHE,
    EXTERNAL = (int)FileStorageSourceTypes::EXTERNAL,
};

inline FileStorageSourceTypes operator & (FileStorageSourceTypes a, FileStorageDestinationType b) {
    return (FileStorageSourceTypes)((int)a & (int)b);
}

enum class FileStorageLocationType {
    CACHE = (int)FileStorageSourceTypes::CACHE,
    EXTERNAL = (int)FileStorageSourceTypes::EXTERNAL,
    RESOURCES = (int)FileStorageSourceTypes::RESOURCES,
    WWW_DIR = (int)FileStorageSourceTypes::WWW_DIR,
};

inline FileStorageSourceTypes operator & (FileStorageSourceTypes a, FileStorageLocationType b) {
    return (FileStorageSourceTypes)((int)a & (int)b);
}

struct OverlayMountPoint{
    FileStorageLocationType location_type;
    Utf8Path path;
};

Generator<OverlayMountPoint> get_mount_points();
const Utf8Path& get_base_path(FileStorageLocationType type);

#ifdef __ANDROID__
// Do nothing
#elif __EMSCRIPTEN__
void set_fetch_url(Url url);
const Url& get_fetch_url();
#else
void append_www_dir(Utf8Path path);
#endif

}
