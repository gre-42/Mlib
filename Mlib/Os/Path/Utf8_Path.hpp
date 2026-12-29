#pragma once
#include <Mlib/Strings/Encoding.hpp>
#include <filesystem>
#include <ranges>
#include <string>

namespace Mlib {

class Utf8Path {
    static const struct ConstructPathType {} construct_path;
    friend std::ostream& operator << (std::ostream& ostr, const Utf8Path& p);
    friend bool operator == (const Utf8Path& a, const Utf8Path& b);
    friend bool operator != (const Utf8Path& a, const Utf8Path& b);
    struct ConstructPathType {
        explicit ConstructPathType() = default; // Prevent accidential "{}" construction
    };
    inline static constexpr ConstructPathType construct_path{};
public:
    Utf8Path() = default;
    Utf8Path(const Utf8Path&) = default;
    Utf8Path& operator=(const Utf8Path&) = default;
    Utf8Path(Utf8Path&&) noexcept = default;
    Utf8Path& operator=(Utf8Path&&) noexcept = default;
    ~Utf8Path() = default;
    static Utf8Path from_path(std::filesystem::path p);
#ifndef WITHOUT_ICU
    Utf8Path(std::u8string s);
#endif
    Utf8Path(std::string s);
    Utf8Path(std::string_view s);
    Utf8Path(const char* s);
    // Concatenation
    Utf8Path& operator /= (const Utf8Path& rhs);
    Utf8Path& operator += (const Utf8Path& rhs);
    Utf8Path operator + (const Utf8Path& rhs) const;
    Utf8Path operator + (char8_t c) const;
    Utf8Path operator / (const Utf8Path& rhs) const;
    // Modifiers
    Utf8Path& replace_extension(const Utf8Path& replacement);
    // Generation
    Utf8Path lexically_relative( const Utf8Path& base ) const;
    Utf8Path lexically_normal() const;
    Utf8Path absolute() const;
    // Decomposition
    Utf8Path relative_path() const;
    Utf8Path parent_path() const;
    Utf8Path filename() const;
    Utf8Path stem() const;
    Utf8Path extension() const;
    bool starts_with(const Utf8Path& prefix) const;
    bool starts_with(char8_t c) const;
    bool ends_with(const Utf8Path& suffix) const;
    // Format observers
    operator const std::filesystem::path& () const;
#if defined(WITHOUT_ICU) && !defined(_WIN32)
    operator const std::string& () const;
    const std::string& string() const;
#else
    operator std::string () const;
    std::string string() const;
#endif
    const Mlib::u8string& u8string() const;
    // std::string generic_string() const; // deactivated, use "path_to_url" instead.
    Mlib::u8string_view u8string_view() const;
    const char* c_str() const;
    // Queries
    bool empty() const;
    bool has_root_path() const;
    bool has_root_name() const;
    bool has_root_directory() const;
    bool has_relative_path() const;
    bool has_parent_path() const;
    bool has_filename() const;
    bool has_stem() const;
    bool has_extension() const;
    bool is_absolute() const;
    bool is_relative() const;
    // Iterators
    auto iterable() const {
        return path_ | std::views::transform([](const std::filesystem::path& p) {
            return Utf8Path{p, construct_path};
        });
    }
    // Comparator
    std::strong_ordering operator <=> (const Utf8Path& rhs) const;
private:
    Utf8Path(std::filesystem::path p, ConstructPathType);
    std::filesystem::path path_;
#if !defined(WITHOUT_ICU) || defined(_WIN32)
    mutable Mlib::u8string u8path_;
#endif
};

std::ostream& operator << (std::ostream& ostr, const Utf8Path& p);
bool operator == (const Utf8Path& a, const Utf8Path& b);
bool operator != (const Utf8Path& a, const Utf8Path& b);

}
