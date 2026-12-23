#pragma once

namespace Mlib {

enum class FileStorageSourceTypes {
    NONE = 0,
    RESOURCES = 1 << 0,
    EXTERNAL = 1 << 1,
    CACHE = 1 << 2,
    REMOTE = 1 << 3,
    LOCAL = RESOURCES | EXTERNAL | CACHE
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
    EXTERNAL = (int)FileStorageSourceTypes::EXTERNAL,
    CACHE = (int)FileStorageSourceTypes::CACHE
};

inline FileStorageSourceTypes operator & (FileStorageSourceTypes a, FileStorageDestinationType b) {
    return (FileStorageSourceTypes)((int)a & (int)b);
}

}
