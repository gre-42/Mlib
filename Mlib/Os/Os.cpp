#include "Os.hpp"
#include <Mlib/AGameHelper/Emscripten/AAnimation_Frame_Worker.hpp>
#include <Mlib/Memory/Destruction_Guard.hpp>
#include <Mlib/Memory/Float_To_Integral.hpp>
#include <Mlib/Memory/Integral_To_Float.hpp>
#include <Mlib/Os/Io/Binary.hpp>
#include <Mlib/Os/Path/Weakly_Canonical_Preserve_Symlinks.hpp>
#include <Mlib/Os/Preload.hpp>
#include <Mlib/Os/Threads/Thread_Top.hpp>
#include <Mlib/Os/Url/Path_To_Url.hpp>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <future>
#include <map>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_set>

#ifdef __EMSCRIPTEN__
#include <cerrno>
#include <cstring>
#include <emscripten.h>
#include <emscripten/fetch.h>
#include <emscripten/threading.h>
#include <emscripten/wasmfs.h>
#include <semaphore>
#include <sys/stat.h>
#include <unistd.h>
#endif

#ifdef __ANDROID__
#include <Mlib/Os/Android/AUi.hpp>
#include <Mlib/Os/Android/NDKHelper.h>
#else
#include <Mlib/Os/Set_Thread_Name_Native.hpp>
#include <iostream>
#endif

using namespace Mlib;

static LogLevel g_log_level = LogLevel::INFO;

LogLevel Mlib::log_level_from_string(const std::string& s) {
    static const std::map<std::string, LogLevel> m{
        {"info", LogLevel::INFO},
        {"warn", LogLevel::WARNING},
        {"error", LogLevel::ERROR}
    };
    auto it = m.find(s);
    if (it == m.end()) {
        throw std::runtime_error("Unknown log level: \"" + s + '"');
    }
    return it->second;
}

void Mlib::set_log_level(LogLevel log_level) {
    g_log_level = log_level;
}

LogBuf::LogBuf(const std::function<void(const std::string&)>& write)
    : write_{ write }
{}

int LogBuf::sync() {
    // From: https://stackoverflow.com/questions/14265581/parse-split-a-string-in-c-using-string-delimiter-standard-c
    char delimiter = '\n';
    std::string s = str();
    size_t last = 0;
    size_t next = 0;
    while ((next = s.find(delimiter, last)) != std::string::npos) {
        write_(s.substr(last, next-last));
        last = next + 1;
    }
    str(s.substr(last));
    return 0;
}

LLog::LLog(
    LogFlags flags,
    std::function<void(const std::string&)> write)
    : std::ostream{ &buf_ }
    , flags_{ flags }
    , write_{ std::move(write) }
    , buf_{ write_ }
{}

LLog::~LLog() {
    flush();
    if (any(flags_ & LogFlags::NO_APPEND_NEWLINE)) {
        if (!buf_.str().empty()) {
            verbose_abort("Destroyed log is not empty despite NO_APPEND_NEWLINE. Please manually append a newline.");
        }
    } else {
        write_(buf_.str());
    }
}

std::ostream& LLog::ref() const {
    return *const_cast<LLog*>(this);
}

#ifdef __ANDROID__

static Utf8Path get_path_in_files_dir(
    const std::initializer_list<std::string>& child_path,
    FileStorageLocationTypes storage_type)
{
    std::string res = AUi::GetFilesDir(storage_type);
    for (const auto& s : child_path) {
        res += '/' + s;
    }
    return weakly_canonical_preserve_symlinks(res);
}

LLog Mlib::linfo(LogFlags flags) {
    static std::mutex mutex;
    static std::string last_message;
    return LLog{
        flags,
        [&, flags](const std::string& s) {
            if (g_log_level >= LogLevel::INFO) {
                std::scoped_lock lock{ mutex };
                if (!any(flags & LogFlags::SUPPRESS_DUPLICATES) || (s != last_message)) {
                    LOGI("%s", s.c_str());
                    last_message = s;
                }
            }
        }};
}

