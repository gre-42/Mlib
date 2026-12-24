#include "Os.hpp"
#include <Mlib/AGameHelper/Emscripten/AAnimation_Frame_Worker.hpp>
#include <Mlib/Memory/Destruction_Guard.hpp>
#include <Mlib/Memory/Float_To_Integral.hpp>
#include <Mlib/Os/Env.hpp>
#include <Mlib/Os/Io/Binary.hpp>
#include <Mlib/Os/Preload.hpp>
#include <Mlib/Os/Threads/Thread_Top.hpp>
#include <Mlib/Os/Url/Path_To_Url.hpp>
#include <Mlib/Os/Weakly_Canonical_Preserve_Symlinks.hpp>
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
#include <emscripten.h>
#include <emscripten/fetch.h>
#include <emscripten/wasmfs.h>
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
    FileStorageDestinationType storage_type)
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
    FileStorageSourceTypes source_types)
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
    FileStorageSourceTypes source_types)
{
    return AUi::ReadFile(filename, source_types);
}

std::unique_ptr<std::ostream> Mlib::create_ofstream(
    const Utf8Path& filename,
    std::ios_base::openmode mode,
    FileStorageDestinationType storage_type)
{
    auto fn = get_path_in_files_dir({filename}, storage_type);
    return std::make_unique<std::ofstream>(fn, mode);
}

bool Mlib::path_exists(const Utf8Path& filename, FileStorageSourceTypes source_types) {
    return AUi::PathExists(filename, source_types);
}

void Mlib::remove_path(
    const Utf8Path& path,
    FileStorageDestinationType storage_type)
 {
    std::error_code ec;
    if (!std::filesystem::remove(get_path_in_files_dir({path}, storage_type), ec)) {
        throw std::runtime_error("Could not delete path \"" + path.string() + "\". " + ec.message());
    }
}

void Mlib::rename_path(
    const Utf8Path& from,
    const Utf8Path& to,
    FileStorageDestinationType storage_type)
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
    FileStorageDestinationType storage_type)
{
    std::error_code ec;
    std::filesystem::create_directories(get_path_in_files_dir({dirname}, storage_type), ec);
    if (ec) {
        throw std::runtime_error("Could not create directories \"" + dirname.string() + "\". " + ec.message());
    }
}

