#pragma once
#include <Mlib/Array/Array_Forward.hpp>
#include <Mlib/Array/Fixed_Array.hpp>
#include <Mlib/Geometry/Interfaces/IDds_Resources.hpp>
#include <Mlib/Geometry/Material/Colormap_With_Modifiers.hpp>
#include <Mlib/Geometry/Material/Colormap_With_Modifiers_Hash.hpp>
#include <Mlib/Geometry/Material/Texture_Expression.hpp>
#include <Mlib/Geometry/Texture/Uv_Tile.hpp>
#include <Mlib/Hashing/Variable_And_Hash.hpp>
#include <Mlib/Images/Transform/Coefficient_Image_Cache.hpp>
#include <Mlib/Map/Threadsafe_Map.hpp>
#include <Mlib/Map/Threadsafe_String_With_Hash_Unordered_Map.hpp>
#include <Mlib/Map/Threadsafe_Unordered_Map.hpp>
#include <Mlib/Map/Verbose_Map.hpp>
#include <Mlib/Map/Verbose_Unordered_Map.hpp>
#include <Mlib/Memory/Deallocation_Token.hpp>
#include <Mlib/Misc/Activator_Function.hpp>
#include <Mlib/OpenGL/Resource_Managers/Font_Name_And_Height_Hash.hpp>
#include <Mlib/OpenGL/Resource_Managers/Texture_Role.hpp>
#include <Mlib/Os/Threads/Background_Loop.hpp>
#include <Mlib/Os/Threads/Get_Or_Lock.hpp>
#include <Mlib/Os/Threads/Recursive_Shared_Mutex.hpp>
#include <Mlib/Os/Threads/Safe_Atomic_Shared_Mutex.hpp>
#include <Mlib/Scene_Config/Scene_Precision.hpp>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#ifndef WITHOUT_GRAPHICS
#include <Mlib/OpenGL/Any_Gl.hpp>
#endif

#undef IGNORE

template <class TData>
class StbInfo;

