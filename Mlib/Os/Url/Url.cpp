#include "Url.hpp"

using namespace Mlib;

Url::Segments::Segments(std::string& url) : url_(url) {}

void Url::Segments::push_back(std::string_view segment) {
    // Split URL into base (path) und query/fragment (? or #)
    size_t suffix_pos = url_.find_first_of("?#");
    std::string suffix;
    if (suffix_pos != std::string::npos) {
        suffix = url_.substr(suffix_pos);
        url_.erase(suffix_pos);
    }

    // Add trailing slash if necessary
    if (!url_.empty() && url_.back() != '/') {
        url_.push_back('/');
    }

    // URL-encode segment
    url_ += encode_segment(segment);

    // Append query parameters or fragments
    url_ += suffix;
}

std::string Url::Segments::encode_segment(std::string_view s) {
    std::ostringstream escaped;
    escaped.fill('0');
    escaped << std::hex << std::uppercase;

    for (char ch : s) {
        const auto c = static_cast<unsigned char>(ch);
        const bool is_alpha = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
        const bool is_digit = (c >= '0' && c <= '9');

        if (is_alpha || is_digit ||
            c == '-' || c == '_' || c == '.' || c == '~' ||
            c == '!' || c == '$' || c == '&' || c == '\'' ||
            c == '(' || c == ')' || c == '*' || c == '+' ||
            c == ',' || c == ';' || c == '=' || c == ':' || c == '@') {
            escaped << ch;
        } else {
            escaped << '%' << std::setw(2) << static_cast<unsigned int>(c);
        }
    }
    return escaped.str();
}

Url::Params::Params(std::string& url) : url_(url) {}

void Url::Params::push_back(std::string_view key, std::string_view value) {
    // Split fragment (#...), if it exists
    size_t frag_pos = url_.find('#');
    std::string fragment;
    std::string url;
    if (frag_pos != std::string::npos) {
        fragment = url_.substr(frag_pos);
        url = url_.substr(0, frag_pos);
    } else {
        url = url_;
    }

    // Append correct separator (? or &)
    size_t query_pos = url.find('?');
    if (query_pos == std::string::npos) {
        url.push_back('?');
    } else if (url.back() != '?' && url.back() != '&') {
        url.push_back('&');
    }

    // Append encoded key and value
    url += encode_param(key);
    url.push_back('=');
    url += encode_param(value);

    // Append fragment
    url_ = url + fragment;
}

std::string Url::Params::encode_param(std::string_view s) {
    std::ostringstream escaped;
    escaped.fill('0');
    escaped << std::hex << std::uppercase;

    for (char ch : s) {
        const auto c = static_cast<unsigned char>(ch);
        const bool is_alpha = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
        const bool is_digit = (c >= '0' && c <= '9');

        // Only leave reserved characters unencoded (RFC 3986).
        // Characters like '&', '=', '+' and ' ' are encoded.
        if (is_alpha || is_digit || c == '-' || c == '_' || c == '.' || c == '~') {
            escaped << ch;
        } else {
            escaped << '%' << std::setw(2) << static_cast<unsigned int>(c);
        }
    }
    return escaped.str();
}

Url::Params Url::params() {
    return Params(url_);
}

Url::Url() = default;
Url::Url(std::string s) : url_(std::move(s)) {}
Url::Url(std::string_view sv) : url_(sv) {}
Url::Url(const char* s) : url_(s) {}

Url::Segments Url::segments() {
    return Segments(url_);
}

const std::string& Url::buffer() const noexcept { return url_; }
std::string_view Url::encoded_url() const noexcept { return url_; }

const char* Url::c_str() const noexcept { return url_.c_str(); }
Url::operator std::string_view() const noexcept { return url_; }
Url::operator std::string() const { return url_; }

std::ostream& Mlib::operator<<(std::ostream& os, const Url& u) {
    return os << u.url_;
}
