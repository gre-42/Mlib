#include "Env.hpp"
#include <Mlib/Os/Path/Resolve_Child_Path.hpp>
#include <Mlib/Strings/String_View_To_Number.hpp>
#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <optional>
#include <stdexcept>

using namespace Mlib;

static std::mutex app_dir_mutex_;
static std::mutex tmp_dir_mutex_;
static std::optional<Utf8Path> g_app_dir;
static std::optional<Utf8Path> g_tmp_dir;

std::optional<std::string> Mlib::try_getenv(const char* name) {
    static std::mutex mutex;
    std::scoped_lock lock{mutex};
    const char* result = std::getenv(name);
    if (result == nullptr) {
        return std::nullopt;
    } else {
        return result;
    }
}

std::string Mlib::str_getenv(const char* name) {
    auto res = try_getenv(name);
    if (res.has_value()) {
        return *res;
    } else {
        throw std::runtime_error("No environment variable with name \"" + std::string{ name } + "\" exists");
    }
}

std::string Mlib::getenv_default(const char* name, const std::string& deflt) {
    auto result = try_getenv(name);
    if (!result.has_value()) {
        return deflt;
    } else {
        return *result;
    }
}

float Mlib::getenv_default_float(const char* n, float deflt) {
    auto v = try_getenv(n);
    if (!v.has_value()) {
        return deflt;
    }
    return Mlib::safe_stof(*v);
}

int Mlib::getenv_default_int(const char* n, int deflt) {
    auto v = try_getenv(n);
    if (!v.has_value()) {
        return deflt;
    }
    return Mlib::safe_stoi(*v);
}

unsigned int Mlib::getenv_default_uint(const char* n, unsigned int deflt) {
    auto v = try_getenv(n);
    if (!v.has_value()) {
        return deflt;
    }
    return Mlib::safe_stou(*v);
}

size_t Mlib::getenv_default_size_t(const char* n, size_t deflt) {
    auto v = try_getenv(n);
    if (!v.has_value()) {
        return deflt;
    }
    return Mlib::safe_stoz(*v);
}

bool Mlib::getenv_default_bool(const char* n, bool deflt) {
    auto v = try_getenv(n);
    if (!v.has_value()) {
        return deflt;
    }
    return Mlib::safe_stob(*v);
}

#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
Utf8Path Mlib::get_appdata_directory() {
    return "/";
}
#else
void Mlib::set_app_reldir(const Utf8Path& app_reldir) {
    std::scoped_lock lock{app_dir_mutex_};
    if (g_app_dir.has_value()) {
        throw std::runtime_error("App dir already set");
    }
#if defined(__linux__) || defined(__APPLE__)
    auto parent = try_getenv("HOME");
#elif _WIN32
    auto parent = try_getenv("APPDATA");
#else
    #error Could not determine OS
#endif
    if (!parent.has_value()) {
        throw std::runtime_error("Could not determine home directory");
    }
    g_app_dir.emplace(resolve_child_path(1, *parent, app_reldir));
}

void Mlib::set_tmp_reldir(const Utf8Path& tmp_reldir) {
    std::scoped_lock lock{tmp_dir_mutex_};
    if (g_tmp_dir.has_value()) {
        throw std::runtime_error("Temp reldir already set");
    }
#if defined(__linux__) || defined(__APPLE__)
    auto parent = getenv_default("TMPDIR", "/tmp");
    g_tmp_dir.emplace(resolve_child_path(1, parent, tmp_reldir));
#elif defined(_WIN32)
    auto parent = try_getenv("TEMP");
    if (!parent.has_value()) {
        parent = try_getenv("TMP");
    }
    if (!parent.has_value()) {
        throw std::runtime_error("Could not determine temporary directory");
    }
    g_tmp_dir.emplace(resolve_child_path(1, *parent, tmp_reldir));
#else
    #error Could not determine OS
#endif
}

Utf8Path Mlib::get_appdata_directory() {
    std::scoped_lock lock{app_dir_mutex_};
    if (!g_app_dir.has_value()) {
        throw std::runtime_error("set_app_reldir not called before get_appdata_directory");
    }
    return *g_app_dir;
}

Utf8Path Mlib::get_tmpdata_directory() {
    std::scoped_lock lock{tmp_dir_mutex_};
    if (!g_tmp_dir.has_value()) {
        throw std::runtime_error("set_tmp_reldir not called before get_tmpdata_directory");
    }
    return *g_tmp_dir;
}

#endif
