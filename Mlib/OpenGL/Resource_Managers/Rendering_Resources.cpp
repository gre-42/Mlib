#include "Rendering_Resources.hpp"
#include <Mlib/Geography/Heightmaps/Heightmap_To_Normalmap.hpp>
#include <Mlib/Geometry/Material.hpp>
#include <Mlib/Geometry/Material/Blend_Map_Texture.hpp>
#include <Mlib/Geometry/Material/Texture_Descriptor.hpp>
#include <Mlib/Geometry/Material/Texture_Target.hpp>
#include <Mlib/Geometry/Texture/ITexture_Handle.hpp>
#include <Mlib/Geometry/Texture/Pack_Boxes.hpp>
#include <Mlib/Geometry/Texture/Uv_Tile.hpp>
#include <Mlib/Images/Compression/Assemble_Tiles.hpp>
#include <Mlib/Images/Compression/Brightness_Image_Files.hpp>
#include <Mlib/Images/Compression/Tile_Image_File.hpp>
#include <Mlib/Images/Extrapolate_Rgba_Colors.hpp>
#include <Mlib/Images/Filters/Gaussian_Filter.hpp>
#include <Mlib/Images/Image_Info.hpp>
#include <Mlib/Images/Match_Rgba_Histograms.hpp>
#include <Mlib/Images/Normalize.hpp>
#include <Mlib/Images/StbImage4.hpp>
#include <Mlib/Images/To_From_Multichannel.hpp>
#include <Mlib/Images/Transform/Coefficient_Image.hpp>
#include <Mlib/Images/Transform/Coefficient_Image_Cache.hpp>
#include <Mlib/Iterator/Enumerate.hpp>
#include <Mlib/Map/Unordered_Map.hpp>
#include <Mlib/Math/Is_Power_Of_Two.hpp>
#include <Mlib/Math/Log2.hpp>
#include <Mlib/Math/Math.hpp>
#include <Mlib/Memory/Destruction_Guard.hpp>
#include <Mlib/Memory/Integral_To_Float.hpp>
#include <Mlib/Misc/Log.hpp>
#include <Mlib/OpenGL/Resource_Managers/Texture_Warn_Flags.hpp>
#include <Mlib/Os/Env.hpp>
#include <Mlib/Os/Os.hpp>
#include <Mlib/Os/Path/Utf8_Path.hpp>
#include <Mlib/Os/Preload.hpp>
#include <Mlib/Os/Threads/Malloc_Map.hpp>
#include <Mlib/Os/Threads/Recursion_Guard.hpp>
#include <Mlib/Os/Threads/Thread_Local.hpp>
#include <Mlib/Resource_Context/Rendering_Context.hpp>
#include <Mlib/Scene_Graph/Render/Render_Deallocator.hpp>
#include <Mlib/Testing/Assert.hpp>
#include <iostream>
#include <memory>
#include <mutex>
#include <stb/stb_image_resize2.h>
#include <stb/stb_image_write.h>
#include <stb_cpp/stb_alpha_fac.hpp>
#include <stb_cpp/stb_array.hpp>
#include <stb_cpp/stb_blend.hpp>
#include <stb_cpp/stb_colorize.hpp>
#include <stb_cpp/stb_desaturate.hpp>
#include <stb_cpp/stb_generate_color_mask.hpp>
#include <stb_cpp/stb_image_atlas.hpp>
#include <stb_cpp/stb_image_load.hpp>
#include <stb_cpp/stb_invert.hpp>
#include <stb_cpp/stb_lighten.hpp>
#include <stb_cpp/stb_mipmaps.hpp>
#include <stb_cpp/stb_multiply_with_alpha.hpp>
#include <stb_cpp/stb_replace_color.hpp>
#include <stb_cpp/stb_rotate.hpp>
#include <stb_cpp/stb_saturate.hpp>
#include <stb_cpp/stb_set_alpha.hpp>
#include <stb_cpp/stb_transform.hpp>
#include <stb_cpp/stb_truetype_aligned.hpp>
#include <stb_cpp/stb_write.hpp>
#include <stdexcept>
#include <string>
#include <vector>

#ifndef WITHOUT_GRAPHICS
#include <Mlib/OpenGL/CHK.hpp>
#include <Mlib/OpenGL/Context_Query.hpp>
#include <Mlib/OpenGL/Deallocate/Render_Allocator.hpp>
#include <Mlib/OpenGL/Deallocate/Render_Garbage_Collector.hpp>
#include <Mlib/OpenGL/Gl_Extensions.hpp>
#include <Mlib/OpenGL/Instance_Handles/Bind_Texture_Guard.hpp>
#include <Mlib/OpenGL/Instance_Handles/Colored_Render_Program.hpp>
#include <Mlib/OpenGL/Instance_Handles/Frame_Buffer.hpp>
#include <Mlib/OpenGL/Instance_Handles/Render_Guards.hpp>
#include <Mlib/OpenGL/Instance_Handles/Texture.hpp>
#include <Mlib/OpenGL/Instance_Handles/Wrap_Mode.hpp>
#include <Mlib/OpenGL/Render_Logics/Clear_Mode.hpp>
#include <Mlib/OpenGL/Render_Logics/Fill_Pixel_Region_With_Texture_Logic.hpp>
#include <Mlib/OpenGL/Render_Logics/Fill_With_Texture_Logic.hpp>
#include <Mlib/OpenGL/Render_Logics/Resource_Update_Cycle.hpp>
#include <Mlib/OpenGL/Render_Texture_Atlas.hpp>
#include <Mlib/OpenGL/Render_To_Texture/Render_To_Texture_2D.hpp>
#include <Mlib/OpenGL/Render_To_Texture/Render_To_Texture_2D_Array.hpp>
#include <Mlib/OpenGL/Resource_Managers/Lazy_Texture.hpp>
#include <Mlib/OpenGL/Text/Loaded_Font.hpp>
#include <Mlib/OpenGL/Viewport_Guard.hpp>
#include <nv_dds/nv_dds.hpp>
#endif

using namespace Mlib;

#ifndef WITHOUT_GRAPHICS

struct TextureSizeAndMipmaps {
    std::shared_ptr<ITextureHandle> handle;
    GLsizei width;
    GLsizei height;
    GLsizei nchannels;
    GLsizei mip_level_count;
    FixedArray<float, 4> border_color;
    std::shared_ptr<ITextureHandle> flipped_vertically(float aniso) const;
};

// Android makes use of the "deallocation_token_" and probably keeps the
// processed data for performance reasons.
#ifdef __ANDROID__
static const bool EXTRACT_PROCESSED = false;
static const bool EXTRACT_RAW = false;
#else
static const bool EXTRACT_PROCESSED = true;
static const bool EXTRACT_RAW = false;
#endif

template <class TNode>
class ValueExtractor {
public:
    explicit ValueExtractor(TNode&& node)
        : node_{ std::move(node) }
    {}
    decltype(auto) operator * () {
        return node_.mapped();
    }
    decltype(auto) operator -> () {
        return &node_.mapped();
    }
    bool operator == (std::nullptr_t) const {
        return node_.empty();
    }
private:
    TNode node_;
};

static std::shared_ptr<StbInfo<uint8_t>> to_shared(StbInfo<uint8_t>&& i) {
    return std::make_shared<StbInfo<uint8_t>>(std::move(i));
}

#endif

template <class TContainer, class... TArgs>
auto& RenderingResources::add(TContainer& container, TArgs&&... args) const {
    assert_true(mutex_.is_owner());
    return container.add(std::forward<TArgs>(args)...);
}

#ifndef WITHOUT_GRAPHICS

template <class TContainer, class... TArgs>
auto& RenderingResources::add_font(TContainer& container, TArgs&&... args) const {
    // assert_true(font_mutex_.is_owner()); // No such method available in "SafeAtomicSharedMutex"
    return container.add(std::forward<TArgs>(args)...);
}

template <bool textract, class TContainer, class TKey>
auto RenderingResources::get_or_extract(TContainer& container, const TKey& key) const {
    assert_true(mutex_.is_owner());
    if constexpr (textract) {
        return ValueExtractor{ container.try_extract(key) };
    } else {
        return container.try_get(key);
    }
}

#endif

std::ostream& Mlib::operator << (std::ostream& ostr, const AutoAtlasTileDescriptor& aatd) {
    ostr <<
        "name: " << (const std::string&)aatd.name <<
        " position: (" << aatd.left << ", " << aatd.bottom <<
        ") size: (" << aatd.width << ", " << aatd.height << ')';
    return ostr;
}

std::ostream& Mlib::operator << (std::ostream& ostr, const AutoTextureAtlasDescriptor& atad) {
    ostr <<
        "width: " << atad.width <<
        " height: " << atad.height <<
        " mip_level_count: " << atad.mip_level_count;
    for (const auto& [layer, tiles] : enumerate(atad.tiles)) {
        ostr << "  layer: " << layer << '\n';
        for (const auto& tile : tiles) {
            ostr << "  " << tile << '\n';
        }
    }
    return ostr;
}

#ifndef WITHOUT_GRAPHICS

static StbInfo<uint8_t> stb_load_texture(
    const Utf8Path& filename,
    int nchannels,
    FlipMode flip_mode,
    TextureWarnFlags suppressed_warnings,
    CoefficientImageCache& coefficient_image_cache,
    const FPath& chrominance = FPath{})
{
    MALLOC_GUARD(malloc_guard, "stb_load_texture");
    StbInfo<uint8_t> result;
    if (filename.string().ends_with(".tiles.json")) {
        auto fa = load_fragment_assembly(filename);
        auto assembled = to_multichannel_2d(assemble_tiles(fa, &coefficient_image_cache));
        result = StbInfo<uint8_t>{
            integral_cast<int>(fa.size(0)),
            integral_cast<int>(fa.size(1)),
            integral_cast<int>(assembled.shape(0))};
        array_2_stb_image(round(assembled * 255.f).casted<uint8_t>(), result.data());
        if (!chrominance.empty()) {
            throw std::runtime_error("Tiles can not yet be combined with chrominance");
        }
    } else {
        if (chrominance.empty()) {
            result = stb_load8(filename, flip_mode, nullptr, IncorrectDatasizeBehavior::CONVERT);
        } else {
            result = reconstruct_from_luma_and_chrominance(filename, chrominance.local_path(), flip_mode);
        }
    }
    if (result.nrChannels < std::abs(nchannels)) {
        throw std::runtime_error('"' + filename.string() + "\" does not have at least " + std::to_string(nchannels) + " channels");
    }
    if (!any(suppressed_warnings & TextureWarnFlags::POWER_OF_TWO)) {
        if (!is_power_of_two(result.width) || !is_power_of_two(result.height)) {
            lwarn() << filename << " size: " << result.width << 'x' << result.height;
        }
    }
    if (!any(suppressed_warnings & TextureWarnFlags::TOO_MANY_CHANNELS)) {
        if ((nchannels > 0) && (result.nrChannels != nchannels)) {
            lwarn() << filename << " channels: " << result.nrChannels << ", expected: " << nchannels;
        }
    }
    return result;
}

