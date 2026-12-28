#pragma once
#include <Mlib/Os/Url/Url.hpp>
#include <Mlib/Strings/Utf8_Path.hpp>

namespace Mlib {

Url path_to_url(Url prefix, Utf8Path target);

}
