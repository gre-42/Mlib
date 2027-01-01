#pragma once
#include <Mlib/Os/Path/Utf8_Path.hpp>
#include <concepts>
#include <cstddef>
#include <format>
#include <stdexcept>

namespace Mlib {

template <typename T>
concept PathSegment = std::convertible_to<T, Utf8Path>;

template <PathSegment... Args>
Utf8Path resolve_child_path(std::size_t min_depth, Utf8Path root, Args&&... targets) {
    std::size_t depth = 0;

    auto process_one = [&](const Utf8Path& target) {
        if (target.is_absolute() || target.has_root_name() || target.has_root_directory()) {
            throw std::runtime_error(std::format("Child path must be relative: \"{}\"", target.string()));
        }
        for (const auto& seg : target.iterable()) {
            // Ignore empty segments (i.e. trailing slashes), and single dots
            if (seg.empty() || (seg == ".")) {
                continue;
            }
            if (seg == "..") {
                if (depth == 0) {
                    throw std::runtime_error(std::format("Detected illegal path traversal in: \"{}\"", target.string()));
                }
                root = root.parent_path();
                --depth;
            } else {
                root /= seg;
                ++depth;
            }
        }
    };

    (process_one(Utf8Path(std::forward<Args>(targets))), ...);
    if (depth < min_depth) {
        throw std::runtime_error(std::format(
            "Minimum path depth violated ({} < {}): \"{}\"", depth, min_depth, root.string()));
    }
    return root;
}

template <PathSegment... Args>
Utf8Path resolve_child_path(Utf8Path root, Args&&... targets) {
    return resolve_child_path(0, root, std::forward<Args>(targets)...);
}

}