static StbInfo<uint8_t> stb_load_and_transform_texture(
    const RenderingResources& rendering_resources,
    const ColormapWithModifiers& color,
    FlipMode flip_mode,
    TextureWarnFlags suppressed_warnings,
    CoefficientImageCache& coefficient_image_cache)
{
    static THREAD_LOCAL(RecursionCounter) recursion_counter = RecursionCounter{};
    RecursionGuard rg{recursion_counter};

    auto get_texture_data =
        [&rendering_resources, &coefficient_image_cache, flip_mode, suppressed_warnings]
        (const FPath& fpath, int nchannels)
    {
        if (fpath.type() == PathType::VARIABLE) {
            auto si1 = rendering_resources.get_texture_data(
                rendering_resources.get_colormap(fpath),
                TextureRole::COLOR,
                flip_mode);
            if (si1->nrChannels != nchannels) {
                throw std::runtime_error("Texture does not have " + std::to_string(nchannels) + " channels: \"" + fpath.string() + '"');
            }
            return si1;
        } else {
            return std::make_shared<StbInfo<uint8_t>>(stb_load_texture(
                fpath.local_path(), nchannels, flip_mode, suppressed_warnings, coefficient_image_cache));
        }
    };

    std::string touch_file = color.filename.local_path().string() + ".xpltd";
    auto source_color_mode = color.color_mode;
    // Color-selector
    bool has_color_selector =
        (color.selected_color_near != 0.f) ||
        (color.selected_color_far != INFINITY);
    if (has_color_selector) {
        if (color.color_mode != ColorMode::GRAYSCALE) {
            throw std::runtime_error("Color-selector requires grayscale");
        }
        source_color_mode = ColorMode::RGB;
    }
    // Height-to-normals
    if (color.height_to_normals) {
        if (color.color_mode != ColorMode::RGB) {
            throw std::runtime_error("height_to_normals requires RGB");
        }
        source_color_mode = ColorMode::GRAYSCALE;
    }
    // Saturate
    if (color.saturate) {
        if (color.color_mode != ColorMode::RGB) {
            throw std::runtime_error("saturate requires RGB");
        }
        source_color_mode = ColorMode::GRAYSCALE;
    }
    // Multiply with alpha
    if (color.multiply_with_alpha) {
        if (color.color_mode != ColorMode::RGB) {
            throw std::runtime_error("multiply_with_alpha requires RGB");
        }
        source_color_mode = ColorMode::RGBA;
    }
    // "Color-selector" vs. "height-to-normals"
    if ((int)has_color_selector + (int)color.height_to_normals + (int)color.saturate > 1) {
        throw std::runtime_error("Only one out of \"color_selector\", \"height_to_normals\" and \"saturate\" may be specified");
    }
    if (any(source_color_mode & ColorMode::RGBA) &&
        color.alpha.empty() &&
        getenv_default_bool("EXTRAPOLATE_COLORS", false) &&
        !path_exists(touch_file))
    {
        linfo() << "Extrapolating RGBA image \"" << color << '"';
        auto img = StbImage4::load_from_file(color.filename.local_path());
        float sigma = 3.f;
        size_t niterations = 1 + (size_t)((float)std::max(img.shape(0), img.shape(1)) / (sigma * 4));
        extrapolate_rgba_colors(
            img,
            sigma,
            niterations).save_to_file(color.filename.local_path());
        auto ofstr = create_ofstream(touch_file, std::ios::binary);
        if (ofstr->fail()) {
            throw std::runtime_error("Could not create file \"" + touch_file + '"');
        }
    }
    StbInfo<uint8_t> si0;
    if (!color.alpha.empty()) {
        if (!any(source_color_mode & ColorMode::RGBA)) {
            throw std::runtime_error("Color mode not RGBA despite alpha texture: \"" + color.filename.string() + '"');
        }
        si0 = stb_load_texture(
            color.filename.local_path(), (int)max(ColorMode::RGB), flip_mode, suppressed_warnings, coefficient_image_cache, color.chrominance);
        if (si0.nrChannels != 3) {
            throw std::runtime_error("#channels not 3: \"" + color.filename.string() + '"');
        }
        auto si_alpha = stb_load_texture(
            color.alpha.local_path(), (int)max(ColorMode::GRAYSCALE), flip_mode, suppressed_warnings, coefficient_image_cache);
        if (si_alpha.nrChannels != 1) {
            throw std::runtime_error("#channels not 1: \"" + color.alpha.string() + '"');
        }
        StbInfo<uint8_t> si0_rgb = std::move(si0);
        si0 = StbInfo<uint8_t>(si0_rgb.width, si0_rgb.height, 4);
        stb_set_alpha(
            si0_rgb.data(),
            si_alpha.data(),
            si0.data(),
            si0.width,
            si0.height,
            si_alpha.width,
            si_alpha.height);
    } else {
        si0 = stb_load_texture(
            color.filename.local_path(), (int)max(source_color_mode), flip_mode, suppressed_warnings, coefficient_image_cache, color.chrominance);
    }
    if (color.saturate) {
        if (si0.nrChannels != 1) {
            throw std::runtime_error("Saturate requires grayscale input");
        }
        if (color.color_mode != ColorMode::RGB) {
            throw std::runtime_error("Saturate requires RGB output");
        }
        auto si1 = StbInfo<uint8_t>(si0.width, si0.height, 3);
        stb_saturate(
            si0.data(),
            si1.data(),
            si0.width,
            si0.height,
            si1.nrChannels);
        si0 = std::move(si1);
    }
    if (!color.average.empty()) {
        auto si1 = stb_load_texture(
            color.average.local_path(), (int)max(source_color_mode), flip_mode, suppressed_warnings, coefficient_image_cache);
        stb_average(
            si0.data(),
            si1.data(),
            si0.data(),
            si0.width,
            si0.height,
            si1.width,
            si1.height,
            si0.nrChannels,
            si1.nrChannels,
            si0.nrChannels);
    }
    if (!color.histogram.empty()) {
        Array<unsigned char> image = stb_image_2_array(si0);
        Array<unsigned char> ref = stb_image_2_array(stb_load_texture(
            color.histogram.local_path(), -3, FlipMode::NONE, suppressed_warnings, coefficient_image_cache));
        Array<unsigned char> m = match_rgba_histograms(image, ref).matched;
        assert_true(m.shape(0) == (size_t)si0.nrChannels);
        assert_true(m.shape(1) == (size_t)si0.height);
        assert_true(m.shape(2) == (size_t)si0.width);
        array_2_stb_image(m, si0.data());
    }
    if (!color.mean_color.all_equal(-1.f)) {
        if (!stb_colorize(
            si0.data(),
            si0.width,
            si0.height,
            si0.nrChannels,
            (color.mean_color * 255.f).casted<unsigned char>().flat_begin()))
        {
            lwarn() << "alpha = 0: " << color << std::endl;
        }
    }
    if (!color.lighten.all_equal(0.f)) {
        const FixedArray<float, 3>& lighten = color.lighten;
        if (any(lighten > 1.f) ||
            any(lighten < -1.f) ||
            !all(Mlib::isfinite(lighten)))
        {
            throw std::runtime_error("Lighten value out of bounds");
        }
        stb_lighten(
            si0.data(),
            si0.width,
            si0.height,
            si0.nrChannels,
            (color.lighten * 255.f).casted<short>().flat_begin());
    }
    if (!color.lighten_left.all_equal(0.f) ||
        !color.lighten_right.all_equal(0.f))
    {
        const FixedArray<float, 3>& lighten_left = color.lighten_left;
        const FixedArray<float, 3>& lighten_right = color.lighten_right;
        if (!all(Mlib::isfinite(lighten_left)) ||
            any(lighten_left > 1.f) ||
            any(lighten_left < -1.f))
        {
            throw std::runtime_error("Lighten top value out of bounds");
        }
        if (!all(Mlib::isfinite(lighten_right)) ||
            any(lighten_right > 1.f) ||
            any(lighten_right < -1.f))
        {
            throw std::runtime_error("Lighten bottom value out of bounds");
        }
        stb_lighten_horizontal_gradient(
            si0.data(),
            si0.width,
            si0.height,
            si0.nrChannels,
            (color.lighten_left * 255.f).casted<short>().flat_begin(),
            (color.lighten_right * 255.f).casted<short>().flat_begin());
    }
    if (!color.lighten_top.all_equal(0.f) ||
        !color.lighten_bottom.all_equal(0.f))
    {
        const FixedArray<float, 3>& lighten_top = color.lighten_top;
        const FixedArray<float, 3>& lighten_bottom = color.lighten_bottom;
        if (!all(Mlib::isfinite(lighten_top)) ||
            any(lighten_top > 1.f) ||
            any(lighten_top < -1.f))
        {
            throw std::runtime_error("Lighten top value out of bounds");
        }
        if (!all(Mlib::isfinite(lighten_bottom)) ||
            any(lighten_bottom > 1.f) ||
            any(lighten_bottom < -1.f))
        {
            throw std::runtime_error("Lighten bottom value out of bounds");
        }
        stb_lighten_vertical_gradient(
            si0.data(),
            si0.width,
            si0.height,
            si0.nrChannels,
            (color.lighten_top * 255.f).casted<short>().flat_begin(),
            (color.lighten_bottom * 255.f).casted<short>().flat_begin());
    }
    if (!color.alpha_blend.empty()) {
        std::shared_ptr<StbInfo<uint8_t>> si1 = get_texture_data(color.alpha_blend, 4);
        stb_alpha_blend(
            si0.data(),
            si1->data(),
            si0.data(),
            si0.width,
            si0.height,
            si1->width,
            si1->height,
            si0.nrChannels,
            si1->nrChannels,
            si0.nrChannels);
    }
    if ((color.alpha_fac != 1.f) || (color.alpha_exponent != 1.f)) {
        stb_alpha_fac(
            si0.data(),
            si0.width,
            si0.height,
            si0.nrChannels,
            color.alpha_fac,
            color.alpha_exponent);
    }
    if (!color.color_to_replace.all_equal(-1.f)) {
        stb_replace_color(
            si0.data(),
            si0.width,
            si0.height,
            si0.nrChannels,
            (color.color_to_replace * 255.f).casted<uint8_t>().flat_begin(),
            (color.replacement_color * 255.f).casted<uint8_t>().flat_begin(),
            (uint8_t)(std::round(color.replacement_tolerance * 255.f)));
    }
    if (has_color_selector)
    {
        if (si0.nrChannels != 3) {
            throw std::runtime_error("Only 3 channels are supported for selected_color");;
        }
        if (color.color_mode != ColorMode::GRAYSCALE) {
            throw std::runtime_error("Color-selector requires grayscale");
        }
        const FixedArray<float, 3>& selected_color = color.selected_color;
        if (any(selected_color < 0.f) || any(selected_color > 1.f)) {
            throw std::runtime_error("selected_color out of bounds");
        }
        if (!std::isfinite(color.selected_color_near) ||
            (color.selected_color_near < 0.f) ||
            (color.selected_color_near > 1.f))
        {
            throw std::runtime_error("selected_color_near out of bounds");
        }
        if (!std::isfinite(color.selected_color_far) ||
            (color.selected_color_far < 0.f) ||
            (color.selected_color_far > 1.f))
        {
            throw std::runtime_error("selected_color_far out of bounds");
        }
        auto si1 = StbInfo<uint8_t>(si0.width, si0.height, 1);
        assert_isequal(si0.nrChannels, integral_cast<int>(CW::length(color.selected_color)));
        stb_generate_color_mask(
            si0.data(),
            si1.data(),
            si0.width,
            si0.height,
            si0.nrChannels,
            (color.selected_color * 255.f).casted<short>().flat_begin(),
            (unsigned short)std::round(color.selected_color_near * 255.f),
            (unsigned short)std::round(color.selected_color_far * 255.f));
        si0 = std::move(si1);
    }
    if (color.edge_sigma != 0.f) {
        auto imf = multichannel_gaussian_filter_NWE(
            stb_image_2_array(si0).casted<float>() / 255.f,
            color.edge_sigma,
            (float)NAN,                 // boundary
            4.f,                        // truncate
            FilterExtension::PERIODIC);
        auto edges = 1.f - 2.f * abs(imf - 0.5f);
        array_2_stb_image((clipped(edges, 0.f, 1.f) * 255.f).casted<uint8_t>(), si0.data());
    }
    if ((color.times != 1.f) || (color.plus != 0.f)) {
        stb_transform(
            si0.data(),
            si0.width,
            si0.height,
            si0.nrChannels,
            color.times,
            color.plus,
            color.abs);
    }
    if (color.invert) {
        stb_invert(
            si0.data(),
            si0.width,
            si0.height,
            si0.nrChannels);
    }
    if (!color.multiply.empty()) {
        auto si1 = get_texture_data(
            color.multiply, (int)max(source_color_mode));
        stb_multiply_color(
            si0.data(),
            si1->data(),
            si0.data(),
            si0.width,
            si0.height,
            si1->width,
            si1->height,
            si0.nrChannels,
            si1->nrChannels,
            si0.nrChannels);
    }
    if (color.desaturate != 0.f) {
        stb_desaturate(
            si0.data(),
            si0.width,
            si0.height,
            si0.nrChannels,
            color.desaturate,
            color.desaturation_exponent);
    }
    if (color.height_to_normals) {
        if (si0.nrChannels != 1) {
            throw std::runtime_error("Height-to-normals requires grayscale input");
        }
        if (color.color_mode != ColorMode::RGB) {
            throw std::runtime_error("Height-to-normals requires RGB output");
        }
        // Number of intensity differences between neighboring pixels that will kind of
        // saturate the normal (kind of: the differences are compared to "1" during normal
        // computation, so the normals will not really saturate).
        const auto intensity_range = 10.f;
        auto heightmap = stb_image_2_array(si0)[0];
        si0 = StbInfo<uint8_t>(si0.width, si0.height, 3);
        auto nm_transposed = clipped(heightmap_to_normalmap(heightmap.casted<float>(), intensity_range) * 127.5f + 127.5f, 0.f, 255.f).casted<uint8_t>();
        auto nm = Array<uint8_t>{ nm_transposed.shape() };
        nm[0] = nm_transposed[1];
        nm[1] = nm_transposed[0];
        nm[2] = nm_transposed[2];
        array_2_stb_image(nm, si0.data());
    }
    if (color.rotate != 0) {
        si0 = stb_rotate(si0, color.rotate);
    }
    if (color.multiply_with_alpha) {
        si0 = stb_multiply_with_alpha(
            si0.data(),
            si0.width,
            si0.height,
            si0.nrChannels);
    }
    return si0;
}