LLog Mlib::lwarn(LogFlags flags) {
    static std::mutex mutex;
    static std::string last_message;
    return LLog{
        flags,
        [&, flags](const std::string& s) {
            if (g_log_level >= LogLevel::WARNING) {
                std::scoped_lock lock{ mutex };
                if (!any(flags & LogFlags::SUPPRESS_DUPLICATES) || (s != last_message)) {
                    LOGW("%s", s.c_str());
                    last_message = s;
                }
            }
        }};
}

LLog Mlib::lerr(LogFlags flags) {
    static std::mutex mutex;
    static std::string last_message;
    return LLog{
        flags,
        [&, flags](const std::string& s) {
            if (g_log_level >= LogLevel::ERROR) {
                std::scoped_lock lock{ mutex };
                if (!any(flags & LogFlags::SUPPRESS_DUPLICATES) || (s != last_message)) {
                    LOGE("%s", s.c_str());
                    last_message = s;
                }
            }}};
}

LLog Mlib::lraw(LogFlags flags) {
    if (any(flags & LogFlags::SUPPRESS_DUPLICATES)) {
        throw std::runtime_error("Raw logger cannot suppress duplicates");
    }
    return LLog{
        flags,
        [](const std::string& s) {
            LOGI("%s", s.c_str());
        }};
}

LLog Mlib::lout(LogFlags flags) {
    if (any(flags & LogFlags::SUPPRESS_DUPLICATES)) {
        throw std::runtime_error("Out logger cannot suppress duplicates");
    }
    return LLog{
        flags,
        [](const std::string& s) {
            LOGI("%s", s.c_str());
        }};
}

std::unique_ptr<std::istream> Mlib::create_ifstream(
    const Utf8Path& filename,
    std::ios_base::openmode mode,
    FileStorageLocationTypes source_types)
{
    switch (get_not_preloaded_behavior()) {
    case NotPreloadedBehavior::SILENT:
        // Do nothing
        break;
    case NotPreloadedBehavior::WARN:
        lwarn() << "Opening file \"" << filename.string() << '"';
        break;
    }
    return AUi::OpenFile(filename, mode, source_types);
}

std::vector<std::byte> Mlib::read_file_bytes(
    const Utf8Path& filename,
    FileStorageLocationTypes source_types)
{
    return AUi::ReadFile(filename, source_types);
}

std::unique_ptr<std::ostream> Mlib::create_ofstream(
    const Utf8Path& filename,
    std::ios_base::openmode mode,
    FileStorageLocationTypes storage_type)
{
    auto fn = get_path_in_files_dir({filename}, storage_type);
    return std::make_unique<std::ofstream>(fn, mode);
}

bool Mlib::path_exists(const Utf8Path& filename, FileStorageLocationTypes source_types) {
    return AUi::PathExists(filename, source_types);
}

void Mlib::remove_path(
    const Utf8Path& path,
    FileStorageLocationTypes storage_type)
 {
    std::error_code ec;
    if (!std::filesystem::remove(get_path_in_files_dir({path}, storage_type), ec)) {
        throw std::runtime_error("Could not delete path \"" + path.string() + "\". " + ec.message());
    }
}

void Mlib::rename_path(
    const Utf8Path& from,
    const Utf8Path& to,
    FileStorageLocationTypes storage_type)
{
    std::error_code ec;
    std::filesystem::rename(
        get_path_in_files_dir({from}, storage_type),
        get_path_in_files_dir({to}, storage_type),
        ec);
    if (ec) {
        throw std::runtime_error("Could not rename path \"" + from.string() + "\" to " + to.string() + ". " + ec.message());
    }
}

void Mlib::create_directories(
    const Utf8Path& dirname,
    FileStorageLocationTypes storage_type)
{
    std::error_code ec;
    std::filesystem::create_directories(get_path_in_files_dir({dirname}, storage_type), ec);
    if (ec) {
        throw std::runtime_error("Could not create directories \"" + dirname.string() + "\". " + ec.message());
    }
}