namespace Mlib {

enum class ColorMode;
enum class FlipMode;
enum class InterpolationMode;
enum class TextureTarget;
enum class TextureWarnFlags;
class FPath;
class ITextureHandle;
class RenderingResources;
struct BlendMapTexture;
struct ColoredRenderProgram;
struct LoadedFont;
struct Material;
struct RenderProgramIdentifier;
struct TextureDescriptor;

enum class DeallocationRecovery {
    UNRECOVERABLE,
    RECOVERABLE
};

enum class DeallocationMode {
    FINAL,
    TEMPORARY
};

struct TextureHandleAndOwner {
    std::shared_ptr<ITextureHandle> handle;
    DeallocationRecovery deallocation_recovery;
};

struct ManualAtlasTileSource {
    int left;
    int bottom;
    int width;
    int height;
    ColormapWithModifiers name;
};

struct ManualAtlasTileTarget {
    int left;
    int bottom;
    size_t layer;
};

struct ManualAtlasTileDescriptor {
    ManualAtlasTileSource source;
    ManualAtlasTileTarget target;
};

struct AutoAtlasTileDescriptor {
    int left;
    int bottom;
    int width;
    int height;
    ColormapWithModifiers name;
};

std::ostream& operator << (std::ostream& ostr, const AutoAtlasTileDescriptor& aatd);

struct ManualTextureAtlasDescriptor {
    int width;
    int height;
    size_t nlayers;
    MipmapMode mipmap_mode;
    FixedArray<WrapMode, 2> wrap_modes;
    InterpolationMode magnifying_interpolation_mode;
    InterpolationMode depth_interpolation;
    unsigned int anisotropic_filtering_level;
    ColorMode color_mode;
    std::vector<ManualAtlasTileDescriptor> tiles;
};

struct AutoTextureAtlasDescriptor {
    int width;
    int height;
    int mip_level_count;
    std::vector<std::vector<AutoAtlasTileDescriptor>> tiles;
};

std::ostream& operator << (std::ostream& ostr, const AutoTextureAtlasDescriptor& atad);

struct CubemapDescriptor {
    std::vector<FPath> filenames;
};

enum class DeletionFailureMode {
    IGNORE,
    WARN,
    ABORT
};

enum class CallerType {
    PRELOAD,
    RENDER
};

struct TextureSize {
    int width;
    int height;
};

struct FlippedTextureData {
    std::vector<std::byte> data;
    FlipMode flip_mode;
};

#ifndef WITHOUT_GRAPHICS
struct InitializedTexture {
    GLuint handle;
    TextureTarget target;
    uint32_t layers;
};
#endif

class RenderingResources final: public IDdsResources {
    RenderingResources(const RenderingResources&) = delete;
    RenderingResources& operator = (const RenderingResources&) = delete;
public:
    #ifdef WITHOUT_GRAPHICS
    explicit RenderingResources(std::string name);
    #else
    RenderingResources(std::string name, unsigned int max_anisotropic_filtering_level);
    #endif
    ~RenderingResources();
    const ColormapWithModifiers& colormap(const ColormapWithModifiers& name) const;
    void preload(Material& material) const;
    #ifndef WITHOUT_GRAPHICS
    void preload(const TextureDescriptor& descriptor) const;
    void preload(const FPath& name) const;
    bool texture_is_loaded_and_try_preload(
        const ColormapWithModifiers& color,
        TextureRole role = TextureRole::COLOR) const;
    std::shared_ptr<ITextureHandle> get_texture(
        const VariableAndHash<std::string>& name,
        TextureRole role = TextureRole::COLOR,
        CallerType caller_type = CallerType::RENDER) const;
    std::shared_ptr<ITextureHandle> get_texture(
        const FPath& name,
        TextureRole role = TextureRole::COLOR,
        CallerType caller_type = CallerType::RENDER) const;
    std::shared_ptr<ITextureHandle> get_texture(
        const ColormapWithModifiers& name,
        TextureRole role = TextureRole::COLOR,
        CallerType caller_type = CallerType::RENDER) const;
    std::shared_ptr<ITextureHandle> get_texture_lazy(
        const ColormapWithModifiers& name,
        TextureRole role = TextureRole::COLOR) const;
    #endif
    bool contains_texture(const ColormapWithModifiers& name) const;
    TextureTarget texture_target(const ColormapWithModifiers& name, TextureRole role) const;
    FixedArray<int, 2> texture_size(const ColormapWithModifiers& name) const;
    void add_texture(
        const ColormapWithModifiers& name,
        std::shared_ptr<ITextureHandle> id,
        const TextureSize* texture_size = nullptr,
        DeallocationRecovery deallocation_recovery = DeallocationRecovery::UNRECOVERABLE);
    void set_texture(
        const ColormapWithModifiers& name,
        std::shared_ptr<ITextureHandle> id,
        const TextureSize* texture_size = nullptr,
        DeallocationRecovery deallocation_recovery = DeallocationRecovery::UNRECOVERABLE);
    void set_textures_lazy(std::function<void()> func);
    void add_texture_descriptor(VariableAndHash<std::string> name, TextureDescriptor descriptor);
    void add_colormap(VariableAndHash<std::string> name, ColormapWithModifiers colormap);
    bool contains_texture_descriptor(const VariableAndHash<std::string>& name) const;
    bool contains_colormap(const VariableAndHash<std::string>& name) const;
    const TextureDescriptor& get_texture_descriptor(const VariableAndHash<std::string>& name) const;
    const ColormapWithModifiers& get_colormap(const VariableAndHash<std::string>& name) const;
    const ColormapWithModifiers& get_colormap(const FPath& name) const;
    void resolve_alias(ColormapWithModifiers& colormap) const;
    void resolve_aliases(TextureDescriptor& descriptor) const;
    void add_manual_texture_atlas(VariableAndHash<std::string> name, const ManualTextureAtlasDescriptor& texture_atlas_descriptor);
    std::map<ColormapWithModifiers, ManualUvTile> generate_manual_texture_atlas(
        const VariableAndHash<std::string>& name,
        const std::vector<ColormapWithModifiers>& filenames);
    void add_auto_texture_atlas(
        const ColormapWithModifiers& name,
        const AutoTextureAtlasDescriptor& texture_atlas_descriptor);
    std::unordered_map<FPath, AutoUvTile> generate_auto_texture_atlas(
        AutoTextureAtlasDescriptor* atlas,
        const ColormapWithModifiers& name,
        const std::vector<ColormapWithModifiers>& filenames,
        int mip_level_count,
        int size = 4096);
    void add_cubemap(VariableAndHash<std::string> name, const std::vector<FPath>& filenames);

