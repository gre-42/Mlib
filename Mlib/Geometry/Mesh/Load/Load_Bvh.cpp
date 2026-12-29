#include "Load_Bvh.hpp"
#include <Mlib/Geometry/Coordinates/Homogeneous.hpp>
#include <Mlib/Iterator/Enumerate.hpp>
#include <Mlib/Math/Fixed_Rodrigues.hpp>
#include <Mlib/Physics/Units.hpp>
#include <Mlib/Regex/Regex_Select.hpp>
#include <Mlib/Regex/Split.hpp>
#include <Mlib/Strings/String_View_To_Number.hpp>
#include <algorithm>
#include <istream>

using namespace Mlib;

static const auto END_SITE = VariableAndHash<std::string>{ "<end site>" };

FixedArray<float, 4, 4> Mlib::get_parameter_transformation(const std::string& name) {
    if (name == "xz-y") {
        return x_z_my;
    } else {
        throw std::runtime_error("Unknown parameter transformation: " + name);
    }
}

BvhLoader::BvhLoader(
    const std::string& filename,
    const BvhConfig& cfg)
    : offsets_{ "Offset" }
    , parents_{ "Parent" }
    , bone_indices_{ "Bone index" }
    , cfg_{ cfg }
    , frame_time_{ NAN }
{
    if (!all(cfg.rotation_order < size_t(3))) {
        throw std::runtime_error("Rotation order out of bounds");
    }
    auto file = create_ifstream(filename, std::ios::binary);
    if (file->fail()) {
        throw std::runtime_error("Could not open for read: \"" + filename + '"');
    }
    std::vector<StringWithHashUnorderedMap<FixedArray<float, 2, 3>>> raw_frames;
    std::string line;
    VariableAndHash<std::string> joint_name;
    std::list<VariableAndHash<std::string>> joint_stack;
    bool in_data_section = false;
    size_t nframes = SIZE_MAX;
    while (std::getline(*file, line)) {
        if (!in_data_section) {
            static const DECLARE_REGEX(name_re, "^\\s*(ROOT|JOINT)\\s+(.+?)\\s*$");
            static const DECLARE_REGEX(closing_re, "^\\s*\\}\\s*$");
            static const DECLARE_REGEX(ends_re, "^\\s*End Site\\s*$");
            static const DECLARE_REGEX(offs_re, "^\\s*OFFSET\\s+(\\S+)\\s+(\\S+)\\s+(\\S+)\\s*$");
            static const DECLARE_REGEX(chan_re, "^\\s*CHANNELS\\s+(\\d+)\\s+(.+)\\s*$");
            static const DECLARE_REGEX(motion_re, "^\\s*MOTION\\s*$");
            Mlib::re::cmatch match;
            if (Mlib::re::regex_match(line, match, name_re)) {
                joint_name = VariableAndHash{ match[2].str() };
                if ((match[1].str() == "ROOT") != joint_stack.empty()) {
                    throw std::runtime_error("Inconsistent ROOT hierarchy");
                }
                if (!joint_stack.empty() && !parents_.try_emplace(joint_name, joint_stack.back()).second)
                {
                    throw std::runtime_error("Parent of \"" + *joint_name + "\" already set");
                }
                joint_stack.push_back(joint_name);
                if (!bone_indices_.try_emplace(joint_name, bone_indices_.size()).second) {
                    throw std::runtime_error("Joint with name \"" + *joint_name + "\" already exists");
                }
            } else if (Mlib::re::regex_match(line, match, closing_re)) {
                if (joint_stack.empty()) {
                    throw std::runtime_error("Joint stack is empty despite \"}\"");
                }
                joint_stack.pop_back();
            } else if (Mlib::re::regex_match(line, match, ends_re)) {
                joint_name = END_SITE;
                joint_stack.push_back(joint_name);
            } else if (Mlib::re::regex_match(line, match, offs_re)) {
                if (joint_name != END_SITE) {
                    if (!offsets_.try_emplace(
                        joint_name,
                        safe_stof(match[1].str()),
                        safe_stof(match[2].str()),
                        safe_stof(match[3].str())).second)
                    {
                        throw std::runtime_error("Could not insert offset for joint " + *joint_name);
                    }
                }
            } else if (Mlib::re::regex_match(line, match, chan_re)) {
                size_t nchannels = safe_stoz(match[1].str());
                auto channels = string_to_vector(match[2].str());
                if (channels.size() != nchannels) {
                    throw std::runtime_error("Channel number mismatch");
                }
                for (const auto& c : channels) {
                    size_t cid0 = SIZE_MAX;
                    size_t cid1 = SIZE_MAX;
                    if (c == "Xposition") {
                        cid0 = 0;
                        cid1 = 0;
                    } else if (c == "Yposition") {
                        cid0 = 0;
                        cid1 = 1;
                    } else if (c == "Zposition") {
                        cid0 = 0;
                        cid1 = 2;
                    } else if (c == "Xrotation") {
                        cid0 = 1;
                        cid1 = 0;
                    } else if (c == "Yrotation") {
                        cid0 = 1;
                        cid1 = 1;
                    } else if (c == "Zrotation") {
                        cid0 = 1;
                        cid1 = 2;
                    } else {
                        throw std::runtime_error("Unknown channel type");
                    }
                    columns_.push_back(ColumnDescription{.joint_name = joint_name, .pose_index0 = cid0, .pose_index1 = cid1});
                }
            } else if (Mlib::re::regex_match(line, match, motion_re)) {
                static const DECLARE_REGEX(frames_re, "^\\s*Frames:\\s*(\\d+)\\s*");
                static const DECLARE_REGEX(frame_time_re, "^\\s*Frame Time:\\s*(\\S+)\\s*");
                if (!std::getline(*file, line)) {
                    throw std::runtime_error("Could not get line");
                }
                if (!Mlib::re::regex_match(line, match, frames_re)) {
                    throw std::runtime_error("Could not match frames: \"" + line + '"');
                }
                nframes = safe_stoz(match[1].str());
                raw_frames.reserve(nframes);
                if (!std::getline(*file, line)) {
                    throw std::runtime_error("Could not get line");
                }
                if (!Mlib::re::regex_match(line, match, frame_time_re)) {
                    throw std::runtime_error("Could not match frame time: \"" + line + '"');
                }
                frame_time_ = safe_stof(match[1].str()) * seconds;
                in_data_section = true;
            }
        } else {
            std::vector<float> d = string_to_vector(line, safe_stof);
            if (d.size() != columns_.size()) {
                throw std::runtime_error(
                    "Invalid data length. Expected " + std::to_string(columns_.size()) +
                    ", received " + std::to_string(d.size()) +
                    ": " + line);
            }
            if (nframes == SIZE_MAX) {
                throw std::runtime_error("In data section without nframes");
            }
            if (raw_frames.size() == nframes) {
                throw std::runtime_error("Too many frames in BVH file");
            }
            auto& frame = raw_frames.emplace_back("BVH frame");
            for (const auto& [joint_name, offset] : offsets_) {
                frame.add(joint_name, fixed_nans<float, 2, 3>());
                frame.get(joint_name)[0] = offset;
            }
            for (const auto& [i, c] : enumerate(columns_)) {
                frame.get(c.joint_name)(c.pose_index0, c.pose_index1) = d[i];
                //  + offsets_.get(c.joint_name)(c.pose_index0, c.pose_index1);
            }
            for (const auto& [n, v] : frame) {
                if (any(isnan(v))) {
                    throw std::runtime_error("Detected NAN value in joint \"" + *n + '"');
                }
            }
        }
    }
    if (!joint_stack.empty()) {
        throw std::runtime_error("Joint stack not empty");
    }
    if (nframes == SIZE_MAX) {
        throw std::runtime_error("nframes undefined");
    }
    if (raw_frames.size() != nframes) {
        throw std::runtime_error("Too few frames in BVH file");
    }
    if (cfg_.demean) {
        if (columns_.empty()) {
            throw std::runtime_error("Columns list is empty");
        }
        FixedArray<float, 3> center(0.f);
        for (const auto& f : raw_frames) {
            center += f.get(columns_.begin()->joint_name)[0];
        }
        center /= (float)raw_frames.size();
        for (auto& f : raw_frames) {
            f.get(columns_.begin()->joint_name)[0] -= center;
        }
    }
    if (std::isnan(frame_time_)) {
        throw std::runtime_error("Frame time not set");
    }
    transformed_frames_.reserve(raw_frames.size() + (cfg.periodic && !raw_frames.empty()));
    for (size_t i = 0; i < raw_frames.size(); ++i) {
        auto& tf = transformed_frames_.emplace_back("Transformed frame");
        for (const auto& [joint_name, transformation] : raw_frames[i]) {
            const auto& position = transformation[0];
            const auto& rotation = transformation[1];
            auto m = assemble_homogeneous_4x4(
                tait_bryan_angles_2_matrix(
                    rotation * degrees,
                    cfg_.rotation_order),
                position * cfg_.scale);
            const auto& n = cfg_.parameter_transformation;
            if (!tf.try_emplace(
                joint_name,
                dot2d(n, dot2d(m, n.T()))).second)
            {
                throw std::runtime_error("Could not insert transformed frame");
            }
        }
    }
    if (cfg.periodic && !raw_frames.empty()) {
        transformed_frames_.emplace_back(transformed_frames_.at(0));
    }
    smoothen();
    if (!file->eof() && file->fail()) {
        throw std::runtime_error("Error reading from file: \"" + filename + '"');
    }
}

