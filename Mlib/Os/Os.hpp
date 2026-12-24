#pragma once
#include <Mlib/Iterator/Generator.hpp>
#include <Mlib/Os/File_Storage_Types.hpp>
#include <Mlib/Strings/Utf8_Path.hpp>
#include <cstdint>
#include <functional>
#include <istream>
#include <memory>
#include <sstream>
#include <vector>

#ifdef __ANDROID__
#include <Mlib/Os/Android/JNIHelper.h>
#endif

#undef ERROR

namespace Mlib {

enum class LogLevel {
    ALWAYS,
    ERROR,
    WARNING,
    INFO
};

enum class LogFlags {
    NONE = 0,
    SUPPRESS_DUPLICATES = (1 << 0),
    NO_APPEND_NEWLINE = (1 << 1)
};

inline bool any(LogFlags f) {
    return f != LogFlags::NONE;
}

inline LogFlags operator & (LogFlags a, LogFlags b) {
    return (LogFlags)((int)a & (int)b);
}

inline LogFlags operator | (LogFlags a, LogFlags b) {
    return (LogFlags)((int)a | (int)b);
}

inline LogFlags& operator |= (LogFlags& a, LogFlags b) {
    (int&)a |= (int)b;
    return a;
}

LogLevel log_level_from_string(const std::string& s);

void set_log_level(LogLevel log_level);

class LogBuf: public std::stringbuf {
    LogBuf(const LogBuf&) = delete;
    LogBuf& operator = (const LogBuf&) = delete;
public:
    explicit LogBuf(const std::function<void(const std::string&)>& write);
    virtual int sync() override;
private:
    const std::function<void(const std::string&)>& write_;
};

class LLog: public std::ostream {
    LLog(const LLog&) = delete;
    LLog& operator = (const LLog&) = delete;
public:
    LLog(
        LogFlags flags,
        std::function<void(const std::string&)> write);
    ~LLog() override;
    std::ostream& ref() const;
private:
    LogFlags flags_;
    std::function<void(const std::string&)> write_;
    LogBuf buf_;
};

LLog linfo(LogFlags flags = LogFlags::NONE);
LLog lwarn(LogFlags flags = LogFlags::NONE);
LLog lerr(LogFlags flags = LogFlags::NONE);
LLog lraw(LogFlags flags = LogFlags::NONE);
LLog lout(LogFlags flags = LogFlags::NONE);

void init_file_storage();

std::unique_ptr<std::istream> create_ifstream(
    const Utf8Path& filename,
    std::ios_base::openmode mode = std::ios_base::in,
    FileStorageSourceTypes source_types = FileStorageSourceTypes::LOCAL);

std::unique_ptr<std::ostream> create_ofstream(
    const Utf8Path& filename,
    std::ios_base::openmode mode = std::ios_base::out,
    FileStorageDestinationType storage_type = FileStorageDestinationType::EXTERNAL);

std::vector<std::byte> read_file_bytes(
    const Utf8Path& filename,
    FileStorageSourceTypes source_types = FileStorageSourceTypes::LOCAL);

bool path_exists(
    const Utf8Path& filename,
    FileStorageSourceTypes source_types = FileStorageSourceTypes::LOCAL);

void remove_path(
    const Utf8Path& path,
    FileStorageDestinationType storage_type = FileStorageDestinationType::EXTERNAL);

void rename_path(
    const Utf8Path& from,
    const Utf8Path& to,
    FileStorageDestinationType storage_type = FileStorageDestinationType::EXTERNAL);

void create_directories(
    const Utf8Path& dirname,
    FileStorageDestinationType storage_type = FileStorageDestinationType::EXTERNAL);

#ifdef __ANDROID__
ndk_helper::DirectoryIterator list_dir(
    const Utf8Path& path,
    FileStorageSourceTypes source_types = FileStorageSourceTypes::LOCAL);
bool is_listable(const ndk_helper::DirectoryEntry& entry);
#else
#ifdef __EMSCRIPTEN__
enum class FileStorageLocationType {
    RESOURCES = (int)FileStorageSourceTypes::RESOURCES,
    EXTERNAL = (int)FileStorageSourceTypes::EXTERNAL,
    CACHE = (int)FileStorageSourceTypes::CACHE,
};
#else
enum class FileStorageLocationType {
    EXTERNAL = (int)FileStorageSourceTypes::EXTERNAL,
};
#endif
inline FileStorageSourceTypes operator & (FileStorageSourceTypes a, FileStorageLocationType b) {
    return (FileStorageSourceTypes)((int)a & (int)b);
}
class OverlayDirectoryEntry {
public:
    OverlayDirectoryEntry(
        Utf8Path relative_path,
        std::filesystem::directory_entry raw_entry);
    const Mlib::Utf8Path& path() const;
    operator std::filesystem::path () const;
    bool is_listable() const;
private:
    Utf8Path relative_path_;
    std::filesystem::directory_entry raw_entry_;
};
Generator<OverlayDirectoryEntry> list_dir_recursive(
    Utf8Path path,
    FileStorageSourceTypes source_types = FileStorageSourceTypes::LOCAL);
Generator<OverlayDirectoryEntry> list_dir(
    Utf8Path path,
    FileStorageSourceTypes source_types = FileStorageSourceTypes::LOCAL);
bool is_listable(const OverlayDirectoryEntry& entry);
#endif

void set_thread_name(const std::string& name);

[[ noreturn ]] void verbose_abort(const std::string& message);

}