static double mean_opacity(const StbInfo<uint8_t>& si) {
    if (si.nrChannels != 4) {
        throw std::runtime_error("warn_if_invisible received image that does not have 4 channels");
    }
    double opacity = 0.f;
    for (int r = 0; r < si.height; ++r) {
        for (int c = 0; c < si.width; ++c) {
            opacity += double(si.data()[(r * si.width + c) * si.nrChannels + 3]) / 255.;
        }
    }
    return opacity / double(si.width * si.height);
}

#endif

static void check_color_mode(
    const ColormapWithModifiers& color,
    TextureRole role)
{
    if ((role == TextureRole::COLOR) || (role == TextureRole::COLOR_FROM_DB)) {
        if (color.color_mode == ColorMode::UNDEFINED) {
            throw std::runtime_error("Colormode undefined in color texture \"" + color.filename.string() + '"');
        }
    } else if (role == TextureRole::SPECULAR) {
        if (!any(color.color_mode & ColorMode::RGB)) {
            throw std::runtime_error("Colormode not RGB in specularmap: \"" + color.filename.string() + '"');
        }
    } else if (role == TextureRole::NORMAL) {
        if (!any(color.color_mode & ColorMode::RGB)) {
            throw std::runtime_error("Colormode not RGB in normalmap: \"" + color.filename.string() + '"');
        }
    } else if (role == TextureRole::TRUSTED) {
        // Do nothing
    } else {
        throw std::runtime_error("Unknown texture role: " + std::to_string((int)role));
    }
}

// static void generate_rgba_mipmaps_inplace(const StbInfo& si) {
//     if (!is_power_of_two(si.width) || !is_power_of_two(si.height)) {
//         throw std::runtime_error("Image size is not a power of 2");
//     }
//     assert_true(si.nrChannels == 4);
//     CHK(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, int_log2(std::max(si.width, si.height))));
// 
//     int level = 0;
//     RgbaDownsampler rds{si.data(), si.width, si.height};
//     for (RgbaImage im = rds.next(); im.data != nullptr; im = rds.next()) {
//         glPixelStorei(GL_UNPACK_ALIGNMENT, 1);  // https://stackoverflow.com/a/49126350/2292832
//         CHK(glTexImage2D(GL_TEXTURE_2D, level++, GL_RGBA, im.width, im.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, im.data));
//     }
//     assert_true(level - 1 == int_log2(std::max(si.width, si.height)));
// }

void RenderingResources::print(std::ostream& ostr, size_t indentation) const {
    std::shared_lock lock{mutex_};
    std::string indent = std::string(indentation, ' ');
    ostr << indent << "Name: " << name_ << '\n';
    ostr << indent << "Texture descriptors\n";
    for (const auto& [n, _] : texture_descriptors_) {
        ostr << indent << "  " << *n << '\n';
    }
    ostr << indent << "Blend map textures\n";
    for (const auto& [n, _] : blend_map_textures_) {
        ostr << indent << "  " << *n << '\n';
    }
    ostr << indent << "Textures\n";
    for (const auto& [n, _] : textures_) {
        ostr << indent << "  " << n << '\n';
    }
    ostr << indent << "Aliases\n";
    for (const auto& [n, _] : aliases_) {
        ostr << indent << "  " << *n << '\n';
    }
    ostr << indent << "vps\n";
    for (const auto& [n, _] : vps_) {
        ostr << indent << "  " << *n << '\n';
    }
    ostr << indent << "Discreteness\n";
    for (const auto& [n, _] : discreteness_) {
        ostr << indent << "  " << *n << '\n';
    }
    ostr << indent << "DDS\n";
    for (const auto& [n, _] : preloaded_texture_dds_data_) {
        ostr << indent << "  " << n << '\n';
    }
}

RenderingResources::RenderingResources(
    std::string name
    #ifndef WITHOUT_GRAPHICS
    , unsigned int max_anisotropic_filtering_level
    #endif
)
    : preloaded_processed_texture_data_{
        "Preloaded processed texture data",
        [](const ColormapWithModifiers& e) { return e.filename.string(); } }
    , preloaded_processed_texture_array_data_{
        "Preloaded processed texture array data",
        [](const ColormapWithModifiers& e) { return e.filename.string(); } }
    , preloaded_raw_texture_data_{
        "Preloaded raw texture data",
        [](const ColormapWithModifiers& e) { return e.filename.string(); } }
    , preloaded_texture_dds_data_{
        "Preloaded texture DDS data",
        [](const ColormapWithModifiers& e) { return e.filename.string(); } }
    , texture_targets_{
        "Texture types",
        [](const ColormapWithModifiers& e) { return e.filename.string(); } }
    , texture_descriptors_{
        "Texture descriptor",
        [](const VariableAndHash<std::string>& e) { return *e; } }
    , textures_{ "Texture", [](const ColormapWithModifiers& e) { return e.filename.string(); } }
    , texture_sizes_{ "Texture size" }
    , manual_atlas_tile_descriptors_{ "Manual atlas tile descriptor" }
    , auto_atlas_tile_descriptors_{
        "Auto atlas tile descriptor",
        [](const ColormapWithModifiers& e) { return e.filename.string(); } }
    , cubemap_descriptors_{ "Cubemap descriptor" }
    , colormap_variable_descriptors_{ "Colormap variable descriptor" }
    , colormap_file_descriptors_{ "Colormap file descriptor" }
    , charsets_{ "Charset" }
    #ifndef WITHOUT_GRAPHICS
    , font_textures_{ "Font", [](const auto& e) { return e.ttf_filename; } }
    #endif
    , suppressed_warnings_{ "Suppressed warning", [](const auto& e) { return e.string(); } }
    , aliases_{ "Alias" }
    , vps_{ "VP" }
    , offsets_{ "Offset" }
    , discreteness_{ "Discreteness" }
    , scales_{ "Scale" }
    , blend_map_textures_{ "Blend-map texture" }
    #ifndef WITHOUT_GRAPHICS
    , render_programs_{ "Render program", [](const RenderProgramIdentifier& e) { return "<RPI>"; } }
    #endif
    , name_{ std::move(name) }
    #ifndef WITHOUT_GRAPHICS
    , max_anisotropic_filtering_level_{ max_anisotropic_filtering_level }
    , preloader_background_loop_{ "Preload_BG" }
    , deallocation_token_{ render_deallocator.insert([this]() {
        for (const auto& [d, _] : textures_) {
            append_render_allocator([this, w = std::weak_ptr{ lifetime_indicator_ }, d = d]() {
                if (auto s = w.lock()) {
                    preload(d, TextureRole::TRUSTED);
                }
            });
        }
        {
            std::shared_lock lock{ mutex_ };
            for (const auto& state : set_textures_lazy_) {
                state->notify_deactivated();
                append_render_allocator(state->generate_activator());
            }
        }
        deallocate(DeallocationMode::TEMPORARY);
    }) }
    #endif
    , lifetime_indicator_{ std::make_shared<int>(42) }
{}

RenderingResources::~RenderingResources() {
    deallocate(DeallocationMode::FINAL);
}

void RenderingResources::deallocate(DeallocationMode deallocation_mode) {
    std::scoped_lock lock{ mutex_ };
    #ifndef WITHOUT_GRAPHICS
    render_programs_.clear();
    #endif
    switch (deallocation_mode) {
    case DeallocationMode::FINAL:
        textures_.clear();
        break;
    case DeallocationMode::TEMPORARY:
        textures_.erase_if([](const auto& e){ return e.second.deallocation_recovery == DeallocationRecovery::UNRECOVERABLE; });
        break;
    }
    texture_targets_.clear();
    #ifndef WITHOUT_GRAPHICS
    font_textures_.clear();
    #endif
    texture_sizes_.clear();
}

#ifndef WITHOUT_GRAPHICS

void RenderingResources::preload(const TextureDescriptor& descriptor) const {
    // auto dit = texture_descriptors_.try_get(descriptor.color.filename.variable_and_hash());
    // const TextureDescriptor& desc = dit != nullptr
    //     ? *dit
    //     : descriptor;
    if (!descriptor.color.filename.empty()) {
        preload(descriptor.color, TextureRole::COLOR);
    }
    if (!descriptor.specular.filename.empty()) {
        preload(descriptor.specular, TextureRole::SPECULAR);
    }
    if (!descriptor.normal.filename.empty()) {
        preload(descriptor.normal, TextureRole::NORMAL);
        // auto ditn = texture_descriptors_.try_get(desc.normal.filename);
        // if (ditn != nullptr) {
        //     preload(ditn->color, TextureRole::NORMAL);
        // } else {
        //     preload(desc.normal, TextureRole::NORMAL);
        // }
    }
}

void RenderingResources::preload(const FPath& name) const {
    preload(get_colormap(name), TextureRole::TRUSTED);
}

#endif

void RenderingResources::preload(Material& material) const {
    for (auto& t : material.textures_color) {
        resolve_aliases(t.texture_descriptor);
        #ifndef WITHOUT_GRAPHICS
        preload(t.texture_descriptor);
        #endif
    }
    for (auto& t : material.textures_alpha) {
        resolve_aliases(t.texture_descriptor);
        #ifndef WITHOUT_GRAPHICS
        preload(t.texture_descriptor);
        #endif
    }
    #ifndef WITHOUT_GRAPHICS
    for (const auto& n : material.interior_textures.names) {
        preload(n);
    }
    #endif
}

#ifndef WITHOUT_GRAPHICS

void RenderingResources::preload(const ColormapWithModifiers& color, TextureRole role) const {
    LOG_FUNCTION("RenderingResources::preload, color=" + color);
    if (color.filename.empty()) {
        throw std::runtime_error("Attempt to preload empty texture");
    }
    {
        std::shared_lock lock{ mutex_ };
        if (textures_.contains(color)) {
            return;
        }
    }
    if (getenv_default_bool("PRINT_TEXTURE_FILENAMES", false)) {
        linfo() << this << " Preloading texture: " << color;
    }
    if (auto it = auto_atlas_tile_descriptors_.try_get(color); it != nullptr) {
        static THREAD_LOCAL(RecursionCounter) recursion_counter = RecursionCounter{};
        RecursionGuard rg{recursion_counter};
        for (const auto& level : it->tiles) {
            for (const auto& tile : level) {
                preload(tile.name, role);
            }
        }
    }
    if (ContextQuery::is_initialized()) {
        get_texture(color, role, CallerType::PRELOAD)->load_gpu();
    } else {
        std::scoped_lock lock{ mutex_ };
        if (textures_.contains(color)) {
            return;
        }
        check_color_mode(color, role);
        if (!preloaded_processed_texture_data_.contains(color) &&
            !preloaded_processed_texture_array_data_.contains(color) &&
            !preloaded_raw_texture_data_.contains(color) &&
            !preloaded_texture_dds_data_.contains(color) &&
            !auto_atlas_tile_descriptors_.contains(color))
        {
            if ((color.filename.type() == PathType::VARIABLE) &&
                manual_atlas_tile_descriptors_.contains(color.filename.variable_and_hash()))
            {
                auto data = get_texture_array_data(color, role, FlipMode::VERTICAL);
                add(preloaded_processed_texture_array_data_, color, std::move(data));
            } else if (color.filename.type() == PathType::LOCAL_PATH) {
                auto data = get_texture_data(color, role, FlipMode::VERTICAL);
                add(preloaded_processed_texture_data_, color, std::move(data));
            }
        }
        if ((color.filename.type() == PathType::VARIABLE) && aliases_.contains(color.filename.variable_and_hash())) {
            throw std::runtime_error("Please resolve the aliases of texture \"" + color.filename.string() + "\" before preloading");
        }
        append_render_allocator([this, color, role]() { get_texture(color, role, CallerType::PRELOAD)->load_gpu(); });
    }
}