Generator<ndk_helper::DirectoryEntry> Mlib::list_dir(
    const Utf8Path& path,
    const std::function<bool(const ndk_helper::DirectoryEntry& entry)>& filter,
    FileStorageLocationTypes source_types)
{
    for (const auto& entry : AUi::ListDir(path.c_str())) {
        if (filter(entry)) {
            co_yield entry;
        }
    }
}

bool Mlib::is_listable(const ndk_helper::DirectoryEntry& entry) {
    return entry.is_listable();
}

void Mlib::set_thread_name(const std::string& name) {
    AUi::SetThreadName(name);
}

#else

LLog Mlib::linfo(LogFlags flags) {
    static std::mutex mutex;
    static std::string last_message;
    return LLog{
        flags,
        [&, flags](const std::string& s) {
        if (g_log_level >= LogLevel::INFO) {
            std::scoped_lock lock{ mutex };
            if (!any(flags & LogFlags::SUPPRESS_DUPLICATES) || (s != last_message)) {
                std::cerr << "Info: " << s << std::endl;
                last_message = s;
            }
        }}};
}

LLog Mlib::lwarn(LogFlags flags) {
    static std::mutex mutex;
    static std::string last_message;
    return LLog{
        flags,
        [&, flags](const std::string& s) {
            std::scoped_lock lock{ mutex };
            if (!any(flags & LogFlags::SUPPRESS_DUPLICATES) || (s != last_message)) {
                std::cerr << "Warning: " << s << std::endl;
                last_message = s;
            }
        }};
}

LLog Mlib::lerr(LogFlags flags) {
    static std::mutex mutex;
    static std::string last_message;
    return LLog{
        flags,
        [&, flags](const std::string& s) {
            std::scoped_lock lock{ mutex };
            if (!any(flags & LogFlags::SUPPRESS_DUPLICATES) || (s != last_message)) {
                std::cerr << "Error: " << s << std::endl;
                last_message = s;
            }
        }};
}

LLog Mlib::lraw(LogFlags flags) {
    if (any(flags & LogFlags::SUPPRESS_DUPLICATES)) {
        throw std::runtime_error("Raw logger cannot suppress duplicates");
    }
    return LLog{
        flags,
        [](const std::string& s) {
            std::cerr << s << std::endl;
        }};
}

LLog Mlib::lout(LogFlags flags) {
    if (any(flags & LogFlags::SUPPRESS_DUPLICATES)) {
        throw std::runtime_error("Out logger cannot suppress duplicates");
    }
    return LLog{
        flags,
        [](const std::string& s) {
            std::cout << s << std::endl;
        }};
}

Utf8Path resolve_path(const Utf8Path& base, const Utf8Path& filename) {
    return base / filename;
}

// Zero-copy MemoryIStream with seekg / tellg support
struct VectorStreamBuf : std::streambuf {
    explicit VectorStreamBuf(const std::vector<std::byte>& vec) {
        char* begin = reinterpret_cast<char*>(const_cast<std::byte*>(vec.data()));
        this->setg(begin, begin, begin + vec.size());
    }

protected:
    pos_type seekoff(off_type off, std::ios_base::seekdir dir, std::ios_base::openmode which) override {
        if (!(which & std::ios_base::in)) return pos_type(off_type(-1));

        char* target = nullptr;
        if (dir == std::ios_base::beg)      target = eback() + off;
        else if (dir == std::ios_base::cur) target = gptr() + off;
        else if (dir == std::ios_base::end) target = egptr() + off;

        if (!target || target < eback() || target > egptr()) {
            return pos_type(off_type(-1));
        }

        setg(eback(), target, egptr());
        return pos_type(gptr() - eback());
    }

    pos_type seekpos(pos_type sp, std::ios_base::openmode which) override {
        return seekoff(off_type(sp), std::ios_base::beg, which);
    }
};

class MemoryIStream : public std::istream {
public:
    explicit MemoryIStream(std::vector<std::byte>&& data)
        : std::istream(&buf_), data_(std::move(data)), buf_(data_) {}
private:
    std::vector<std::byte> data_;
    VectorStreamBuf buf_;
};

enum class WhatToFetch {
    ALL,
    HEAD
};

#ifdef __EMSCRIPTEN__

