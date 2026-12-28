#include "Path_To_Url.hpp"
#include <stdexcept>

using namespace Mlib;

Url Mlib::path_to_url(Url prefix, Utf8Path target) {
    if (!target.is_relative()) {
        throw std::invalid_argument("Target path must be relative");
    }

    // Normalize target path and remove trailing slashes
    target = target.lexically_normal();
    if (!target.has_filename() && target.has_parent_path()) {
        target = target.parent_path();
    }

    // Identical/empty paths -> return prefix as-is
    if (target.empty() || target == ".") {
        return prefix;
    }

    auto segments = prefix.segments();

    for (auto const& seg : target.iterable()) {
        if (seg == "." || seg == "..") {
            throw std::runtime_error("Detected illegal character in path");
        }
        if (!seg.empty()) {
            segments.push_back(seg.string());
        }
    }
    return prefix;
}
