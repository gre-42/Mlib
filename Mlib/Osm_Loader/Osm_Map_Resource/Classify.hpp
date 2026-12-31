#pragma once

namespace Mlib {

struct Way;

bool is_street_like(const Way& way);
bool is_not_street_like(const Way& way);

}
