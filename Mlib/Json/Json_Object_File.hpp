#pragma once
#include <Mlib/Json/Base.hpp>
#include <Mlib/Json/Json_View.hpp>
#include <Mlib/Os/Path/Utf8_Path.hpp>
#include <Mlib/Os/Threads/Lockable_Object.hpp>

namespace Mlib {

class JsonObjectFile: public JsonView {
public:
    JsonObjectFile();
    ~JsonObjectFile();
    void load_from_file(const Utf8Path& filename);
};

using LockableJsonObjectFile = LockableObject<JsonObjectFile>;

}