std::shared_ptr<ITextureHandle> RenderingResources::get_texture_lazy(
    const ColormapWithModifiers& name,
    TextureRole role) const
{
    return std::make_shared<LazyTexture>(*this, name, role);
}

bool RenderingResources::texture_is_loaded_and_try_preload(
    const ColormapWithModifiers& color,
    TextureRole role) const
{
    if (texture_is_loaded_unsafe(color)) {
        return true;
    }
    if (!preloader_background_loop_.done()) {
        return false;
    }
    preloader_background_loop_.try_run([this, color, role](){
        preload(color, role);
    });
    return false;
}

bool RenderingResources::texture_is_loaded_unsafe(const ColormapWithModifiers& name) const {
    if (preloaded_texture_dds_data_.contains(name)) {
        return true;
    }
    if (preloaded_processed_texture_data_.contains(name)) {
        return true;
    }
    if (preloaded_processed_texture_array_data_.contains(name)) {
        return true;
    }
    if (preloaded_raw_texture_data_.contains(name)) {
        return true;
    }
    if (textures_.contains(name)) {
        return true;
    }
    // Not recursively checking texture atlas components, because preloading
    // is supposed to generate a non-lazy-loaded entry in the "textures_" map.
    // if (auto_atlas_tile_descriptors_.contains(name)) {
    //     throw std::runtime_error("Attempted lazy access to auto texture atlas");
    // }
    return false;
}
#endif

bool RenderingResources::contains_texture(const ColormapWithModifiers& name) const {
    std::shared_lock lock{ mutex_ };
    return textures_.contains(name) || auto_atlas_tile_descriptors_.contains(name);
}

TextureTarget RenderingResources::texture_target(
    const ColormapWithModifiers& name,
    TextureRole role) const
{
    if (role == TextureRole::COLOR_FROM_DB) {
        return texture_target(colormap(name), TextureRole::COLOR);
    }
    if (auto_atlas_tile_descriptors_.contains(name)) {
        return TextureTarget::TEXTURE_2D_ARRAY;
    }
    if (name.filename.type() == PathType::VARIABLE) {
        if (auto it = manual_atlas_tile_descriptors_.try_get(name.filename.variable_and_hash()); it != nullptr) {
            return it->nlayers == 1
                ? TextureTarget::TEXTURE_2D
                : (it->depth_interpolation == InterpolationMode::NEAREST) ||
                (it->mipmap_mode == MipmapMode::WITH_MIPMAPS_2D)
                    ? TextureTarget::TEXTURE_2D_ARRAY
                    : TextureTarget::TEXTURE_3D;
        }
    }
    if (auto it = preloaded_processed_texture_array_data_.try_get(name); it != nullptr) {
        return it->size() == 1 ? TextureTarget::TEXTURE_2D : TextureTarget::TEXTURE_2D_ARRAY;
    }
    if (auto it = preloaded_raw_texture_data_.try_get(name); it != nullptr) {
        return TextureTarget::TEXTURE_2D;
    }
    if (preloaded_processed_texture_data_.contains(name)) {
        return TextureTarget::TEXTURE_2D;
    }
    if ((name.filename.type() == PathType::VARIABLE) &&
        cubemap_descriptors_.contains(name.filename.variable_and_hash()))
    {
        return TextureTarget::TEXTURE_CUBE_MAP;
    }
    if (auto it = texture_targets_.try_get(name); it != nullptr) {
        return *it;
    }
    if ((name.filename.type() == PathType::LOCAL_PATH) &&
        path_exists(name.filename.local_path()))
    {
        return TextureTarget::TEXTURE_2D;
    }
    throw std::runtime_error("Could not find texture:\n" + (std::stringstream() << name).str());
}

const ColormapWithModifiers& RenderingResources::colormap(const ColormapWithModifiers& name) const
{
    if (name.filename.type() == PathType::VARIABLE) {
        if (aliases_.contains(name.filename.variable_and_hash())) {
            throw std::runtime_error("Please resolve the aliases of texture \"" + name.filename.string() + "\" before obtaining the colormap");
        }
        return texture_descriptors_.get(name.filename.variable_and_hash()).color;
    }
    return name;
}

std::string RenderingResources::get_texture_filename(
    const ColormapWithModifiers& color,
    TextureRole role,
    const std::string& default_filename) const
{
    std::shared_lock lock{mutex_};
    
    if (role == TextureRole::COLOR_FROM_DB) {
        return get_texture_filename(colormap(color), TextureRole::COLOR, default_filename);
    }

    check_color_mode(color, role);

    auto is_manual_texture_atlas =
        (color.filename.type() == PathType::VARIABLE) &&
        manual_atlas_tile_descriptors_.contains(color.filename.variable_and_hash());
    if (is_manual_texture_atlas ||
        (color.desaturate != 0.f) ||
        !color.histogram.empty() ||
        !color.average.empty() ||
        !color.multiply.empty() ||
        !color.mean_color.all_equal(-1.f) ||
        !color.lighten.all_equal(0.f))
    {
        #ifdef WITHOUT_GRAPHICS
        throw std::runtime_error("Texture data requires graphics support");
        #else
        std::vector<std::shared_ptr<StbInfo<uint8_t>>> sis;
        if (is_manual_texture_atlas) {
            sis = get_texture_array_data(color, role, FlipMode::VERTICAL);
        } else {
            sis.push_back(get_texture_data(color, role, FlipMode::VERTICAL));
        }
        if (sis.empty()) {
            throw std::runtime_error("Texture array \"" + color.filename.string() + "\" has no layers");
        }
        if (sis.size() != 1) {
            lwarn() << "Texture array \"" << color.filename.string() << "\" has more than one layer. Only saving the first one.";
        }
        const auto& si = *sis[0];
        if (!default_filename.ends_with(".png")) {
            throw std::runtime_error("Filename \"" + default_filename + "\" does not end with .png");
        }
        stb_write_png(
            default_filename,
            si.width,
            si.height,
            si.nrChannels,
            si.data());
        return default_filename;
        #endif
    } else {
        return color.filename.local_path();
    }
}

#ifndef WITHOUT_GRAPHICS

static GLenum nchannels2sized_internal_format(size_t nchannels) {
    switch (nchannels) {
        case 1:
            return GL_R8;
        case 3:
            return GL_RGB8;
        case 4:
            return GL_RGBA8;
        default:
            throw std::runtime_error("Unsupported number of channels: " + std::to_string(nchannels));
    };
}

static GLint nchannels2internal_format(size_t nchannels) {
    switch (nchannels) {
        case 1:
            return GL_R8;
        case 3:
            return GL_RGB8;
        case 4:
            return GL_RGBA8;
        default:
            throw std::runtime_error("Unsupported number of channels: " + std::to_string(nchannels));
    };
}

static GLenum nchannels2format(size_t nchannels) {
    switch (nchannels) {
        case 1:
            return GL_RED;
        case 3:
            return GL_RGB;
        case 4:
            return GL_RGBA;
        default:
            throw std::runtime_error("Unsupported number of channels: " + std::to_string(nchannels));
    };
}

std::shared_ptr<ITextureHandle> TextureSizeAndMipmaps::flipped_vertically(float aniso) const {
    FillWithTextureLogic logic{
        handle,
        CullFaceMode::CULL,
        ContinuousBlendMode::NONE,
        vertically_flipped_quad_vertices };
    auto mlc = (handle->mipmap_mode() == MipmapMode::NO_MIPMAPS)
        ? 0
        : (mip_level_count == 0)
            ? integral_cast<GLsizei>(int_log2(std::max(width, height)))
            : mip_level_count;
    GLuint texture = render_to_texture_2d(
        width,
        height,
        // https://stackoverflow.com/questions/9572414/how-many-mipmaps-does-a-texture-have-in-opengl
        mlc,
        aniso,
        nchannels2sized_internal_format(integral_cast<size_t>(nchannels)),
        [&logic](GLsizei width, GLsizei height)
        {
            ViewportGuard vg{
                0.f,
                0.f,
                integral_to_float<float>(width),
                integral_to_float<float>(height)};
            logic.render(ClearMode::COLOR);
        });
    return std::make_shared<Texture>(
        texture,
        handle->target(),
        nchannels2format(integral_cast<size_t>(nchannels)),
        mlc != 0,
        handle->magnifying_interpolation_mode(),
        wrap_mode_to_native(handle->wrap_modes(0)),
        wrap_mode_to_native(handle->wrap_modes(1)),
        border_color,
        1);     // layers
}

std::shared_ptr<ITextureHandle> RenderingResources::get_texture(
    const FPath& name,
    TextureRole role,
    CallerType caller_type) const
{
    return get_texture(get_colormap(name), role, caller_type);
}

std::shared_ptr<ITextureHandle> RenderingResources::get_texture(
    const VariableAndHash<std::string>& name,
    TextureRole role,
    CallerType caller_type) const
{
    if (role == TextureRole::COLOR_FROM_DB) {
        const auto& desc = get_texture_descriptor(name);
        return get_texture(desc.color, TextureRole::COLOR, caller_type);
    } else {
        const auto& desc = get_colormap(name);
        return get_texture(desc, role, caller_type);
    }
}

std::shared_ptr<ITextureHandle> RenderingResources::get_texture(
    const ColormapWithModifiers& color,
    TextureRole role,
    CallerType caller_type) const
{
    MALLOC_GUARD(malloc_guard, "get_texture");
    if (role == TextureRole::COLOR_FROM_DB) {
        return get_texture(colormap(color), TextureRole::COLOR, caller_type);
    }
    check_color_mode(color, role);
    LOG_FUNCTION("RenderingResources::get_texture " + color.filename);
    {
        std::shared_lock lock{ mutex_ };
        if (auto it = textures_.try_get(color); it != nullptr) {
            return it->handle;
        }
    }
    std::scoped_lock lock{ mutex_ };
    if (auto it = textures_.try_get(color); it != nullptr) {
        return it->handle;
    }
    if (get_not_preloaded_behavior() == NotPreloadedBehavior::WARN) {
        lwarn() << this << " Texture not preloaded: " << color;
    }
    static THREAD_LOCAL(RecursionCounter) recursion_counter = RecursionCounter{};
    RecursionGuard rg{recursion_counter};
    if (getenv_default_bool("PRINT_TEXTURE_FILENAMES", false)) {
        linfo() << this << " Loading texture: " << color;
        if (!color.average.empty()) {
            linfo() << this << " Loading texture: " << color.average;
        }
        if (!color.multiply.empty()) {
            linfo() << this << " Loading texture: " << color.multiply;
        }
    }

    float aniso = 0.0f;
    WARN(glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &aniso));
    aniso = std::min({ aniso, (float)color.anisotropic_filtering_level, (float)max_anisotropic_filtering_level_ });

    auto make_shared_texture = [&](GLuint handle, TextureTarget target, uint32_t layers) {
        return std::make_shared<Texture>(
            handle,
            target,
            color.color_mode,
            color.mipmap_mode,
            color.magnifying_interpolation_mode,
            color.wrap_modes,
            color.border_color,
            layers);
        };
    std::shared_ptr<ITextureHandle> texture;

    if (auto aptr = auto_atlas_tile_descriptors_.try_get(color); aptr != nullptr) {
        if (getenv_default_bool("PRINT_TEXTURE_FILENAMES", false)) {
            linfo() << this << " Extracting auto atlas tile descriptor: " << color;
        }
        if (caller_type != CallerType::PRELOAD) {
            throw std::runtime_error("Texture source is not preload for texture \"" + color.filename.string() + '"');
        }
        if (aptr->tiles.size() == 1) {
            texture = make_shared_texture(render_to_texture_2d(
                aptr->width,
                aptr->height,
                aptr->mip_level_count,
                aniso,
                nchannels2sized_internal_format(max(color.color_mode)),
                [this, &aptr](GLsizei width, GLsizei height)
                {
                    render_texture_atlas(
                        *const_cast<RenderingResources*>(this),
                        aptr->tiles.at(0),
                        integral_to_float<float>(width) / integral_to_float<float>(aptr->width),
                        integral_to_float<float>(height) / integral_to_float<float>(aptr->height));
                }),
                TextureTarget::TEXTURE_2D,
                1);
        } else {
            texture = make_shared_texture(render_to_texture_2d_array(
                aptr->width,
                aptr->height,
                integral_cast<GLsizei>(aptr->tiles.size()),
                aptr->mip_level_count,
                aniso,
                nchannels2sized_internal_format(max(color.color_mode)),
                [this, &aptr](GLsizei width, GLsizei height, GLsizei layer)
                {
                    render_texture_atlas(
                        *const_cast<RenderingResources*>(this),
                        aptr->tiles.at(integral_cast<size_t>(layer)),
                        integral_to_float<float>(width) / integral_to_float<float>(aptr->width),
                        integral_to_float<float>(height) / integral_to_float<float>(aptr->height));
                }),
                TextureTarget::TEXTURE_2D_ARRAY,
                integral_cast<uint32_t>(aptr->tiles.size()));
        }
    } else {
        if (getenv_default_bool("PRINT_TEXTURE_FILENAMES", false)) {
            linfo() << this << " Getting non-auto-atlas texture: " << color;
        }
        if (preloaded_texture_dds_data_.contains(color)) {
            texture = initialize_dds_texture(color, aniso);
        } else if (
            (color.filename.type() == PathType::VARIABLE) &&
            cubemap_descriptors_.contains(color.filename.variable_and_hash()))
        {
            texture = make_shared_texture(get_cubemap_unsafe(color.filename.variable_and_hash()), TextureTarget::TEXTURE_CUBE_MAP, 1);
        } else {
            auto t = initialize_non_dds_texture(color, role, aniso);
            texture = make_shared_texture(t.handle, t.target, t.layers);
            add(texture_targets_, color, t.target);
        }
    }

    if (getenv_default_bool("PRINT_TEXTURE_FILENAMES", false)) {
        linfo() << this << " Adding texture: " << color;
    }
    return add(textures_, color, std::move(texture)).handle;
}