struct AsyncFetchContext {
    const char* url;
    WhatToFetch what_to_fetch;
    FunctionGuard* fg;
    std::vector<std::byte>* out_data;
    std::binary_semaphore sem{0};
    unsigned short status = 0;
    bool init_failed = false;
};

// Executed on the unblocked main thread
static void start_fetch_on_main_thread(int unused, void* arg) {
    auto* ctx = static_cast<AsyncFetchContext*>(arg);

    emscripten_fetch_attr_t attr;
    emscripten_fetch_attr_init(&attr);
    std::strcpy(attr.requestMethod, (ctx->what_to_fetch == WhatToFetch::HEAD) ? "HEAD" : "GET");
    attr.attributes = EMSCRIPTEN_FETCH_LOAD_TO_MEMORY; // async
    attr.userData = ctx;

    if (ctx->what_to_fetch == WhatToFetch::ALL) {
        attr.onprogress = [](emscripten_fetch_t* fetch) {
            auto* c = static_cast<AsyncFetchContext*>(fetch->userData);
            if (c->fg == nullptr) {
                verbose_abort("Progress callback not set");
            }
            if (fetch->totalBytes > 0) {
                auto offset = integral_to_float<double>(fetch->dataOffset);
                auto total = integral_to_float<double>(fetch->totalBytes);
                uint32_t percent = float_to_integral<uint32_t>(std::round((offset * 100.) / total));
                c->fg->update(std::format("Download [{}]: {}%", fetch->url, percent));
            } else {
                c->fg->update(std::format("Download [{}]: {} bytes", fetch->url, fetch->dataOffset));
            }
        };
    }

    attr.onsuccess = [](emscripten_fetch_t* fetch) {
        auto* c = static_cast<AsyncFetchContext*>(fetch->userData);
        c->status = fetch->status;
        if (c->what_to_fetch == WhatToFetch::ALL) {
            c->out_data->clear();
            if ((fetch->data != nullptr) && (fetch->numBytes > 0)) {
                c->out_data->resize(fetch->numBytes);
                std::memcpy(c->out_data->data(), fetch->data, fetch->numBytes);
            }
        }
        emscripten_fetch_close(fetch);
        c->sem.release(); // Wake up the waiting pthread
    };

    attr.onerror = [](emscripten_fetch_t* fetch) {
        auto* c = static_cast<AsyncFetchContext*>(fetch->userData);
        c->status = fetch->status; // Contains e.g. 404, 500 or 0 in case of network/CORS errors
        emscripten_fetch_close(fetch);
        c->sem.release(); // Wake up the waiting pthread
    };

    emscripten_fetch_t* fetch = emscripten_fetch(&attr, ctx->url);
    if (fetch == nullptr) {
        ctx->init_failed = true;
        ctx->sem.release();
    }
}

bool fetch_from_remote(const Url& url, std::vector<std::byte>& out_data, WhatToFetch what_to_fetch) {
    FunctionGuard fg{(what_to_fetch == WhatToFetch::ALL)
        ? "Fetch from remote"
        : "Fetch headers from remote"};

    AsyncFetchContext ctx{
        .url = url.c_str(),
        .what_to_fetch = what_to_fetch,
        .fg = &fg,
        .out_data = &out_data
    };

    // Delegate to the main thread and wait for the semaphore below
    emscripten_async_run_in_main_runtime_thread(EM_FUNC_SIG_VIP, start_fetch_on_main_thread, 42, &ctx);
    ctx.sem.acquire();

    if (ctx.init_failed) {
        throw std::runtime_error(std::format("Failed to initialize fetch for URL \"{}\"", url.buffer()));
    }

    if (ctx.status == 200) {
        return true;
    } else if (what_to_fetch == WhatToFetch::HEAD) {
        if (ctx.status != 404) {
            throw std::runtime_error(std::format("HTTP status code is not 404, but {} for URL \"{}\"", ctx.status, url.buffer()));
        }
        return false;
    }

    throw std::runtime_error(std::format("Fetch error (HTTP {}) at: \"{}\"", ctx.status, url.buffer()));
}

