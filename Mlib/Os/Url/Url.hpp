#pragma once
#include <iomanip>
#include <ostream>
#include <sstream>
#include <string>
#include <string_view>

namespace Mlib {

class Url {
public:
    class Segments {
    public:
        explicit Segments(std::string& url);
        void push_back(std::string_view segment);
    private:
        std::string& url_;
        static std::string encode_segment(std::string_view s);
    };

    class Params {
    public:
        explicit Params(std::string& url);
        void push_back(std::string_view key, std::string_view value);

    private:
        std::string& url_;
        static std::string encode_param(std::string_view s);
    };

    Url();
    Url(std::string s);
    Url(std::string_view sv);
    Url(const char* s);

    Segments segments();
    Params params();

    const std::string& buffer() const noexcept;
    std::string_view encoded_url() const noexcept;
    
    const char* c_str() const noexcept;
    operator std::string_view() const noexcept;
    explicit operator std::string() const;

    friend std::ostream& operator<<(std::ostream& os, const Url& u);

private:
    std::string url_;
};

}
