#pragma once
#include <Mlib/Json/Json_View.hpp>
#include <Mlib/Misc/FPath.hpp>
#include <Mlib/Misc/FPath_Json.hpp>
#include <Mlib/Os/Path/Utf8_Path.hpp>
#include <functional>
#include <iosfwd>
#include <list>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace Mlib {

class FPath;
class AssetReferences;

enum class SubstitutionMode {
    DEFAULT,
    ARGUMENT_COMPATIBILITY
};

namespace Filter {
constexpr struct With {} with;
constexpr struct Without {} without;
}

class JsonMacroArguments: public JsonView {
public:
    JsonMacroArguments();
    JsonMacroArguments(const JsonMacroArguments& other);
    JsonMacroArguments(JsonMacroArguments&& other) noexcept;
    explicit JsonMacroArguments(nlohmann::json j);
    JsonMacroArguments(const nlohmann::json& j, Filter::With, const std::set<std::string>& with);
    JsonMacroArguments(const nlohmann::json& j, Filter::Without, const std::set<std::string>& without);
    ~JsonMacroArguments();
    void set(const std::string_view& key, nlohmann::json value);
    void set(const std::vector<std::string>& key, nlohmann::json value);
    void merge(const JsonView& other, std::string_view prefix="");
    void clear();
    void insert_json(const nlohmann::json& j);
    void insert_json(const nlohmann::json& j, Filter::With, const std::set<std::string>& with);
    void insert_json(const nlohmann::json& j, Filter::Without, const std::set<std::string>& without);
    void insert_json(std::string_view key, nlohmann::json j);
    void set_fpath(std::function<FPath(const FPath& f, FileStorageLocationTypes location_types)> fpath);
    void set_spath(std::function<Utf8Path(const Utf8Path& f)> spath);
    FPath fpath(const FPath& f, FileStorageLocationTypes location_types = FileStorageLocationTypes::RESOURCES) const;
    std::string spath(const Utf8Path& f) const;
    std::string get_multiline_string() const;
    std::string at_multiline_string(std::string_view name) const;
    std::string at_multiline_string(std::string_view name, std::string_view default_) const;
    Utf8Path path(
        std::string_view name,
        FileStorageLocationTypes location_types = FileStorageLocationTypes::RESOURCES) const;
    Utf8Path path(
        std::string_view name,
        const Utf8Path& deflt,
        FileStorageLocationTypes location_types = FileStorageLocationTypes::RESOURCES) const;
    FPath path_or_variable(
        std::string_view name,
        FileStorageLocationTypes location_types = FileStorageLocationTypes::RESOURCES) const;
    FPath try_path_or_variable(
        std::string_view name,
        FileStorageLocationTypes location_types = FileStorageLocationTypes::RESOURCES) const;
    std::vector<FPath> pathes_or_variables(
        std::string_view name,
        FileStorageLocationTypes location_types = FileStorageLocationTypes::RESOURCES) const;
    std::vector<FPath> try_pathes_or_variables(
        std::string_view name,
        FileStorageLocationTypes location_types = FileStorageLocationTypes::RESOURCES) const;
    template <class TOperation>
    auto pathes_or_variables(
        std::string_view name,
        const TOperation& op,
        FileStorageLocationTypes location_types = FileStorageLocationTypes::RESOURCES) const
    {
        auto el = at(name);
        if (el.type() != nlohmann::detail::value_t::array) {
            throw std::runtime_error("Not an array: \"" + std::string{ name } + '"');
        }
        return Mlib::get_vector<FPath>(el, [&](const FPath& s){return op(fpath_(s, location_types));});
    }
    template <class TOperation>
    auto try_pathes_or_variables(
        std::string_view name,
        const TOperation& op,
        FileStorageLocationTypes location_types = FileStorageLocationTypes::RESOURCES) const
    {
        if (!contains(name)) {
            return decltype(pathes_or_variables(name, op, location_types)){};
        }
        return pathes_or_variables(name, op, location_types);
    }
    std::string spath(std::string_view name) const;
    std::vector<JsonMacroArguments> children(std::string_view name) const;
    template <class TOperation>
    auto children(std::string_view name, const TOperation& op) const {
        auto el = at(name);
        if (el.type() != nlohmann::detail::value_t::array) {
            throw std::runtime_error("Not an array: \"" + std::string{ name } + '"');
        }
        try {
            return Mlib::get_vector<nlohmann::json>(el, [this, &op](const nlohmann::json& c){return op(as_child(c));});
        } catch (const std::runtime_error& e) {
            throw std::runtime_error("Could not interpret \"" + std::string{ name } + "\" as a child array: " + e.what());
        }
    }
    template <class TData, class TOperation>
    std::vector<TData> children(
        std::string_view name,
        const TOperation& op,
        std::vector<TData> deflt) const
    {
        if (!contains(name)) {
            return deflt;
        } else {
            return children(name, op);
        }
    }
    JsonMacroArguments child(std::string_view name) const;
    std::optional<JsonMacroArguments> try_get_child(std::string_view name) const;
    nlohmann::json subst_and_replace(
        const nlohmann::json& j,
        const nlohmann::json& globals,
        const AssetReferences& asset_references,
        SubstitutionMode mode) const;
    JsonMacroArguments as_child(const nlohmann::json& j) const;
    inline nlohmann::json&& move_json() {
        return std::move(json());
    }
    inline decltype(auto) items() const {
        return j_.items();
    }
private:
    template <JsonKey Key>
    void set_generic(const Key& key, nlohmann::json value);
    std::function<FPath(const FPath& f, FileStorageLocationTypes location_types)> fpath_;
    std::function<Utf8Path(const Utf8Path& f)> spath_;
};

}