bool fetch_path_from_remote(const Utf8Path& path, std::vector<std::byte>& out_data, WhatToFetch what_to_fetch = WhatToFetch::ALL) {
    return fetch_from_remote(
        path_to_url(get_fetch_url(), path),
        out_data,
        what_to_fetch);
}

#else

bool fetch_path_from_remote(const Utf8Path& url, std::vector<std::byte>& out_data, WhatToFetch what_to_fetch = WhatToFetch::ALL) {
    if (what_to_fetch == WhatToFetch::HEAD) {
        return false;
    }
    throw std::runtime_error("Fetch not implemented for PC");
}

#endif // __EMSCRIPTEN__

// Save downloaded data in cache, if CACHE flag is set
void cache_if_requested(const Utf8Path& filename, const std::vector<std::byte>& data, FileStorageLocationTypes source_types) {
    if (any(source_types & FileStorageLocationTypes::CACHE)) {
        auto out = create_ofstream(filename, std::ios::binary, FileStorageLocationTypes::CACHE);
        if (out->fail()) {
            throw std::runtime_error(std::format("Could not open for write: \"{}\"", filename.string()));
        }
        out->write(reinterpret_cast<const char*>(data.data()), integral_cast<std::streamsize>(data.size()));
        out->flush();
        if (out->fail()) {
            throw std::runtime_error(std::format("Could not write to \"{}\"", filename.string()));
        }
    }
}

std::unique_ptr<std::istream> Mlib::create_ifstream(
    const Utf8Path& filename,
    std::ios_base::openmode mode,
    FileStorageLocationTypes source_types)
{
    switch (get_not_preloaded_behavior()) {
    case NotPreloadedBehavior::SILENT:
        // Do nothing
        break;
    case NotPreloadedBehavior::WARN:
        lwarn() << "Opening file \"" << filename.string() << '"';
        break;
    }
    for (const auto& [type, base] : get_mount_points(source_types)) {
        Utf8Path full_path = resolve_path(base, filename);
        auto stream = std::make_unique<std::ifstream>(full_path, mode);
        if (stream->is_open()) {
            return stream;
        }
    }
    if (any(source_types & FileStorageLocationTypes::REMOTE)) {
        std::vector<std::byte> data;
        if (fetch_path_from_remote(filename, data, WhatToFetch::ALL)) {
            cache_if_requested(filename, data, source_types);
            return std::make_unique<MemoryIStream>(std::move(data));
        }
    }
    {
        auto failed_stream = std::make_unique<std::ifstream>();
        failed_stream->setstate(std::ios_base::failbit);
        return failed_stream;
    }
}

std::vector<std::byte> Mlib::read_file_bytes(const Utf8Path& filename, FileStorageLocationTypes source_types) {
    auto local_sources = source_types & FileStorageLocationTypes::LOCAL;
    if (any(local_sources)) {
        auto f = create_ifstream(filename, std::ios::binary, local_sources);
        if (!f->fail()) {
            try {
                return read_all_vector(*f, "file", IoVerbosity::SILENT);
            } catch (const std::runtime_error& e) {
                throw std::runtime_error(std::format("Could not read from file: \"{}\": {}", filename.string(), e.what()));
            }
        }
    }

    if (any(source_types & FileStorageLocationTypes::REMOTE)) {
        std::vector<std::byte> buffer;
        if (fetch_path_from_remote(filename, buffer, WhatToFetch::ALL)) {
            cache_if_requested(filename, buffer, source_types);
            return buffer;
        }
    }

    throw std::runtime_error(std::format("Could not open file for read: \"{}\"", filename.string()));
}

std::unique_ptr<std::ostream> Mlib::create_ofstream(
    const Utf8Path& filename,
    std::ios_base::openmode mode,
    FileStorageLocationTypes storage_type) 
{
    Utf8Path full_path = resolve_path(get_first_mount_point(storage_type).path, filename);
    return std::make_unique<std::ofstream>(full_path, mode);
}

static bool full_path_exists(const Utf8Path& resolved_path) {
    std::error_code ec;
    if (std::filesystem::exists(resolved_path, ec)) {
        return true;
    }
    if (ec && (ec != std::errc::no_such_file_or_directory)) {
        throw std::filesystem::filesystem_error("Failed to check path existence", resolved_path, ec);
    }
    return false;
}