const StringWithHashUnorderedMap<OffsetAndQuaternion<float, float>>& BvhLoader::get_frame(size_t id) const {
    if (id >= transformed_frames_.size()) {
        throw std::runtime_error("Frame index too large");
    }
    return transformed_frames_[id];
}

UUVector<OffsetAndQuaternion<float, float>> BvhLoader::get_relative_interpolated_frame(
    float time,
    const StringWithHashUnorderedMap<uint32_t>& bone_indices) const
{
    if (transformed_frames_.empty()) {
        throw std::runtime_error("No frames to interpolate from");
    }
    float i = time / frame_time_;
    i = std::clamp(i, float{0}, float(transformed_frames_.size() - 1));
    auto i0 = size_t(i);
    auto i1 = i0 + 1;
    if (i1 > transformed_frames_.size()) {
        throw std::runtime_error("Frame interpolation internal error");
    }
    if (i1 == transformed_frames_.size()) {
        --i1;
        --i0;
    }
    float a0 = i - float(i0);
    const auto& f0 = get_frame(i0);
    const auto& f1 = get_frame(i1);
    UUVector<OffsetAndQuaternion<float, float>> result(bone_indices.size());
    for (const auto& [rn, ri] : bone_indices) {
        const auto& m0 = f0.get(rn);
        const auto& m1 = f1.get(rn);
        result.at(ri) = m0.slerp(m1, a0);
    }
    return result;
}