GLuint RenderingResources::get_cubemap_unsafe(const VariableAndHash<std::string>& name) const {
    LOG_FUNCTION("RenderingResources::get_cubemap " + *name);
    const auto& cd = cubemap_descriptors_.get(name);
    if (cd.filenames.size() != 6) {
        throw std::runtime_error("Cubemap does not have 6 filenames");
    }
    GLuint textureID;
    CHK(glGenTextures(1, &textureID));
    CHK(glBindTexture(GL_TEXTURE_CUBE_MAP, textureID));

    for (const auto& [i, color] : enumerate(cd.filenames)) {
        auto desc = color.type() == PathType::VARIABLE
            ? texture_descriptors_.get(color.variable_and_hash()).color
            : ColormapWithModifiers{
                .filename = color,
                .color_mode = ColorMode::RGB}.compute_hash();

        auto info = get_texture_data(desc, TextureRole::COLOR, FlipMode::NONE);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);  // https://stackoverflow.com/a/49126350/2292832
        CHK(glTexImage2D(
            GL_TEXTURE_CUBE_MAP_POSITIVE_X + integral_cast<GLuint>(i),
            0,
            GL_RGB,
            info->width,
            info->height,
            0,
            GL_RGB,
            GL_UNSIGNED_BYTE,
            info->data()));
    }
    CHK(glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR));
    CHK(glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR));
    CHK(glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE));
    CHK(glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE));
    CHK(glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE));
    CHK(glGenerateMipmap(GL_TEXTURE_CUBE_MAP));

    return textureID;
}

void RenderingResources::add_texture(
    const ColormapWithModifiers& name,
    std::shared_ptr<ITextureHandle> id,
    const TextureSize* texture_size,
    DeallocationRecovery deallocation_recovery)
{
    LOG_FUNCTION("RenderingResources::add_texture " + name.filename.string());
    std::scoped_lock lock{ mutex_ };
    add(textures_, name, TextureHandleAndOwner{ .handle = id, .deallocation_recovery = deallocation_recovery });
    if (texture_size != nullptr) {
        add(texture_sizes_, name.filename.variable_and_hash(), *texture_size);
    }
}

void RenderingResources::set_texture(
    const ColormapWithModifiers& name,
    std::shared_ptr<ITextureHandle> id,
    const TextureSize* texture_size,
    DeallocationRecovery deallocation_recovery)
{
    LOG_FUNCTION("RenderingResources::set_texture " + *name.filename);
    std::scoped_lock lock{ mutex_ };
    if (auto v = textures_.try_get(name); v != nullptr) {
        v->handle = std::move(id);
    } else {
        add(textures_, name, TextureHandleAndOwner{ .handle = std::move(id), .deallocation_recovery = deallocation_recovery });
    }
    if (texture_size != nullptr) {
        texture_sizes_.insert_or_assign(name.filename.variable_and_hash(), *texture_size);
    }
}

void RenderingResources::set_textures_lazy(std::function<void()> func)
{
    auto state = std::make_shared<ActivationState>(std::move(func));
    {
        std::scoped_lock lock{ mutex_ };
        set_textures_lazy_.push_back(state);
    }
    append_render_allocator(state->generate_activator());
}
#endif

void RenderingResources::add_texture_descriptor(VariableAndHash<std::string> name, TextureDescriptor descriptor)
{
    LOG_FUNCTION("RenderingResources::add_texture_descriptor " + *name);
    if (descriptor.color.color_mode == ColorMode::UNDEFINED) {
        throw std::runtime_error("Colormode undefined color texture: \"" + descriptor.color.filename.string() + '"');
    }
    if (!descriptor.specular.filename.empty() && !any(descriptor.specular.color_mode & ColorMode::RGB)) {
        throw std::runtime_error("Colormode not RGB in specularmap: \"" + descriptor.specular.filename.string() + '"');
    }
    if (!descriptor.normal.filename.empty() && !any(descriptor.normal.color_mode & ColorMode::RGB)) {
        throw std::runtime_error("Colormode not RGB in normalmap: \"" + descriptor.normal.filename.string() + '"');
    }
    std::scoped_lock lock{ mutex_ };
    add(texture_descriptors_, std::move(name), std::move(descriptor));
}

void RenderingResources::add_colormap(VariableAndHash<std::string> name, ColormapWithModifiers descriptor)
{
    LOG_FUNCTION("RenderingResources::add_texture_descriptor " + *name);
    if (descriptor.color_mode == ColorMode::UNDEFINED) {
        throw std::runtime_error("Colormode undefined for texture: \"" + descriptor.filename.string() + '"');
    }
    std::scoped_lock lock{ mutex_ };
    if (getenv_default_bool("PRINT_TEXTURE_FILENAMES", false)) {
        linfo() << this << " Adding colormap variable descriptor: " << *name;
    }
    add(colormap_variable_descriptors_,
        std::move(name),
        std::move(descriptor));
}

bool RenderingResources::contains_texture_descriptor(const VariableAndHash<std::string>& name) const {
    LOG_FUNCTION("RenderingResources::contains_texture_descriptor " + *name);
    return texture_descriptors_.contains(name);
}

bool RenderingResources::contains_colormap(const VariableAndHash<std::string>& name) const {
    LOG_FUNCTION("RenderingResources::contains_colormap " + *name);
    return colormap_variable_descriptors_.contains(name);
}

const TextureDescriptor& RenderingResources::get_texture_descriptor(const VariableAndHash<std::string>& name) const {
    LOG_FUNCTION("RenderingResources::get_texture_descriptor " + *name);
    return texture_descriptors_.get(name);
}

const ColormapWithModifiers& RenderingResources::get_colormap(const VariableAndHash<std::string>& name) const {
    LOG_FUNCTION("RenderingResources::get_colormap " + *name);
    return colormap_variable_descriptors_.get(name);
}

const ColormapWithModifiers& RenderingResources::get_colormap(const FPath& name) const {
    if (name.type() == PathType::VARIABLE) {
        return get_colormap(name.variable_and_hash());
    }
    if (name.type() != PathType::LOCAL_PATH) {
        throw std::runtime_error("Unknown colormap name type: " + std::to_string((int)name.type()));
    }
    if (auto it = colormap_file_descriptors_.try_get(name.string_and_hash()); it != nullptr) {
        return *it;
    }
    std::scoped_lock lock{ mutex_ };
    if (auto it = colormap_file_descriptors_.try_get(name.string_and_hash()); it != nullptr) {
        return *it;
    }
    return colormap_file_descriptors_.add(name.string_and_hash(), ColormapWithModifiers{name});
}

void RenderingResources::resolve_alias(ColormapWithModifiers& colormap) const {
    auto changed = false;
    auto resolve = [this](FPath& filename){
        if ((filename.type() != PathType::VARIABLE) ||
            colormap_variable_descriptors_.contains(filename.variable_and_hash()))
        {
            return false;
        }
        auto f = filename;
        for (size_t i = 0; i < 10; ++i) {
            f = aliases_.get(f.variable_and_hash());
            if (f.type() != PathType::VARIABLE) {
                filename = std::move(f);
                return true;
            }
        }
        throw std::runtime_error("Could not resolve alias \"" + filename.string() + "\" after 10 iterations");
    };
    changed |= resolve(colormap.filename);
    changed |= resolve(colormap.chrominance);
    changed |= resolve(colormap.alpha);
    changed |= resolve(colormap.histogram);
    changed |= resolve(colormap.average);
    changed |= resolve(colormap.multiply);
    changed |= resolve(colormap.alpha_blend);
    if (changed) {
        colormap.hash.reset();
        colormap.compute_hash();
    }
}

void RenderingResources::resolve_aliases(TextureDescriptor& descriptor) const {
    resolve_alias(descriptor.color);
    resolve_alias(descriptor.normal);
    resolve_alias(descriptor.specular);
}

void RenderingResources::add_manual_texture_atlas(
    VariableAndHash<std::string> name,
    const ManualTextureAtlasDescriptor& texture_atlas_descriptor)
{
    LOG_FUNCTION("RenderingResources::add_manual_texture_atlas " + *name);
    std::scoped_lock lock{ mutex_ };
    if (getenv_default_bool("PRINT_TEXTURE_FILENAMES", false)) {
        linfo() << this << " Adding colormap variable descriptor: " << *name;
    }
    add(colormap_variable_descriptors_,
        name,
        ColormapWithModifiers{
            .filename = FPath::from_variable_and_hash(name),
            .color_mode = texture_atlas_descriptor.color_mode,
            .mipmap_mode = texture_atlas_descriptor.mipmap_mode,
            .magnifying_interpolation_mode = texture_atlas_descriptor.magnifying_interpolation_mode,
            .depth_interpolation = texture_atlas_descriptor.depth_interpolation,
            .anisotropic_filtering_level = texture_atlas_descriptor.anisotropic_filtering_level,
            .wrap_modes = make_orderable(texture_atlas_descriptor.wrap_modes)
        }.compute_hash());
    add(manual_atlas_tile_descriptors_, std::move(name), texture_atlas_descriptor);
}

void RenderingResources::add_auto_texture_atlas(
    const ColormapWithModifiers& name,
    const AutoTextureAtlasDescriptor& texture_atlas_descriptor)
{
    LOG_FUNCTION("RenderingResources::add_auto_texture_atlas " + *name);
    std::scoped_lock lock{ mutex_ };
    if (getenv_default_bool("PRINT_TEXTURE_FILENAMES", false)) {
        linfo() << this << " Adding auto texture atlas: " << name;
    }
    add(colormap_variable_descriptors_, name.filename.variable_and_hash(), name);
    add(auto_atlas_tile_descriptors_, name, texture_atlas_descriptor);
    // append_render_allocator([this, name]() { preload(name, TextureRole::COLOR); });
}

void RenderingResources::add_cubemap(VariableAndHash<std::string> name, const std::vector<FPath>& filenames) {
    LOG_FUNCTION("RenderingResources::add_cubemap " + *name);
    std::scoped_lock lock{ mutex_ };
    if (texture_descriptors_.contains(name)) {
        throw std::runtime_error("Texture descriptor with name \"" + *name + "\" already exists");
    }
    add(colormap_variable_descriptors_,
        name,
        ColormapWithModifiers{
            .filename = FPath::from_variable_and_hash(name),
            .color_mode = ColorMode::RGB,
            .mipmap_mode = MipmapMode::WITH_MIPMAPS,
            .magnifying_interpolation_mode = InterpolationMode::LINEAR
        }.compute_hash());
    add(cubemap_descriptors_, std::move(name), CubemapDescriptor{.filenames = filenames});
}

#ifndef WITHOUT_GRAPHICS