bool Mlib::path_exists(const Utf8Path& filename, FileStorageLocationTypes source_types) {
    for (const auto& [type, base] : get_mount_points(source_types)) {
        if (full_path_exists(resolve_path(base, filename))) {
            return true;
        }
    }
    if (any(source_types & FileStorageLocationTypes::REMOTE)) {
        std::vector<std::byte> dummy;
        return fetch_path_from_remote(filename, dummy, WhatToFetch::HEAD);
    }
    return false;
}

void Mlib::remove_path(
    const Utf8Path& path,
    FileStorageLocationTypes storage_type)
{
    for (const auto& [type, base] : get_mount_points(storage_type)) {
        std::error_code ec;
        if (std::filesystem::remove(resolve_path(base, path), ec)) {
            return;
        }
        if (ec) {
            throw std::runtime_error(std::format("Could not delete path \"{}\". {}", path.string(), ec.message()));
        }
    }
    throw std::runtime_error(std::format("Could not delete path \"{}\" because it does not exist.", path.string()));
}

void Mlib::rename_path(
    const Utf8Path& from,
    const Utf8Path& to,
    FileStorageLocationTypes storage_type)
{
    for (const auto& [type, base] : get_mount_points(storage_type)) {
        std::error_code ec;
        std::filesystem::rename(resolve_path(base, from), resolve_path(base, to), ec);
        if (!ec) {
            return;
        }
        if (ec != std::errc::no_such_file_or_directory) {
            throw std::runtime_error(std::format(
                "Could not rename path \"{}\" to \"{}\". {}",
                from.string(),
                to.string(),
                ec.message()));
        }
    }
    throw std::runtime_error(std::format(
        "Could not rename path \"{}\" to \"{}\" because it does not exist.",
        from.string(),
        to.string()));
}

void Mlib::create_directories(
    const Utf8Path& dirname,
    FileStorageLocationTypes storage_type)
{
    std::error_code ec;
    std::filesystem::create_directories(get_first_mount_point(storage_type).path, ec);
    if (ec) {
        throw std::runtime_error("Could not create directories \"" + dirname.string() + "\". " + ec.message());
    }
}

static Utf8Path strip_base_prefix(const Utf8Path& entry_path, const Utf8Path& prefix) {
    // Lexical normalization (does not resolve symlinks, cleans '.' and '//')
    auto norm_entry = entry_path.lexically_normal();
    auto norm_prefix = prefix.lexically_normal();

    // Remove trailing slashes, except if prefix is the root dir
    if (!norm_prefix.has_filename() && norm_prefix.has_parent_path()) {
        norm_prefix = norm_prefix.parent_path();
    }

    // Determine relative path using path segments
    auto rel = norm_entry.lexically_relative(norm_prefix);

    // Check if entry_path is inside prefix.
    // - rel.empty(): Pathes have different roots (e.g. C:\ and D:\), or they were invalid
    // - *rel.begin() == "..": entry_path outside of prefix
    // - rel == ".": entry_path and prefix were identical
    if (rel.empty() || *rel.iterable().begin() == ".." || rel == ".") {
        throw std::runtime_error(std::format(
            "Path \"{}\" does not start with prefix \"{}\"", 
            entry_path.string(), 
            prefix.string()
        ));
    }

    return rel;
}

OverlayDirectoryEntry::OverlayDirectoryEntry(
    Utf8Path relative_path,
    std::filesystem::directory_entry raw_entry)
    : relative_path_{ std::move(relative_path) }
    , raw_entry_{ std::move(raw_entry) }
{}

const Mlib::Utf8Path& OverlayDirectoryEntry::path() const {
    return relative_path_;
}

OverlayDirectoryEntry::operator std::filesystem::path () const {
    return relative_path_;
}

bool OverlayDirectoryEntry::is_listable() const {
    std::error_code ec;
    bool is_directory = raw_entry_.is_directory(ec);
    if (ec) {
        throw std::runtime_error("Could not check if path \"" + raw_entry_.path().string() + "\" is a directory. " + ec.message());
    }
    return is_directory;
}

