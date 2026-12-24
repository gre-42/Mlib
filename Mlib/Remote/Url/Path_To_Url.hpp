#pragma once
#include <Mlib/Strings/Utf8_Path.hpp>
#include <boost/url.hpp>

namespace Mlib {

boost::urls::url path_to_url(Utf8Path root, boost::urls::url prefix, Utf8Path target);

}