std::vector<std::shared_ptr<StbInfo<uint8_t>>> RenderingResources::get_texture_array_data(
    const ColormapWithModifiers& color,
    TextureRole role,
    FlipMode flip_mode) const
{
    if (role == TextureRole::COLOR_FROM_DB) {
        return get_texture_array_data(colormap(color), TextureRole::COLOR, flip_mode);
    }
    check_color_mode(color, role);
    if (color.filename.type() == PathType::VARIABLE) {
        if (auto it = manual_atlas_tile_descriptors_.try_get(color.filename.variable_and_hash()))
        {
            std::vector<std::shared_ptr<StbInfo<uint8_t>>> sis;
            sis.reserve(it->nlayers);
            for (size_t i = 0; i < it->nlayers; ++i) {
                sis.push_back(to_shared(StbInfo<uint8_t>(it->width, it->height, (int)max(it->color_mode))));
            }
            UnorderedMap<ColormapWithModifiers, std::shared_ptr<StbInfo<uint8_t>>> source_images;
            std::vector<AtlasTile> atlas_tiles;
            atlas_tiles.reserve(it->tiles.size());
            for (auto& [source, target] : it->tiles) {
                resolve_alias(source.name);
                const auto* si = source_images.try_get(source.name);
                if (si == nullptr) {
                    auto it = source_images.try_emplace(source.name, get_texture_data(source.name, TextureRole::COLOR_FROM_DB, flip_mode));
                    if (!it.second) {
                        verbose_abort("Could not cache \"" + source.name.filename.string() + '"');
                    }
                    si = &it.first->second;
                }
                atlas_tiles.push_back(AtlasTile{
                    .source = {
                        .left = source.left,
                        .bottom = source.bottom,
                        .width = source.width,
                        .height = source.height,
                        .image = **si
                    },
                    .target = {
                        .left = target.left,
                        .bottom = target.bottom,
                        .layer = target.layer
                    } });
            }
            build_image_atlas(sis, atlas_tiles);
            return sis;
        }
    }
    throw std::runtime_error("Unknown texture array: \"" + color.filename.string() + '"');
}

std::shared_ptr<StbInfo<uint8_t>> RenderingResources::get_texture_data(
    const ColormapWithModifiers& color,
    TextureRole role,
    FlipMode flip_mode) const
{
    if (role == TextureRole::COLOR_FROM_DB) {
        return get_texture_data(colormap(color), TextureRole::COLOR, flip_mode);
    }
    auto suppressed_warnings = get_suppressed_warnings(color.filename);
    check_color_mode(color, role);
    if (auto it = preloaded_texture_dds_data_.try_get(color); it != nullptr) {
        auto info = ImageInfo::load(color.filename.string(), &it->data);
        auto fb = std::make_shared<FrameBuffer>(CURRENT_SOURCE_LOCATION);
        fb->configure(FrameBufferConfig{
            .width = integral_cast<int>(info.size(0)),
            .height = integral_cast<int>(info.size(1)),
            .color_internal_format = GL_RGBA,
            .color_format = GL_RGBA,
            .color_magnifying_interpolation_mode = InterpolationMode::NEAREST,
            .depth_kind = FrameBufferChannelKind::NONE});
        ViewportGuard vg{
            (float)0,
            (float)0,
            (float)info.size(0),
            (float)info.size(1)};
        FillWithTextureLogic logic{
            get_texture(color),
            CullFaceMode::CULL,
            ContinuousBlendMode::NONE};
        {
            RenderToFrameBufferGuard rfg{ fb };
            logic.render(ClearMode::COLOR);
        }
        return to_shared(fb->color_to_stb_image(4));
    }
    if (auto it = preloaded_processed_texture_data_.try_get(color); it != nullptr) {
        return *it;
    }
    if (auto it = preloaded_raw_texture_data_.try_get(color); it != nullptr) {
        return to_shared(stb_load8(color.filename.string(), FlipMode::NONE, &it->data, IncorrectDatasizeBehavior::CONVERT));
    }
    auto si = stb_load_and_transform_texture(*this, color, flip_mode, suppressed_warnings, coefficient_image_cache_);
    if (any(color.color_mode & ColorMode::RGB) &&
        (si.nrChannels == 4) &&
        getenv_default_bool("CHECK_OPACITY", false))
    {
        double opacity = mean_opacity(si);
        if (opacity < 0.8) {
            lwarn() << color << ": Opacity is only " << opacity;
        }
    }
    return to_shared(std::move(si));
}

#endif

std::map<ColormapWithModifiers, ManualUvTile> RenderingResources::generate_manual_texture_atlas(
    const VariableAndHash<std::string>& name,
    const std::vector<ColormapWithModifiers>& filenames)
{
    std::map<ColormapWithModifiers, FixedArray<int, 2>> texture_sizes;
    for (const auto& filename : filenames) {
        int x;
        int y;
        int comp;
        if (stbi_info(filename.filename.local_path().c_str(), &x, &y, &comp) == 0) {
            throw std::runtime_error("Could not read size information from file \"" + filename.filename.string() + '"');
        }
        if (!texture_sizes.try_emplace(filename, x, y).second) {
            throw std::runtime_error("Detected duplicate texture: \"" + filename.filename.string() + '"');
        }
    }
    ManualTextureAtlasDescriptor tad{
        .width = 0,
        .height = 0,
        .nlayers = 1,
        .mipmap_mode = MipmapMode::WITH_MIPMAPS,
        .wrap_modes = { WrapMode::REPEAT, WrapMode::REPEAT },
        .magnifying_interpolation_mode = InterpolationMode::LINEAR,
        .depth_interpolation = InterpolationMode::NEAREST,
        .color_mode = ColorMode::RGBA,
        .tiles = {}
    };
    tad.tiles.reserve(filenames.size());
    for (const auto& [_, texture_size] : texture_sizes) {
        tad.width += texture_size(0);
        tad.height = std::max(tad.height, texture_size(1));
    }
    if (tad.width * tad.height > 4096 * 4096 * 20) {
        throw std::runtime_error("Atlas too large");
    }
    std::map<ColormapWithModifiers, ManualUvTile> result;
    {
        int sum_width = 0;
        for (const auto& [name, texture_size] : texture_sizes) {
            auto size = texture_size.casted<float>() /
                FixedArray<int, 2>{tad.width, tad.height}.casted<float>();
            auto position = FixedArray<float, 2>{
                (float)sum_width / (float)tad.width,
                0.f
            };
            if (!result.try_emplace(name, ManualUvTile{ .position = position, .size = size }).second) {
                throw std::runtime_error("Detected duplicate atlas filename: \"" + name.filename.string() + '"');
            }
            tad.tiles.push_back(ManualAtlasTileDescriptor{
                .source = {
                    .left = 0,
                    .bottom = 0,
                    .width = texture_size(0),
                    .height = texture_size(1),
                    .name = name
                },
                .target = {
                    .left = sum_width,
                    .bottom = 0,
                    .layer = 0
                } });
            sum_width += texture_size(0);
        }
    }
    linfo() << "Adding texture atlas of size " << tad.width << " x " << tad.height;
    // This call only works when a valid OpenGL context is acquired.
    // GLint max_texture_size;
    // CHK(glGetIntegerv(GL_MAX_TEXTURE_SIZE, &max_texture_size));
    // linfo() << "Max texture size: " << max_texture_size;
    add_manual_texture_atlas(name, tad);
    return result;
}

FixedArray<int, 2> RenderingResources::texture_size(const ColormapWithModifiers& name) const {
    FixedArray<int, 2> image_size = uninitialized;
    if (auto* img = preloaded_processed_texture_data_.try_get(name); img != nullptr) {
        image_size = { (*img)->width, (*img)->height };
    } else if (auto* img = preloaded_raw_texture_data_.try_get(name); img != nullptr) {
        auto info = ImageInfo::load(name.filename.string(), &img->data);
        image_size = { integral_cast<int>(info.size(0)), integral_cast<int>(info.size(1)) };
    } else if (auto* img = preloaded_texture_dds_data_.try_get(name); img != nullptr) {
        auto info = ImageInfo::load(name.filename.string(), &img->data);
        image_size = { integral_cast<int>(info.size(0)), integral_cast<int>(info.size(1)) };
    } else if (auto* img = texture_sizes_.try_get(name.filename.variable_and_hash()); img != nullptr) {
        image_size = { img->width, img->height };
    } else {
        auto info = ImageInfo::load(name.filename.local_path(), nullptr);
        image_size = { integral_cast<int>(info.size(0)), integral_cast<int>(info.size(1)) };
    }
    return image_size;
}

std::unordered_map<FPath, AutoUvTile> RenderingResources::generate_auto_texture_atlas(
    AutoTextureAtlasDescriptor* atlas,
    const ColormapWithModifiers& name,
    const std::vector<ColormapWithModifiers>& filenames,
    int mip_level_count,
    int size)
{
    if (name.filename.type() != PathType::VARIABLE) {
        throw std::runtime_error("Generated texture atlas filename must be a variable");
    }
    std::unordered_map<FPath, ColormapWithModifiers> colormaps;
    std::unordered_map<FPath, FixedArray<int, 2>> packed_sizes;
    for (const auto& colormap : filenames) {
        auto image_size = texture_size(colormap);
        if (!packed_sizes.try_emplace(colormap.filename, image_size).second) {
            throw std::runtime_error("Found duplicate name \"" + (const std::string&)colormap + '"');
        }
        if (!colormaps.try_emplace(colormap.filename, colormap).second) {
            throw std::runtime_error("Found duplicate name \"" + (const std::string&)colormap + '"');
        }
    }
    FixedArray<int, 2> atlas_size_2d{ size, size };
    auto packed_boxes = pack_boxes(packed_sizes, atlas_size_2d);
    AutoTextureAtlasDescriptor tad{
        .width = atlas_size_2d(0),
        .height = atlas_size_2d(1),
        .mip_level_count = mip_level_count,
        .tiles = {}
    };
    if ((size_t)tad.width * (size_t)tad.height * packed_boxes.size() > (size_t)4096 * (size_t)4096 * (size_t)20) {
        throw std::runtime_error("Atlas too large");
    }
    std::unordered_map<FPath, AutoUvTile> result;
    tad.tiles.reserve(packed_boxes.size());
    for (const auto& [layer, nbs] : enumerate(packed_boxes)) {
        auto& tiles = tad.tiles.emplace_back();
        for (const auto& nb : nbs) {
            auto size_it = packed_sizes.find(nb.name);
            if (size_it == packed_sizes.end()) {
                throw std::runtime_error("Could not find texture with name \"" + nb.name.string() + '"');
            }
            const auto& tile_size = size_it->second;
            if (!result.try_emplace(
                nb.name,
                AutoUvTile{
                    .position = nb.bottom_left.casted<float>() / (atlas_size_2d.casted<float>() - 1.f),
                    .size = tile_size.casted<float>()
                            / FixedArray<float, 2>{(float)tad.width, (float)tad.height},
                    .layer = integral_cast<uint8_t>(layer)}).second)
            {
                throw std::runtime_error("Detected duplicate atlas filename: \"" + nb.name.string() + '"');
            }
            tiles.push_back(AutoAtlasTileDescriptor{
                .left = nb.bottom_left(0),
                .bottom = nb.bottom_left(1),
                .width = tile_size(0),
                .height = tile_size(1),
                .name = colormaps.at(nb.name) });
        }
    }
    if (atlas != nullptr) {
        *atlas = tad;
    }
    linfo() << "Adding texture atlas of size " << tad.width << " x " << tad.height << " x " << tad.tiles.size();
    // This call only works when a valid OpenGL context is acquired.
    // GLint max_texture_size;
    // CHK(glGetIntegerv(GL_MAX_TEXTURE_SIZE, &max_texture_size));
    // linfo() << "Max texture size: " << max_texture_size;
    add_auto_texture_atlas(name, tad);
    return result;
}