template <typename UnderlyingIterator>
Generator<OverlayDirectoryEntry> list_dir_impl(
    Utf8Path path,
    const std::function<bool(const OverlayDirectoryEntry& entry)>& filter,
    FileStorageLocationTypes source_types)
{
    std::unordered_set<std::string> seen;
    bool found_any = false;

    for (const auto& [type, base] : get_mount_points(source_types)) {
        auto full = resolve_path(base, path);
        if (!full_path_exists(full)) {
            continue;
        }
        found_any = true;
        std::error_code ec;
        UnderlyingIterator it(full, ec);
        if (ec) {
            throw std::filesystem::filesystem_error(
                "Failed to open directory iterator",
                full,
                ec);
        }
        for (; it != UnderlyingIterator{}; it.increment(ec)) {
            if (ec) {
                throw std::filesystem::filesystem_error(
                    "Failed while iterating directory",
                    full,
                    ec);
            }
            Utf8Path rel = strip_base_prefix(Utf8Path::from_path(it->path()), base);
            auto entry = OverlayDirectoryEntry{std::move(rel), *it};
            if (!filter(entry)) {
                continue;
            }
            if (seen.insert(entry.path()).second) {
                co_yield std::move(entry);
            } else if (!entry.is_listable()) {
                throw std::runtime_error(std::format("Found multiple files: \"{}\"", entry.path().string()));
            }
        }
        if (ec) {
            throw std::filesystem::filesystem_error(
                "Failed while advancing directory iterator",
                full,
                ec);
        }
    }
    if (!found_any) {
        throw std::filesystem::filesystem_error(
            "Directory not found in any search location",
            path,
            std::make_error_code(std::errc::no_such_file_or_directory));
    }
}

Generator<OverlayDirectoryEntry> Mlib::list_dir(
    Utf8Path path,
    const std::function<bool(const OverlayDirectoryEntry& entry)>& filter,
    FileStorageLocationTypes source_types)
{
    return list_dir_impl<std::filesystem::directory_iterator>(
        std::move(path), filter, source_types);
}

Generator<OverlayDirectoryEntry> Mlib::list_dir_recursive(
    Utf8Path path,
    const std::function<bool(const OverlayDirectoryEntry& entry)>& filter,
    FileStorageLocationTypes source_types)
{
    return list_dir_impl<std::filesystem::recursive_directory_iterator>(
        std::move(path), filter, source_types);
}

bool Mlib::is_listable(const OverlayDirectoryEntry& entry) {
    return entry.is_listable();
}

void Mlib::set_thread_name(const std::string& name) {
    set_thread_name_native(name);
}

#endif

#ifdef __EMSCRIPTEN__

void Mlib::init_file_storage() {
    backend_t opfs = wasmfs_create_opfs_backend();
    if (!opfs) {
        throw std::runtime_error("WasmFS OPFS backend creation failed");
    }

    if (wasmfs_create_directory("/persist", 0777, opfs) != 0) {
        throw std::runtime_error(
            std::string("Failed to create /persist directory: ") + std::strerror(errno)
        );
    }

    auto ensure_dir = [](const char* path) {
        if (mkdir(path, 0777) != 0 && errno != EEXIST) {
            throw std::runtime_error(
                std::string("mkdir failed for ") + path + ": " + std::strerror(errno)
            );
        }
    };

    auto ensure_symlink = [](const char* target, const char* linkpath) {
        if (symlink(target, linkpath) != 0 && errno != EEXIST) {
            throw std::runtime_error(
                std::string("symlink failed for ") + linkpath + ": " + std::strerror(errno)
            );
        }
    };

    ensure_dir("/persist/ext");
    ensure_dir("/persist/cache");

    ensure_symlink("/persist/ext", "/ext");
    ensure_symlink("/persist/cache", "/cache");
}

#else

void Mlib::init_file_storage() {}

#endif

void Mlib::verbose_abort(const std::string& message) {
    lerr() << "Aborting: " << message;
    std::abort();
}
