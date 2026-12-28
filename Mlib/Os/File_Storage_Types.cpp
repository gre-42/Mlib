#include "File_Storage_Types.hpp"
#include <Mlib/Map/Ordered_Map.hpp>
#include <Mlib/Os/Url/Url.hpp>
#include <optional>

using namespace Mlib;

static std::optional<Url> fetch_url_;

static OrderedUnorderedMap<FileStorageLocationType, std::list<Utf8Path>>& get_mount_points_internal() {
    static OrderedUnorderedMap<FileStorageLocationType, std::list<Utf8Path>> result{{
        #ifdef __ANDROID__
        // Do nothing
        #elifdef __EMSCRIPTEN__
        {FileStorageLocationType::CACHE, {"/cache"}},
        {FileStorageLocationType::EXTERNAL, {"/ext"}},
        {FileStorageLocationType::RESOURCES, {"/res"}},
        #else
        // Empty list (use "append_mount_point(...)")
        #endif
    }};
    return result;
}

Generator<OverlayMountPoint> Mlib::get_mount_points(FileStorageLocationTypes filter) {
    for (const auto& [type, bases] : get_mount_points_internal()) {
        if (any(filter & type)) {
            for (const auto& base : bases) {
                co_yield OverlayMountPoint{type, base};
            }
        }
    }
}

OverlayMountPoint Mlib::get_first_mount_point(FileStorageLocationTypes filter) {
    for (auto&& m : get_mount_points(filter)) {
        return std::move(m);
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
void Mlib::append_mount_point(OverlayMountPoint mount_point) {
    auto& m = get_mount_points_internal();
    {
        auto it = m.try_at(mount_point.location_type);
        if (it != nullptr) {
            it->push_back(std::move(mount_point.path));
            return;
        }
    }
    if (!m.try_emplace(
        mount_point.location_type,
        std::list{std::move(mount_point.path)}).second)
    {
        throw std::runtime_error(std::format(
            "Data race while adding mount point: {}, \"{}\"",
            (int)mount_point.location_type,
            mount_point.path.string()));
    }
}
#endif