ndk_helper::DirectoryIterator Mlib::list_dir(const Utf8Path& path) {
    return AUi::ListDir(path.c_str());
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

// Platform-specific pathes (CACHE preceeds RESOURCES)
#ifdef __EMSCRIPTEN__

static constexpr FileStorageLocationType LOCAL_SEARCH_ORDER[] = {
    FileStorageLocationType::CACHE,
    FileStorageLocationType::EXTERNAL,
    FileStorageLocationType::RESOURCES
};

Utf8Path get_base_path(FileStorageLocationType type) {
    switch (type) {
        case FileStorageLocationType::RESOURCES: return "/res";
        case FileStorageLocationType::EXTERNAL:  return "/ext";
        case FileStorageLocationType::CACHE:     return "/cache";
    }
    throw std::runtime_error("Unknown file location type");
}

#else

static constexpr FileStorageLocationType LOCAL_SEARCH_ORDER[] = {
    FileStorageLocationType::EXTERNAL
};

Utf8Path get_base_path(FileStorageLocationType type) {
    switch (type) {
        case FileStorageLocationType::EXTERNAL:  return "";
    }
    throw std::runtime_error("Unknown file location type");
}

#endif

// Path concatenation with '+' instead of std::filesystem::path::operator/
Utf8Path resolve_path(FileStorageLocationType type, const Utf8Path& filename) {
    auto base = get_base_path(type);

    if (base.empty()) {
        return filename;
    }
    if (!filename.empty() && filename.starts_with('/')) {
        return base + filename;
    }
    return base + '/' + filename;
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

// Emscripten: IDBFS debounced sync, SyncingOfstream & fetch API
#ifdef __EMSCRIPTEN__

EM_JS(void, js_schedule_idbfs_sync, (int delay), {
    if (!Module._idbfsSyncState) {
        Module._idbfsSyncState = {
            timerId: null,
            isSyncing: false,
            needsFollowUp: false
        };
    }

    const state = Module._idbfsSyncState;
    const performSync = function() {
        state.timerId = null;
        if (state.isSyncing) {
            state.needsFollowUp = true;
            return;
        }

        state.isSyncing = true;
        state.needsFollowUp = false;

        FS.syncfs(false, function(err) {
            state.isSyncing = false;
            if (err) {
                console.error('IDBFS write error:', err);
            }
            if (state.needsFollowUp) {
                performSync();
            }
        });
    };

    if (state.timerId !== null) {
        clearTimeout(state.timerId);
    }
    state.timerId = setTimeout(performSync, delay);
});

void schedule_idbfs_sync(int delay_ms = 500) {
    execute_in_main_thread([delay_ms]() {
        js_schedule_idbfs_sync(delay_ms);
    });
}

class SyncingFileBuf : public std::filebuf {
public:
    bool needs_flush() const { return dirty_; }

protected:
    int_type overflow(int_type c = traits_type::eof()) override {
        dirty_ = true;
        return std::filebuf::overflow(c);
    }

    std::streamsize xsputn(const char* s, std::streamsize n) override {
        dirty_ = true;
        return std::filebuf::xsputn(s, n);
    }

    int sync() override {
        int res = std::filebuf::sync();
        if (res == 0) {
            dirty_ = false;
        }
        return res;
    }

private:
    bool dirty_ = false;
};

class SyncingOfstream : public std::ostream {
public:
    SyncingOfstream(const Utf8Path& path, std::ios_base::openmode mode)
        : std::ostream(&buf_), path_(path) {
        if (!buf_.open((const std::filesystem::path&)path, mode)) {
            setstate(std::ios_base::failbit);
        }
    }

    ~SyncingOfstream() override {
        if (buf_.is_open()) {
            if (buf_.needs_flush()) {
                lwarn() << "SyncingOfstream closed without flush(): " << path_;
            }
            buf_.close();
            schedule_idbfs_sync(500);
        }
    }

    bool is_open() const { return buf_.is_open(); }

private:
    SyncingFileBuf buf_;
    Utf8Path path_;
};

bool fetch_from_remote(const Url& url, std::vector<std::byte>& out_data, bool head_only = false) {
    emscripten_fetch_attr_t attr;
    emscripten_fetch_attr_init(&attr);
    std::strcpy(attr.requestMethod, head_only ? "HEAD" : "GET");
    attr.attributes = EMSCRIPTEN_FETCH_LOAD_TO_MEMORY | EMSCRIPTEN_FETCH_SYNCHRONOUS;

    std::optional<FunctionGuard> fg;
    if (!head_only) {
        fg.emplace("Fetch from remote");
        attr.userData = &fg;
        attr.onprogress = [](emscripten_fetch_t* fetch) {
            auto* guard = static_cast<std::optional<FunctionGuard>*>(fetch->userData);
            if (guard && *guard) {
                if (fetch->totalBytes > 0) {
                    int percent = float_to_integral<int>(std::round((fetch->dataOffset * 100) / fetch->totalBytes));
                    (*guard)->update(std::format("Download [{}]: {}%", fetch->url, percent));
                } else {
                    (*guard)->update(std::format("Download [{}]: {} bytes", fetch->url, fetch->dataOffset));
                }
            }
        };
    }

    emscripten_fetch_t* fetch = emscripten_fetch(&attr, url.c_str());
    DestructionGuard dg{[fetch](){
        emscripten_fetch_close(fetch);
    }};
    if (fetch->status >= 200 && fetch->status < 300) {
        if (!head_only && fetch->data && fetch->numBytes > 0) {
            out_data.resize(fetch->numBytes);
            std::memcpy(out_data.data(), fetch->data, fetch->numBytes);
        }
        return true;
    } else if (head_only) {
        return false;
    }
    throw std::runtime_error(std::format("Fetch error (HTTP {}) at: \"{}\"", fetch->status, url.buffer()));
}

bool fetch_path_from_remote(const Utf8Path& path, std::vector<std::byte>& out_data, bool head_only = false) {
    return fetch_from_remote(
        path_to_url(get_appdata_directory(), Url{"public/fetch"}, path),
        out_data,
        head_only);
}

#else

// PC stubs for remote access. Not yet implemented, pathes need to be
// relative to some folder, or $__APPDATA__ must be replaced by something else.
bool fetch_path_from_remote(const Utf8Path& url, std::vector<std::byte>& out_data, bool head_only = false) {
    return false;
}

#endif // __EMSCRIPTEN__

// Save downloaded data in cache, if CACHE flag is set
void cache_if_requested(const Utf8Path& filename, const std::vector<std::byte>& data, FileStorageSourceTypes source_types) {
    if (any(source_types & FileStorageSourceTypes::CACHE)) {
        if (auto out = create_ofstream(filename, std::ios::binary, FileStorageDestinationType::CACHE)) {
            out->write(reinterpret_cast<const char*>(data.data()), integral_cast<std::streamsize>(data.size()));
            out->flush();
            if (out->fail()) {
                throw std::runtime_error(std::format("Could not write to \"{}\"", filename.string()));
            }
        }
    }
}

std::unique_ptr<std::istream> Mlib::create_ifstream(
    const Utf8Path& filename,
    std::ios_base::openmode mode,
    FileStorageSourceTypes source_types)
{
    switch (get_not_preloaded_behavior()) {
    case NotPreloadedBehavior::SILENT:
        // Do nothing
        break;
    case NotPreloadedBehavior::WARN:
        lwarn() << "Opening file \"" << filename.string() << '"';
        break;
    }
    for (auto type : LOCAL_SEARCH_ORDER) {
        if (any(source_types & type)) {
            Utf8Path full_path = resolve_path(type, filename);
            auto stream = std::make_unique<std::ifstream>(full_path, mode);
            if (stream->is_open()) {
                return stream;
            }
        }
    }
    if (any(source_types & FileStorageSourceTypes::REMOTE)) {
        std::vector<std::byte> data;
        if (fetch_path_from_remote(filename, data, false)) {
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

std::vector<std::byte> Mlib::read_file_bytes(const Utf8Path& filename, FileStorageSourceTypes source_types) {
    auto local_sources = source_types & FileStorageSourceTypes::LOCAL;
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

    if (any(source_types & FileStorageSourceTypes::REMOTE)) {
        std::vector<std::byte> buffer;
        if (fetch_path_from_remote(filename, buffer, false)) {
            cache_if_requested(filename, buffer, source_types);
            return buffer;
        }
    }

    throw std::runtime_error(std::format("Could not open file for read: \"{}\"", filename.string()));
}

std::unique_ptr<std::ostream> Mlib::create_ofstream(
    const Utf8Path& filename,
    std::ios_base::openmode mode,
    FileStorageDestinationType storage_type) 
{
    auto loc_type = (FileStorageLocationType)storage_type;
    Utf8Path full_path = resolve_path(loc_type, filename);

#ifdef __EMSCRIPTEN__
    // SyncingOfstream sets the fail but in the constructor, if buf_.open() fails
    return std::make_unique<SyncingOfstream>(full_path, mode);
#else
    return std::make_unique<std::ofstream>(full_path, mode);
#endif
}

static bool full_path_exists(const Utf8Path& resolved_path) {
    std::error_code ec;
    if (std::filesystem::exists(resolved_path, ec)) {
        return true;
    }
    if (ec && ec != std::errc::no_such_file_or_directory) {
        throw std::filesystem::filesystem_error("Failed to check path existence", resolved_path, ec);
    }
    return false;
}

static bool full_path_is_directory(const Utf8Path& resolved_path) {
    std::error_code ec;
    if (std::filesystem::is_directory(resolved_path, ec)) {
        return true;
    }
    if (ec &&
        ec != std::errc::no_such_file_or_directory &&
        ec != std::errc::not_a_directory)
    {
        throw std::filesystem::filesystem_error(
            "Failed to check if path is directory",
            resolved_path,
            ec);
    }
    return false;
}

bool Mlib::path_exists(const Utf8Path& filename, FileStorageSourceTypes source_types) {
    for (auto type : LOCAL_SEARCH_ORDER) {
        if (any(source_types & type)) {
            if (full_path_exists(resolve_path(type, filename))) {
                return true;
            }
        }
    }
    if (any(source_types & FileStorageSourceTypes::REMOTE)) {
        std::vector<std::byte> dummy;
        return fetch_path_from_remote(filename, dummy, true);
    }
    return false;
}

void Mlib::remove_path(
    const Utf8Path& path,
    FileStorageDestinationType storage_type)
{
    std::error_code ec;
    if (!std::filesystem::remove(path, ec)) {
        throw std::runtime_error("Could not delete path \"" + path.string() + "\". " + ec.message());
    }
}

void Mlib::rename_path(
    const Utf8Path& from,
    const Utf8Path& to,
    FileStorageDestinationType storage_type)
{
    std::error_code ec;
    std::filesystem::rename(from, to, ec);
    if (ec) {
        throw std::runtime_error("Could not rename path \"" + from.string() + "\" to " + to.string() + ". " + ec.message());
    }
}

void Mlib::create_directories(
    const Utf8Path& dirname,
    FileStorageDestinationType storage_type)
{
    std::error_code ec;
    std::filesystem::create_directories(dirname, ec);
    if (ec) {
        throw std::runtime_error("Could not create directories \"" + dirname.string() + "\". " + ec.message());
    }
}

static Utf8Path strip_base_prefix(const Utf8Path& entry_path, const Utf8Path& prefix) {
    if (prefix.empty() || (prefix == "/") || !prefix.starts_with("/")) {
        throw std::runtime_error(std::format("Base path cannot be the root directory or empty, and must start with '/': \"{}\"", prefix.string()));
    }
    if (!entry_path.starts_with(prefix)) {
        throw std::runtime_error(std::format("Path \"{}\" does not start with prefix \"{}\"", entry_path.string(), prefix.string()));
    }
    return { entry_path.string().substr(prefix.string().size()) };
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
    FileStorageSourceTypes source_types)
{
    std::unordered_set<std::string> seen;
    bool found_any = false;

    for (auto type : LOCAL_SEARCH_ORDER) {
        if (!any(source_types & type)) {
            continue;
        }
        auto base = get_base_path(type);
        auto full = resolve_path(type, path);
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
            Utf8Path rel = strip_base_prefix(it->path(), base);
            if (seen.insert(rel).second) {
                co_yield OverlayDirectoryEntry{std::move(rel), *it};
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
    FileStorageSourceTypes source_types)
{
    return list_dir_impl<std::filesystem::directory_iterator>(std::move(path), source_types);
}

Generator<OverlayDirectoryEntry> Mlib::list_dir_recursive(
    Utf8Path path,
    FileStorageSourceTypes source_types)
{
    return list_dir_impl<std::filesystem::recursive_directory_iterator>(std::move(path), source_types);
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
    if (!opfs || wasmfs_create_directory("/persist", 0777, opfs) != 0) {
        throw std::runtime_error("WasmFS OPFS initialization failed");
    }

    mkdir("/persist/ext", 0777);
    mkdir("/persist/cache", 0777);

    // Bestehende Pfade /ext und /cache beibehalten
    symlink("/persist/ext", "/ext");
    symlink("/persist/cache", "/cache");
}

#else

void Mlib::init_file_storage() {}

#endif

void Mlib::verbose_abort(const std::string& message) {
    lerr() << "Aborting: " << message;
    std::abort();
}
