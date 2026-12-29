#include "Utf8_Path.hpp"
#include <Mlib/Strings/Encoding.hpp>
#include <Mlib/Strings/Str.hpp>
#include <ostream>
#include <stdexcept>

using namespace Mlib;

Utf8Path Utf8Path::from_path(std::filesystem::path p) {
    return {std::move(p), construct_path};
}

#ifndef WITHOUT_ICU
Utf8Path::Utf8Path(std::u8string s)
    : path_{std::move(s)}
{}
#endif

static void validate_ascii(std::string_view s) {
    for (char c : s) {
        if (!is_ascii(c)) {
            throw std::runtime_error(std::format("Detected non-ASCII characters in \"{}\"", s));
        }
    }
}

Utf8Path::Utf8Path(std::string s) {
    validate_ascii(s);
    path_ = std::move(s);
}

Utf8Path::Utf8Path(std::string_view s)
    : path_{s}
{
    validate_ascii(s);
}

Utf8Path::Utf8Path(const char* s)
    : Utf8Path(std::string_view{s})
{}

// Concatenation
Utf8Path& Utf8Path::operator /= (const Utf8Path& rhs) {
    path_ /= rhs.path_;
#if !defined(WITHOUT_ICU) || defined(_WIN32)
    u8path_.clear();
#endif
    return *this;
}

Utf8Path& Utf8Path::operator += (const Utf8Path& rhs) {
    path_ += rhs.path_;
#if !defined(WITHOUT_ICU) || defined(_WIN32)
    u8path_.clear();
#endif
    return *this;
}

Utf8Path Utf8Path::operator + (const Utf8Path& rhs) const {
    return from_path(path_.native() + rhs.path_.native());
}

Utf8Path Utf8Path::operator + (char8_t c) const {
    auto res = path_.native();
    res += static_cast<std::filesystem::path::value_type>(c);
    return from_path(std::move(res));
}

Utf8Path Utf8Path::operator / (const Utf8Path& rhs) const {
    return from_path(path_ / rhs.path_);
}

// Modifiers
Utf8Path& Utf8Path::replace_extension(const Utf8Path& replacement) {
    path_.replace_extension(replacement.path_);
#if !defined(WITHOUT_ICU) || defined(_WIN32)
    u8path_.clear();
#endif
    return *this;
}

Utf8Path& Utf8Path::make_preferred() {
    path_.make_preferred();
#if !defined(WITHOUT_ICU) || defined(_WIN32)
    u8path_.clear();
#endif
    return *this;
}

// Generation
Utf8Path Utf8Path::lexically_relative( const Utf8Path& base ) const {
    return from_path(path_.lexically_relative(base));
}

Utf8Path Utf8Path::lexically_normal() const {
    return from_path(path_.lexically_normal());
}

Utf8Path Utf8Path::absolute() const {
    return from_path(std::filesystem::absolute(path_));
}

// Decomposition
Utf8Path Utf8Path::relative_path() const {
    return from_path(path_.relative_path());
}

Utf8Path Utf8Path::parent_path() const {
    return from_path(path_.parent_path());
}

Utf8Path Utf8Path::filename() const {
    return from_path(path_.filename());
}

Utf8Path Utf8Path::stem() const {
    return from_path(path_.stem());
}

Utf8Path Utf8Path::extension() const {
    return from_path(path_.extension());
}

// Queries
bool Utf8Path::starts_with(const Utf8Path& prefix) const {
    return path_.native().starts_with(prefix.path_.native());
}

bool Utf8Path::starts_with(char8_t c) const {
    return path_.native().starts_with(static_cast<std::filesystem::path::value_type>(c));
}

bool Utf8Path::ends_with(const Utf8Path& suffix) const {
    return path_.native().ends_with(suffix.path_.native());
}

// Format observers
Utf8Path::operator const std::filesystem::path& () const {
    return path_;
}

#if defined(WITHOUT_ICU) && !defined(_WIN32)
Utf8Path::operator const std::string& () const {
    return path_.native();
}

const std::string& Utf8Path::string() const {
    return path_.native();
}

const Mlib::u8string& Utf8Path::u8string() const {
    return path_.native();
}
#else
Utf8Path::operator std::string () const {
    return this->string();
}

#ifdef WITHOUT_ICU
std::string Utf8Path::string() const {
    return u8string();
}
#else
std::string Utf8Path::string() const {
    return U8::str(u8string());
}
#endif

const Mlib::u8string& Utf8Path::u8string() const {
    if (u8path_.empty() && !path_.empty()) {
#ifdef WITHOUT_ICU
        u8path_ = path_.string();
#else
        u8path_ = path_.u8string();
#endif
    }
    return u8path_;
}
#endif

const char* Utf8Path::c_str() const {
    return U8::str(u8string().c_str());
}

Mlib::u8string_view Utf8Path::u8string_view() const {
    return u8string();
}

// Queries
bool Utf8Path::empty() const {
    return path_.empty();
}

bool Utf8Path::has_root_path() const {
    return path_.has_root_path();
}

bool Utf8Path::has_root_name() const {
    return path_.has_root_name();
}

bool Utf8Path::has_root_directory() const {
    return path_.has_root_directory();
}

bool Utf8Path::has_relative_path() const {
    return path_.has_relative_path();
}

bool Utf8Path::has_parent_path() const {
    return path_.has_parent_path();
}

bool Utf8Path::has_filename() const {
    return path_.has_filename();
}

bool Utf8Path::has_stem() const {
    return path_.has_stem();
}

bool Utf8Path::has_extension() const {
    return path_.has_extension();
}

bool Utf8Path::is_absolute() const {
    return path_.is_absolute();
}

bool Utf8Path::is_relative() const {
    return path_.is_relative();
}

std::strong_ordering Utf8Path::operator <=> (const Utf8Path& rhs) const {
    return path_ <=> rhs.path_;
}

bool Mlib::operator == (const Utf8Path& a, const Utf8Path& b) {
    return a.path_ == b.path_;
}

bool Mlib::operator != (const Utf8Path& a, const Utf8Path& b) {
    return a.path_ != b.path_;
}

Utf8Path::Utf8Path(std::filesystem::path p, ConstructPathType)
    : path_{std::move(p)}
{}

std::ostream& Mlib::operator << (std::ostream& ostr, const Utf8Path& p) {
    return ostr << p.path_;
}
