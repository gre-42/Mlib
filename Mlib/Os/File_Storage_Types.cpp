#include "File_Storage_Types.hpp"
#include <Mlib/Map/Ordered_Map.hpp>
#include <Mlib/Os/Url/Url.hpp>
#include <optional>

using namespace Mlib;

static std::optional<Url> fetch_url_;

static OrderedUnorderedMap<FileStorageLocationType, Utf8Path>& get_mount_points_internal() {
    static OrderedUnorderedMap<FileStorageLocationType, Utf8Path> result{{
        #ifdef __ANDROID__
        // Do nothing
        #elifdef __EMSCRIPTEN__
        {FileStorageLocationType::CACHE, "/cache"},
        {FileStorageLocationType::EXTERNAL, "/ext"},
        {FileStorageLocationType::RESOURCES, "/res"},
        #else
        {FileStorageLocationType::EXTERNAL, ""},
        #endif
    }};
    return result;
}

Generator<OverlayMountPoint> Mlib::get_mount_points(FileStorageLocationTypes filter) {
    for (const auto& [type, base] : get_mount_points_internal()) {
        if (any(filter & type)) {
            co_yield OverlayMountPoint{type, base};
        }
    }
}

const OverlayMountPoint& Mlib::get_first_mount_point(FileStorageLocationTypes filter) {
    for (const auto& m : get_mount_points(filter)) {
        return m;
    }
    throw std::runtime_error(std::format("Could not find destination mount point of type {}", (int)filter));
}

#ifdef __ANDROID__
// Do nothing
#elifdef __EMSCRIPTEN__
void Mlib::set_fetch_url(Url url) {
    if (fetch_url_.has_value()) {
        throw std::runtime_error("Fetch URL already set");
    }
    fetch_url_.emplace(std::move(url));
}
const Url& Mlib::get_fetch_url() {
    if (!fetch_url_.has_value()) {
        throw std::runtime_error("Fetch URL not set");
    }
    return *fetch_url_;
}
#else
void Mlib::append_www_dir(Utf8Path path) {
    if (!get_mount_points_internal().try_emplace(
        FileStorageLocationType::WWW_DIR,
        std::move(path)).second)
    {
        throw std::runtime_error("www_dir already added");
    }
}
#endif