BlendMapTexture RenderingResources::get_blend_map_texture(const FPath& name) const {
    LOG_FUNCTION("RenderingResources::get_blend_map_texture " + name.string());
    if (name.type() == PathType::VARIABLE) {
        auto var = name.variable_and_hash();
        if (auto bit = blend_map_textures_.try_get(var); bit != nullptr) {
            if (getenv_default_bool("PRINT_TEXTURE_FILENAMES", false)) {
                linfo() << this << " Get blend map texture (0): " << *var;
            }
            return *bit;
        }
        std::shared_lock lock{mutex_};
        if (auto bit = blend_map_textures_.try_get(var); bit != nullptr) {
            if (getenv_default_bool("PRINT_TEXTURE_FILENAMES", false)) {
                linfo() << this << " Get blend map texture (1): " << *var;
            }
            return *bit;
        }
        if (auto tit = texture_descriptors_.try_get(var); tit != nullptr) {
            if (getenv_default_bool("PRINT_TEXTURE_FILENAMES", false)) {
                linfo() << this << " Get blend map texture (2): " << *var;
            }
            return BlendMapTexture{.texture_descriptor = *tit};
        }
        if (auto mit = manual_atlas_tile_descriptors_.try_get(var); mit != nullptr) {
            if (getenv_default_bool("PRINT_TEXTURE_FILENAMES", false)) {
                linfo() << this << " Get blend map texture (3): " << *var;
            }
            return BlendMapTexture{
                .texture_descriptor = {.color = ColormapWithModifiers{
                    .filename = FPath::from_variable_and_hash(var),
                    .color_mode = mit->color_mode,
                    .mipmap_mode = mit->mipmap_mode,
                    .magnifying_interpolation_mode = mit->magnifying_interpolation_mode,
                    .depth_interpolation = mit->depth_interpolation}.compute_hash()}};
        }
    }
    if (name.type() == PathType::LOCAL_PATH) {
        if (getenv_default_bool("PRINT_TEXTURE_FILENAMES", false)) {
            linfo() << this << " Get blend map texture (4): " << name.string();
        }
        return BlendMapTexture{
            .texture_descriptor = {.color = ColormapWithModifiers{
                .filename = name,
                .mipmap_mode = MipmapMode::WITH_MIPMAPS}.compute_hash()} };
    }
    throw std::runtime_error("Could not find blend map texture: \"" + name.string() + '"');
}

TextureExpression<BlendMapTexture> RenderingResources::get_blend_map_textures(
    const TextureExpression<FPath>& names) const
{
    TextureExpression<BlendMapTexture> result;
    result.reserve(names.size());
    for (const auto& name : names) {
        result.push_back(get_blend_map_texture(name));
    }
    return result;
}

void RenderingResources::set_blend_map_texture(const VariableAndHash<std::string>& name, const BlendMapTexture& bmt) {
    LOG_FUNCTION("RenderingResources::set_blend_map_texture " + *name);
    std::scoped_lock lock{ mutex_ };
    add(blend_map_textures_, name, bmt);
}

void RenderingResources::set_suppressed_warnings(FPath name, TextureWarnFlags warn_flags) {
    std::scoped_lock lock{ mutex_ };
    add(suppressed_warnings_, std::move(name), warn_flags);
}

TextureWarnFlags RenderingResources::get_suppressed_warnings(const FPath& name) const {
    const auto* res = suppressed_warnings_.try_get(name);
    if (res == nullptr) {
        return TextureWarnFlags::NONE;
    }
    return *res;
}

void RenderingResources::add_alias(VariableAndHash<std::string> alias, FPath name) {
    std::scoped_lock lock{ mutex_ };
    add(aliases_, std::move(alias), std::move(name));
}

FPath RenderingResources::get_alias(const VariableAndHash<std::string>& alias) const {
    return aliases_.get(alias);
}

bool RenderingResources::contains_alias(const VariableAndHash<std::string>& alias) const {
    return aliases_.contains(alias);
}

const FixedArray<ScenePos, 4, 4>& RenderingResources::get_vp(const VariableAndHash<std::string>& name) const {
    LOG_FUNCTION("RenderingResources::get_vp " + *name);
    auto it = vps_.try_get(name);
    if (it == nullptr) {
        throw std::runtime_error(
            "Could not find vp with name " + *name + "."
            " Forgot to add a LightmapLogic for the light?"
            " Are dirtmaps enabled for the current scene?"
            " Are primary/secondary rendering resources mixed up?");
    }
    return *it;
}

void RenderingResources::set_vp(const VariableAndHash<std::string>& name, const FixedArray<ScenePos, 4, 4>& vp) {
    LOG_FUNCTION("RenderingResources::set_vp " + *name);
    vps_.insert_or_assign(name, vp);
}

float RenderingResources::get_offset(const VariableAndHash<std::string>& name) const {
    LOG_FUNCTION("RenderingResources::get_discreteness " + *name);
    return offsets_.get(name);
}

void RenderingResources::set_offset(const VariableAndHash<std::string>& name, float value) {
    LOG_FUNCTION("RenderingResources::set_offset " + *name);
    offsets_.insert_or_assign(name, value);
}

float RenderingResources::get_discreteness(const VariableAndHash<std::string>& name) const {
    LOG_FUNCTION("RenderingResources::get_discreteness " + *name);
    return discreteness_.get(name);
}

void RenderingResources::set_discreteness(const VariableAndHash<std::string>& name, float value) {
    LOG_FUNCTION("RenderingResources::set_discreteness " + *name);
    discreteness_.insert_or_assign(name, value);
}

float RenderingResources::get_scale(const VariableAndHash<std::string>& name) const {
    LOG_FUNCTION("RenderingResources::get_scale " + *name);
    return scales_.get(name);
}

void RenderingResources::set_scale(const VariableAndHash<std::string>& name, float value) {
    LOG_FUNCTION("RenderingResources::set_scale " + *name);
    scales_.insert_or_assign(name, value);
}

void RenderingResources::delete_vp(const VariableAndHash<std::string>& name, DeletionFailureMode deletion_failure_mode) {
    LOG_FUNCTION("RenderingResources::delete_vp " + *name);
    if (vps_.erase(name) != 1) {
        if (deletion_failure_mode == DeletionFailureMode::WARN) {
            lwarn() << "Could not delete VP " << *name;
        } else {
            throw std::runtime_error("Could not delete VP " + *name);
        }
    }
}

void RenderingResources::delete_texture(const ColormapWithModifiers& name, DeletionFailureMode deletion_failure_mode) {
    LOG_FUNCTION("RenderingResources::delete_texture " + name.filename.string());
    auto it = textures_.try_extract(name);
    if (it.empty()) {
        switch (deletion_failure_mode) {
        case DeletionFailureMode::IGNORE:
            // Do nothing
            return;
        case DeletionFailureMode::WARN:
            lwarn() << "Could not delete texture " << name.filename.string();
            return;
        case DeletionFailureMode::ABORT:
            verbose_abort("Could not delete texture " + name.filename.string());
        }
        verbose_abort("Unknown deletion failure mode: \"" + std::to_string((int)deletion_failure_mode + '"'));
    }
}

#ifndef WITHOUT_GRAPHICS

GetOrLock<VerboseMap<RenderProgramIdentifier, std::unique_ptr<ColoredRenderProgram>>, SafeAtomicSharedMutex> RenderingResources::render_programs() {
    return {render_programs_, render_programs_mutex_};
}

#endif

const std::string& RenderingResources::name() const {
    std::shared_lock lock{mutex_};
    return name_;
}

std::ostream& Mlib::operator << (std::ostream& ostr, const RenderingResources& r) {
    r.print(ostr);
    return ostr;
}

void RenderingResources::add_charset(VariableAndHash<std::string> name, const std::u32string& charset) {
    UnorderedMap<char32_t, uint32_t> charset_map;
    for (const auto& [i, c] : enumerate(charset)) {
        charset_map.add(c, i);
    }
    charsets_.add(std::move(name), std::move(charset_map));
}

const std::unordered_map<char32_t, uint32_t>& RenderingResources::get_charset(const VariableAndHash<std::string>& name) const {
    return charsets_.get(name);
}

#ifndef WITHOUT_GRAPHICS

const LoadedFont& RenderingResources::get_font_texture(const FontNameAndHeight& font_descriptor) const
{
    {
        std::shared_lock lock{ font_mutex_ };
        if (auto it = font_textures_.try_get(font_descriptor); it != nullptr) {
            return *it;
        }
    }
    std::scoped_lock lock{ font_mutex_ };
    if (auto it = font_textures_.try_get(font_descriptor); it != nullptr) {
        return *it;
    }
    const auto& charset = charsets_.get(font_descriptor.charset);
    LoadedFont font{
        .cdata = std::vector<stbtt_bakedchar>(charset.size()),
        .texture_width = 1024,
        .texture_height = 1024
    };
    {
        std::vector<unsigned char> temp_bitmap(font.texture_width * font.texture_height);
        {
            std::vector<std::byte> ttf_buffer = read_file_bytes(font_descriptor.ttf_filename);
            font.bottom_y = stbtt_BakeFontBitmap_get_y0(
                (uint8_t*)ttf_buffer.data(),
                0,  // font location (use offset=0 for plain .ttf)
                font_descriptor.height_pixels,
                temp_bitmap.data(),
                integral_cast<int>(font.texture_width),
                integral_cast<int>(font.texture_height),
                charset,
                font.cdata.data()); // no guarantee this fits!
        }
        CHK(glGenTextures(1, &font.texture_handle));
        CHK(glBindTexture(GL_TEXTURE_2D, font.texture_handle));
        CHK(glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, integral_cast<GLsizei>(font.texture_width), integral_cast<GLsizei>(font.texture_height), 0, GL_RED, GL_UNSIGNED_BYTE, temp_bitmap.data()));
        CHK(glBindTexture(GL_TEXTURE_2D, 0));
    }
    return add_font(font_textures_, font_descriptor, std::move(font));
}

void RenderingResources::save_to_file(
    const std::string& filename,
    const ColormapWithModifiers& color,
    TextureRole role) const
{
    if (!filename.ends_with(".png")) {
        throw std::runtime_error("Filename \"" + filename + "\" does not end with .png");
    }
    auto img = get_texture_data(color, role, FlipMode::NONE);
    stb_write_png(
        filename,
        img->width,
        img->height,
        img->nrChannels,
        img->data());
}

void RenderingResources::save_array_to_file(
    const std::string& filename_prefix,
    const ColormapWithModifiers& color,
    TextureRole role) const
{
    for (const auto& [i, img] : enumerate(get_texture_array_data(color, role, FlipMode::NONE)))
    {
        auto filename = filename_prefix + std::to_string(i) + ".png";
        stb_write_png(
            filename,
            img->width,
            img->height,
            img->nrChannels,
            img->data());
    }
}

#endif

void RenderingResources::add_texture(
    const ColormapWithModifiers& name,
    std::vector<std::byte>&& data,
    FlipMode flip_mode,
    TextureAlreadyExistsBehavior already_exists_behavior)
{
    auto filename = name.filename.variable();
    LOG_FUNCTION("RenderingResources::set_texture " + filename);
    std::scoped_lock lock{ mutex_ };

    if (preloaded_texture_dds_data_.contains(name)) {
        if (already_exists_behavior == TextureAlreadyExistsBehavior::WARN) {
            lwarn() << "DDS-texture with name \"" + filename + "\" already exists";
            return;
        }
        throw std::runtime_error("DDS-texture with name \"" + filename + "\" already exists");
    }
    if (preloaded_processed_texture_data_.contains(name)) {
        if (already_exists_behavior == TextureAlreadyExistsBehavior::WARN) {
            lwarn() << "Preloaded processed non-DDS-texture with name \"" + filename + "\" already exists";
            return;
        }
        throw std::runtime_error("Preloaded processed non-DDS-texture with name \"" + filename + "\" already exists");
    }
    if (preloaded_processed_texture_array_data_.contains(name)) {
        if (already_exists_behavior == TextureAlreadyExistsBehavior::WARN) {
            lwarn() << "Preloaded processed non-DDS-texture with name \"" + filename + "\" already exists";
            return;
        }
        throw std::runtime_error("Preloaded processed non-DDS-texture with name \"" + filename + "\" already exists");
    }
    if (preloaded_raw_texture_data_.contains(name)) {
        if (already_exists_behavior == TextureAlreadyExistsBehavior::WARN) {
            lwarn() << "Preloaded raw non-DDS-texture with name \"" + filename + "\" already exists";
            return;
        }
        throw std::runtime_error("Preloaded raw non-DDS-texture with name \"" + filename + "\" already exists");
    }
    if (auto_atlas_tile_descriptors_.contains(name)) {
        if (already_exists_behavior == TextureAlreadyExistsBehavior::WARN) {
            lwarn() << "Auto texture atlas with name \"" + filename + "\" already exists";
            return;
        }
        throw std::runtime_error("Auto texture atlas with name \"" + filename + "\" already exists");
    }
    if (textures_.contains(name)) {
        if (already_exists_behavior == TextureAlreadyExistsBehavior::WARN) {
            lwarn() << "Non-DDS-texture with name \"" + filename + "\" already exists";
            return;
        }
        throw std::runtime_error("Non-DDS-texture with name \"" + filename + "\" already exists");
    }
    auto extension = Utf8Path{ filename }.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
        ::tolower);
    if ((extension == ".jpg") ||
        (extension == ".png") ||
        (extension == ".bmp"))
    {
        add(preloaded_raw_texture_data_, name, std::move(data), flip_mode);
    } else if (extension == ".dds") {
        add(preloaded_texture_dds_data_, name, std::move(data), flip_mode);
    } else {
        throw std::runtime_error("Unknown file extension: \"" + filename + '"');
    }
}