    std::string get_texture_filename(
        const ColormapWithModifiers& color,
        TextureRole role,
        const std::string& default_filename) const;

    BlendMapTexture get_blend_map_texture(const FPath& name) const;
    TextureExpression<BlendMapTexture> get_blend_map_textures(const TextureExpression<FPath>& names2) const;
    void set_blend_map_texture(const VariableAndHash<std::string>& name, const BlendMapTexture& bmt);

    void set_suppressed_warnings(FPath name, TextureWarnFlags warn_flags);
    TextureWarnFlags get_suppressed_warnings(const FPath& name) const;
    void add_alias(VariableAndHash<std::string> alias, FPath name);
    FPath get_alias(const VariableAndHash<std::string>& alias) const;
    bool contains_alias(const VariableAndHash<std::string>& alias) const;
    const FixedArray<ScenePos, 4, 4>& get_vp(const VariableAndHash<std::string>& name) const;
    void set_vp(const VariableAndHash<std::string>& name, const FixedArray<ScenePos, 4, 4>& vp);
    float get_offset(const VariableAndHash<std::string>& name) const;
    void set_offset(const VariableAndHash<std::string>& name, float value);
    float get_discreteness(const VariableAndHash<std::string>& name) const;
    void set_discreteness(const VariableAndHash<std::string>& name, float value);
    float get_scale(const VariableAndHash<std::string>& name) const;
    void set_scale(const VariableAndHash<std::string>& name, float value);

    void delete_vp(const VariableAndHash<std::string>& name, DeletionFailureMode deletion_failure_mode);
    void delete_texture(const ColormapWithModifiers& name, DeletionFailureMode deletion_failure_mode);

    GetOrLock<VerboseMap<RenderProgramIdentifier, std::unique_ptr<ColoredRenderProgram>>, SafeAtomicSharedMutex> render_programs();

    const std::string& name() const;
    void print(std::ostream& ostr, size_t indentation = 0) const;

    #ifndef WITHOUT_GRAPHICS
    std::vector<std::shared_ptr<StbInfo<uint8_t>>> get_texture_array_data(
        const ColormapWithModifiers& color,
        TextureRole role,
        FlipMode flip_mode) const;

    std::shared_ptr<StbInfo<uint8_t>> get_texture_data(
        const ColormapWithModifiers& color,
        TextureRole role,
        FlipMode flip_mode) const;
    #endif

    void add_charset(VariableAndHash<std::string> name, const std::u32string& charset);
    const std::unordered_map<char32_t, uint32_t>& get_charset(const VariableAndHash<std::string>& name) const;
    #ifndef WITHOUT_GRAPHICS
    const LoadedFont& get_font_texture(const FontNameAndHeight& font_descriptor) const;

    void save_to_file(const std::string& filename, const ColormapWithModifiers& color, TextureRole role) const;
    void save_array_to_file(const std::string& filename_prefix, const ColormapWithModifiers& color, TextureRole role) const;
    #endif

    virtual void add_texture(
        const ColormapWithModifiers& color,
        std::vector<std::byte>&& data,
        FlipMode flip_mode,
        TextureAlreadyExistsBehavior already_exists_behavior) override;