OffsetAndQuaternion<float, float> BvhLoader::compute_absolute_transformation(
    const VariableAndHash<std::string>& name,
    const UUVector<OffsetAndQuaternion<float, float>>& relative_transformations,
    std::vector<std::optional<OffsetAndQuaternion<float, float>>>& absolute_transformations,
    size_t ncalls) const
{
    auto source_id = bone_indices_.get(name);
    const auto& a = absolute_transformations.at(source_id);
    if (a.has_value()) {
        return *a;
    }
    const auto* it = parents_.try_get(name);
    if (it == nullptr) {
        absolute_transformations.at(source_id).emplace(relative_transformations.at(source_id));
    } else {
        if (ncalls > 100) {
            for (const auto& [n, p] : parents_) {
                lerr() << *n << " -> " << *p;
            }
            throw std::runtime_error("Recursion depth exceeded, probably loop in parents mapping");
        }
        auto parent = compute_absolute_transformation(
            *it,
            relative_transformations,
            absolute_transformations,
            ncalls + 1);
        absolute_transformations.at(source_id) = parent * relative_transformations.at(source_id);
    }
    return a.value();
}

UUVector<OffsetAndQuaternion<float, float>> BvhLoader::get_absolute_interpolated_frame(
    float time,
    const StringWithHashUnorderedMap<uint32_t>& bone_indices) const
{
    auto rel = get_relative_interpolated_frame(time, bone_indices_);
    std::vector<std::optional<OffsetAndQuaternion<float, float>>> oresult(bone_indices_.size());
    UUVector<OffsetAndQuaternion<float, float>> result(bone_indices.size());
    for (const auto& [name, id] : bone_indices) {
        result.at(id) = compute_absolute_transformation(name, rel, oresult, 0);
    }
    return result;
}

static int mod(int x, int n) {
    return (x % n + n) % n;
}

void BvhLoader::smoothen() {
    if (transformed_frames_.empty()) {
        return;
    }
    if (cfg_.smooth_radius == 0) {
        return;
    }
    if (!cfg_.periodic) {
        throw std::runtime_error("Aperiodic smoothing not implemented");
    }
    std::vector<StringWithHashUnorderedMap<OffsetAndQuaternion<float, float>>>
        smoothed_transformed_frames;
    smoothed_transformed_frames.reserve(transformed_frames_.size());
    // `transformed_frames_.size() - 1` because of the line
    // `transformed_frames_.resize(raw_frames.size() + (cfg.periodic && !raw_frames.empty()));`
    // above. Also, there is a check for periodicity above.
    auto N = integral_cast<int>(transformed_frames_.size() - 1);
    auto r = integral_cast<int>(cfg_.smooth_radius);
    const auto& get_cyclic_frame = [&](int i) {
        return transformed_frames_.at(integral_cast<size_t>(mod(i, N)));
    };
    for (int t = 0; t < N; ++t) {
        auto fn = get_cyclic_frame(t - r);
        for (int i = t - r + 1; i < t; ++i) {
            for (const auto& [joint_name, transformation] : get_cyclic_frame(i)) {
                fn.get(joint_name) = fn.get(joint_name).slerp(transformation, cfg_.smooth_alpha);
            }
        }
        auto fp = get_cyclic_frame(t + r);
        for (int i = t + r - 1; i > t; --i) {
            for (const auto& [joint_name, transformation] : get_cyclic_frame(i)) {
                fp.get(joint_name) = fp.get(joint_name).slerp(transformation, cfg_.smooth_alpha);
            }
        }
        auto& sf = smoothed_transformed_frames.emplace_back("Smoothed transformed frame");
        for (const auto& [joint_name, transformation] : fn) {
            sf.add(joint_name, transformation.slerp(fp.get(joint_name), 0.5));
        }
    }
    transformed_frames_ = std::move(smoothed_transformed_frames);
    transformed_frames_.emplace_back(transformed_frames_.at(0));
}

float BvhLoader::duration() const {
    if (transformed_frames_.size() < 2) {
        throw std::runtime_error("Computation of animation duration requires at least two frames");
    }
    return frame_time_ * float(transformed_frames_.size() - 1);
}
