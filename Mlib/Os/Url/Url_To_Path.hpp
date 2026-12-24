#pragma once
// boost::urls::parse_path is not header-only,
// but it is only used by the dedicated server.
#ifndef __EMSCRIPTEN__
#include <Mlib/Strings/Utf8_Path.hpp>
#include <boost/url/parse_path.hpp>
#include <boost/url/url_view.hpp>

namespace Mlib {

template <typename T>
concept UrlSegment = std::convertible_to<T, boost::urls::url_view>;

template <UrlSegment... Args>
Utf8Path url_to_path(Utf8Path root, Args&&... targets) {
    auto process_one = [&](boost::core::string_view target) {
        auto parsed = boost::urls::parse_path(target);
        if (parsed.has_error()) {
            throw std::system_error(parsed.error(), (std::stringstream() << "Could not parse \"" << target << '"').str());
        }
        for (auto const& seg : *parsed) {
            if ((seg == ".") || (seg == "..")) {
                throw std::runtime_error("Detected illegal character in URL");
            }
            root /= Utf8Path{seg};
        }
    };

    (process_one(boost::core::string_view(std::forward<Args>(targets))), ...);
    return root;
}

}

#endif