#ifndef WITHOUT_GRAPHICS

InitializedTexture RenderingResources::initialize_non_dds_texture(
    const ColormapWithModifiers& color,
    TextureRole role,
    float aniso) const
{
    if (role == TextureRole::COLOR_FROM_DB) {
        return initialize_non_dds_texture(colormap(color), TextureRole::COLOR, aniso);
    }
    auto chk_type = [&](TextureTarget actual_texture_type){
        auto expected_texture_type = texture_target(color, role);
        if (expected_texture_type != actual_texture_type) {
            throw std::runtime_error(
                (std::stringstream() << "Unexpected texture return type (conflicting interpolation modes?). " <<
                "Expected: " << expected_texture_type <<
                ", Actual: " << actual_texture_type <<
                ", Color: " << color).str());
        }
        return actual_texture_type;
        };
    auto generate_texture = [&color, &aniso](
        const uint8_t* data,
        int width,
        int height,
        int nrChannels)
    {
        GLuint texture;
        CHK(glGenTextures(1, &texture));
        CHK(glBindTexture(GL_TEXTURE_2D, texture));
        if (aniso != 0) {
            CHK(glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, aniso));
        }
        CHK(glPixelStorei(GL_UNPACK_ALIGNMENT, 1));  // https://stackoverflow.com/a/49126350/2292832
        {
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
            auto nchannels = (size_t)nrChannels;
#else
            auto nchannels = max(color.color_mode);
#endif
            CHK(glTexImage2D(
                GL_TEXTURE_2D,
                0,
                nchannels2internal_format(nchannels),
                width,
                height,
                0,
                nchannels2format((size_t)nrChannels),
                GL_UNSIGNED_BYTE,
                data));
        }
        // if (si.nrChannels == 4) {
        //     generate_rgba_mipmaps_inplace(si);
        // } else {
        //     CHK(glGenerateMipmap(GL_TEXTURE_2D));
        // }
        if (color.mipmap_mode == MipmapMode::WITH_MIPMAPS) {
            CHK(glGenerateMipmap(GL_TEXTURE_2D));
        }
        CHK(glBindTexture(GL_TEXTURE_2D, 0));
        return texture;
    };
    auto generate_texture_array = [&color, &aniso, &chk_type](const std::vector<std::shared_ptr<StbInfo<uint8_t>>>& data) -> InitializedTexture
    {
        if (data.empty()) {
            throw std::runtime_error("Texture array is empty");
        }
        std::vector<uint8_t> flat_data;
        auto layer_size = integral_cast<size_t>(data[0]->width * data[0]->height * data[0]->nrChannels);
        flat_data.reserve(layer_size * data.size());
        for (const auto& d : data) {
            if ((data[0]->width != d->width) ||
                (data[0]->height != d->height) ||
                (data[0]->nrChannels != d->nrChannels)) {
                throw std::runtime_error("Texture array size mismatch");
            }
            flat_data.insert(flat_data.end(), d->data(), d->data() + layer_size);
        }
        GLuint texture;
        GLenum target =
            (color.depth_interpolation == InterpolationMode::NEAREST) ||
            (color.mipmap_mode == MipmapMode::WITH_MIPMAPS_2D)
                ? GL_TEXTURE_2D_ARRAY
                : GL_TEXTURE_3D;
        CHK(glGenTextures(1, &texture));
        CHK(glBindTexture(target, texture));
        if (aniso != 0) {
            CHK(glTexParameterf(target, GL_TEXTURE_MAX_ANISOTROPY_EXT, aniso));
        }
        CHK(glPixelStorei(GL_UNPACK_ALIGNMENT, 1));  // https://stackoverflow.com/a/49126350/2292832
        {
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
            auto nchannels = (size_t)data[0]->nrChannels;
#else
            auto nchannels = max(color.color_mode);
#endif
            CHK(glTexImage3D(
                target,
                0,
                nchannels2internal_format(nchannels),
                data[0]->width,
                data[0]->height,
                integral_cast<GLsizei>(data.size()),
                0,
                nchannels2format((size_t)data[0]->nrChannels),
                GL_UNSIGNED_BYTE,
                flat_data.data()));
        }

        if (color.mipmap_mode != MipmapMode::NO_MIPMAPS) {
            CHK(glGenerateMipmap(target));
        }
        CHK(glBindTexture(target, 0));
        return {
            texture,
            chk_type(target == GL_TEXTURE_2D_ARRAY ? TextureTarget::TEXTURE_2D_ARRAY : TextureTarget::TEXTURE_3D),
            integral_cast<uint32_t>(data.size()) };
    };

    if (auto it = get_or_extract<EXTRACT_PROCESSED>(preloaded_processed_texture_data_, color); it != nullptr) {
        if (getenv_default_bool("PRINT_TEXTURE_FILENAMES", false)) {
            linfo() << this << " Using preloaded texture: " << color;
        }
        return { generate_texture((*it)->data(), (*it)->width, (*it)->height, (*it)->nrChannels), TextureTarget::TEXTURE_2D, 1 };
    } else if (auto it = get_or_extract<EXTRACT_PROCESSED>(preloaded_processed_texture_array_data_, color); it != nullptr) {
        if (getenv_default_bool("PRINT_TEXTURE_FILENAMES", false)) {
            linfo() << this << " Using preloaded texture array: " << color;
        }
        if (it->size() == 1) {
            const auto& data = *((*it)[0]);
            return { generate_texture(data.data(), data.width, data.height, data.nrChannels), chk_type(TextureTarget::TEXTURE_2D), 1 };
        } else {
            return generate_texture_array(*it);
        }
    } else if (auto it = get_or_extract<EXTRACT_RAW>(preloaded_raw_texture_data_, color); it != nullptr) {
        auto si = stb_load8(color.filename.string(), FlipMode::NONE, &it->data, IncorrectDatasizeBehavior::CONVERT);
        return { generate_texture(si.data(), si.width, si.height, si.nrChannels), chk_type(TextureTarget::TEXTURE_2D), 1 };
    } else {
        if (getenv_default_bool("PRINT_TEXTURE_FILENAMES", false)) {
            linfo() << this << " Could not find preloaded texture: " << color;
        }
        if (color.filename.type() == PathType::VARIABLE) {
            if (auto it = manual_atlas_tile_descriptors_.try_get(color.filename.variable_and_hash())) {
                auto sis = get_texture_array_data(color, role, FlipMode::VERTICAL);
                if (it->nlayers == 1) {
                    const auto& data = *sis[0];
                    return { generate_texture(data.data(), data.width, data.height, data.nrChannels), chk_type(TextureTarget::TEXTURE_2D), 1 };
                } else {
                    return generate_texture_array(sis);
                }
            }
            if (aliases_.contains(color.filename.variable_and_hash())) {
                throw std::runtime_error("Please resolve the aliases of texture \"" + color.filename.string() + "\" before rendering");
            }
            throw std::runtime_error("Could not initialize texture \"" + color.filename.string() + '"');
        } else {
            auto si = get_texture_data(color, role, FlipMode::VERTICAL);
            return { generate_texture(si->data(), si->width, si->height, si->nrChannels), chk_type(TextureTarget::TEXTURE_2D), 1 };
        }
    }
}

std::shared_ptr<ITextureHandle> RenderingResources::initialize_dds_texture(
    const ColormapWithModifiers& color,
    float aniso) const
{
    auto data = get_or_extract<EXTRACT_RAW>(preloaded_texture_dds_data_, color);

    nv_dds::CDDSImage image;
    {
        std::stringstream sstr;
        for (std::byte c : data->data) {
            sstr << (uint8_t)c;
        }
        // Setting flipImage to false because it does not
        // work with image or mipmap sizes that are not a
        // multiple of 4.
        // Instead, the textures are now flipped using the GPU.
        image.load(sstr, false /* flipImage */);
    }

    auto handle = std::make_shared<Texture>(
        generate_texture,
        TextureTarget::TEXTURE_2D,
        color_mode_from_channels(image.get_components()),
        color.mipmap_mode,
        color.magnifying_interpolation_mode,
        color.wrap_modes,
        color.border_color,
        1);     // layers

    BindTextureGuard btg{ GL_TEXTURE_2D, handle->handle<GLuint>() };

    if ((image.get_num_mipmaps() == 0) ||
        (color.mipmap_mode == MipmapMode::NO_MIPMAPS))
    {
        // if (descriptor.mipmap_mode == MipmapMode::WITH_MIPMAPS) {
        //     CHK(glTexParameteri(GL_TEXTURE_2D, GL_GENERATE_MIPMAP_SGIS, GL_TRUE));
        // }
        if (image.is_compressed()) {
            CHK(glCompressedTexImage2D(
                GL_TEXTURE_2D,
                0,
                image.get_format(),
                integral_cast<GLsizei>(image.get_width()),
                integral_cast<GLsizei>(image.get_height()),
                0,
                integral_cast<GLsizei>(image.get_size()),
                image));
        } else {
            CHK(glTexImage2D(
                GL_TEXTURE_2D,
                0,
                nchannels2internal_format(image.get_components()),
                integral_cast<GLsizei>(image.get_width()),
                integral_cast<GLsizei>(image.get_height()),
                0,
                image.get_format(),
                image.word_type(),
                image));
        }
        if (color.mipmap_mode == MipmapMode::WITH_MIPMAPS) {
            CHK(glGenerateMipmap(GL_TEXTURE_2D));
        }
    } else {
        CHK(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0));
        CHK(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, integral_cast<GLint>(image.get_num_mipmaps())));

        if (image.is_compressed()) {
            CHK(glCompressedTexImage2D(
                GL_TEXTURE_2D,
                0,
                image.get_format(),
                integral_cast<GLsizei>(image.get_width()),
                integral_cast<GLsizei>(image.get_height()),
                0,
                integral_cast<GLsizei>(image.get_size()),
                image));

            for (unsigned int i = 0; i < image.get_num_mipmaps(); i++) {
                const nv_dds::CSurface& mipmap = image.get_mipmap(i);
                CHK(glCompressedTexImage2D(
                    GL_TEXTURE_2D,
                    integral_cast<GLint>(i + 1),
                    image.get_format(),
                    integral_cast<GLsizei>(mipmap.get_width()),
                    integral_cast<GLsizei>(mipmap.get_height()),
                    0,
                    integral_cast<GLsizei>(mipmap.get_size()),
                    mipmap));
            }
        } else {
            CHK(glTexImage2D(
                GL_TEXTURE_2D,
                0,
                nchannels2internal_format(image.get_components()),
                integral_cast<GLsizei>(image.get_width()),
                integral_cast<GLsizei>(image.get_height()),
                0,
                image.get_format(),
                image.word_type(),
                image));
            
            for (unsigned int i = 0; i < image.get_num_mipmaps(); i++) {
                const nv_dds::CSurface& mipmap = image.get_mipmap(i);
                CHK(glTexImage2D(
                    GL_TEXTURE_2D,
                    integral_cast<GLint>(i + 1),
                    nchannels2internal_format(image.get_components()),
                    integral_cast<GLsizei>(mipmap.get_width()),
                    integral_cast<GLsizei>(mipmap.get_height()),
                    0,
                    image.get_format(),
                    image.word_type(),
                    mipmap));
            }
        }
    }
    if (data->flip_mode == FlipMode::NONE) {
        return handle;
    } else if (data->flip_mode == FlipMode::VERTICAL) {
        TextureSizeAndMipmaps original_texture{
            .handle = handle,
            .width = integral_cast<GLsizei>(image.get_width()),
            .height = integral_cast<GLsizei>(image.get_height()),
            .nchannels = integral_cast<GLsizei>(image.get_components()),
            .mip_level_count = integral_cast<GLsizei>(image.get_num_mipmaps()),
            .border_color = color.border_color};
        return original_texture.flipped_vertically(aniso);
    } else {
        throw std::runtime_error("Unsupported flip mode");
    }
}

#endif

void RenderingResources::prune() {
    preloaded_processed_texture_data_.clear();
    preloaded_processed_texture_array_data_.clear();
}