    void prune();

private:
    #ifndef WITHOUT_GRAPHICS
    GLuint get_cubemap_unsafe(const VariableAndHash<std::string>& name) const;
    InitializedTexture initialize_non_dds_texture(const ColormapWithModifiers& name, TextureRole role, float aniso) const;
    void preload(const ColormapWithModifiers& color, TextureRole role) const;
    #endif
    bool texture_is_loaded_unsafe(const ColormapWithModifiers& name) const;
    void deallocate(DeallocationMode deallocation_mode);
    std::shared_ptr<ITextureHandle> initialize_dds_texture(const ColormapWithModifiers& name, float aniso) const;
    template <class TContainer, class... TArgs>
    auto& add(TContainer& container, TArgs&&... args) const;
    #ifndef WITHOUT_GRAPHICS
    template <class TContainer, class... TArgs>
    auto& add_font(TContainer& container, TArgs&&... args) const;
    template <bool textract, class TContainer, class TKey>
    auto get_or_extract(TContainer& container, const TKey& key) const;
    #endif
    mutable SafeAtomicRecursiveSharedMutex mutex_;
    mutable SafeAtomicSharedMutex font_mutex_;
    mutable std::list<std::shared_ptr<ActivationState>> set_textures_lazy_;
    mutable ThreadsafeUnorderedMap<ColormapWithModifiers, std::shared_ptr<StbInfo<uint8_t>>> preloaded_processed_texture_data_;
    mutable ThreadsafeUnorderedMap<ColormapWithModifiers, std::vector<std::shared_ptr<StbInfo<uint8_t>>>> preloaded_processed_texture_array_data_;
    mutable ThreadsafeUnorderedMap<ColormapWithModifiers, FlippedTextureData> preloaded_raw_texture_data_;
    mutable ThreadsafeUnorderedMap<ColormapWithModifiers, FlippedTextureData> preloaded_texture_dds_data_;
    mutable VerboseUnorderedMap<ColormapWithModifiers, TextureTarget> texture_targets_;
    mutable ThreadsafeUnorderedMap<VariableAndHash<std::string>, TextureDescriptor> texture_descriptors_;
    mutable VerboseUnorderedMap<ColormapWithModifiers, TextureHandleAndOwner> textures_;
    mutable ThreadsafeStringWithHashUnorderedMap<TextureSize> texture_sizes_;
    mutable ThreadsafeStringWithHashUnorderedMap<ManualTextureAtlasDescriptor> manual_atlas_tile_descriptors_;
    mutable ThreadsafeUnorderedMap<ColormapWithModifiers, AutoTextureAtlasDescriptor> auto_atlas_tile_descriptors_;
    mutable ThreadsafeStringWithHashUnorderedMap<CubemapDescriptor> cubemap_descriptors_;
    mutable ThreadsafeStringWithHashUnorderedMap<ColormapWithModifiers> colormap_variable_descriptors_;
    mutable ThreadsafeStringWithHashUnorderedMap<ColormapWithModifiers> colormap_file_descriptors_;
    mutable ThreadsafeStringWithHashUnorderedMap<std::unordered_map<char32_t, uint32_t>> charsets_;
    #ifndef WITHOUT_GRAPHICS
    mutable VerboseUnorderedMap<FontNameAndHeight, LoadedFont> font_textures_;
    #endif
    ThreadsafeUnorderedMap<FPath, TextureWarnFlags> suppressed_warnings_;
    ThreadsafeStringWithHashUnorderedMap<FPath> aliases_;
    ThreadsafeStringWithHashUnorderedMap<FixedArray<ScenePos, 4, 4>> vps_;
    ThreadsafeStringWithHashUnorderedMap<float> offsets_;
    ThreadsafeStringWithHashUnorderedMap<float> discreteness_;
    ThreadsafeStringWithHashUnorderedMap<float> scales_;
    ThreadsafeStringWithHashUnorderedMap<BlendMapTexture> blend_map_textures_;
    #ifndef WITHOUT_GRAPHICS
    mutable VerboseMap<RenderProgramIdentifier, std::unique_ptr<ColoredRenderProgram>> render_programs_;
    mutable SafeAtomicSharedMutex render_programs_mutex_;
    #endif
    std::string name_;
    #ifndef WITHOUT_GRAPHICS
    unsigned int max_anisotropic_filtering_level_;
    mutable BackgroundLoop preloader_background_loop_;
    DeallocationToken deallocation_token_;
    #endif
    std::shared_ptr<int> lifetime_indicator_;
    mutable CoefficientImageCache coefficient_image_cache_;
};

std::ostream& operator << (std::ostream& ostr, const RenderingResources& r);

}
