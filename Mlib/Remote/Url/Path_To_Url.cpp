#include "Path_To_Url.hpp"
#include <stdexcept>

using namespace Mlib;

boost::urls::url Mlib::path_to_url(Utf8Path root, boost::urls::url prefix, Utf8Path target) {
    if (!root.is_absolute() || !target.is_absolute()) {
        throw std::invalid_argument("Both root and target paths must be absolute");
    }

    // Normalize both paths and remove trailing slashes (except for "/")
    root = root.lexically_normal();
    if (!root.has_filename() && root.has_parent_path()) {
        root = root.parent_path();
    }

    target = target.lexically_normal();
    if (!target.has_filename() && target.has_parent_path()) {
        target = target.parent_path();
    }

    auto rel = target.lexically_relative(root);

    // Detect changing root drives (e.g. C:\ vs D:\)
    if (rel.empty()) {
        throw std::runtime_error("Target path has a different root than root path");
    }

    // Identical paths -> return prefix as-is
    if (rel == ".") {
        return prefix;
    }

    auto segments = prefix.segments();

    for (auto const& seg : rel.iterable()) {
        if (seg == "." || seg == "..") {
            throw std::runtime_error("Detected illegal character in path");
        }
        if (!seg.empty()) {
            segments.push_back(seg.string());
        }
    }
    return prefix;
}
