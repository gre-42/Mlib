#pragma once
#include <Mlib/Os/Path/Utf8_Path.hpp>
#include <Mlib/Os/Url/Url.hpp>

namespace Mlib {

Url path_to_url(Url prefix, Utf8Path target);

}
