#pragma once
#include <Mlib/Os/Url/Url.hpp>
#include <Mlib/Strings/Utf8_Path.hpp>

namespace Mlib {

Mlib::Url path_to_url(Utf8Path root, Mlib::Url prefix, Utf8Path target);

}
