#include "Generate_Racing_Line_Playback.hpp"
#include <Mlib/Array/Array.hpp>
#include <Mlib/Geography/Scaled_Web_Mercator.hpp>
#include <Mlib/Math/Transformation/Transformation_Matrix.hpp>
#include <Mlib/Osm_Loader/Osm_Map_Resource/Ground_Bvh.hpp>
#include <stdexcept>

using namespace Mlib;

static const size_t LAT = 0;
static const size_t LON = 1;
static const size_t YANGLE = 2;
static const size_t TIME = 3;
// static const size_t ACCEL = 4;
// static const size_t BRAKE = 5;

void Mlib::generate_racing_line_playback(
    const std::string& racing_line_filename,
    const std::string& playback_filename,
    const EquirectangularProjection& normalization_matrix,
    const GroundBvh& ground_bvh,
    FileStorageDestinationType file_storage_type)
{
    auto mat = Array<double>::load_txt_2d(racing_line_filename, ArrayShape{0, 6});
    if (mat.shape(1) != 6) {
        throw std::runtime_error("File \"" + racing_line_filename + "\" does not have 6 columns");
    }
    auto ofstr = create_ofstream(playback_filename, std::ios_base::out, file_storage_type);
    if (ofstr->fail()) {
        throw std::runtime_error("Could not open racing line playback file \"" + playback_filename + "\" for writing");
    }
    *ofstr << std::setprecision(18) << std::scientific;
    for (const auto& row : mat) {
        auto pos = normalization_matrix.transform(FixedArray<double, 2>{ row(LAT), row(LON) }).casted<CompressedScenePos>();
        CompressedScenePos height;
        if (!ground_bvh.max_height(height, pos)) {
            throw std::runtime_error("Could not find height for point on racing line");
        }
        auto ll = normalization_matrix.itransform(pos.casted<ScenePos>());
        auto llz = FixedArray<ScenePos, 3>{ll(0), ll(1), (ScenePos)height};
        // *ofstr << llz << ' ' << row(YANGLE) << ' ' << row(TIME) << ' ' << row(ACCEL) << ' ' << row(BRAKE) << '\n';
        *ofstr << row(TIME) << ' ' << llz << " 0 " << row(YANGLE) << " 0\n";
    }
    ofstr->flush();
    if (ofstr->fail()) {
        throw std::runtime_error("Could not write to file \"" + playback_filename + '"');
    }
}
