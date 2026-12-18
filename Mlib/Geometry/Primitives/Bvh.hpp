#pragma once
#include <Mlib/Geometry/Primitives/Bvh_Fwd.hpp>
#include <Mlib/Geometry/Primitives/Intersects.hpp>
#include <Mlib/List_Of_Pairs/List_Of_Pair_Adapters.hpp>
#include <Mlib/List_Of_Pairs/Thread_Safe_List_Of_Shared_Pairs.hpp>
#include <Mlib/Math/Fixed_Math.hpp>
#include <Mlib/Math/Funpack.hpp>
#include <Mlib/Math/Pow.hpp>
#include <Mlib/Memory/Integral_To_Float.hpp>
#include <Mlib/Misc/Pragma_Gcc.hpp>
#include <algorithm>
#include <cstdint>
#include <iomanip>
#include <list>
#include <optional>
#include <ostream>
#include <type_traits>
#include <variant>
#include <vector>

PRAGMA_GCC_O3_BEGIN

namespace Mlib {

template <class TSize>
class Svg;

struct BvhPrintingOptions {
    bool level = true;
    bool aabb = true;
    bool data = true;
    bool children = true;
};

enum class BvhDataRadiusType {
    ZERO,
    NONZERO
};

template <class TPosition, size_t tndim, class TBvh, BvhThreadSafety thread_safety>
struct BvhChildren {};

template <class TPosition, size_t tndim, class TBvh>
struct BvhChildren<TPosition, tndim, TBvh, BvhThreadSafety::NOT_THREAD_SAFE> {
    using type = ListOfPairAdapters<AxisAlignedBoundingBox<TPosition, tndim>, TBvh>;
};

template <class TPosition, size_t tndim, class TBvh>
struct BvhChildren<TPosition, tndim, TBvh, BvhThreadSafety::THREAD_SAFE> {
    using type = ThreadSafeListOfSharedPairs<AxisAlignedBoundingBox<TPosition, tndim>, TBvh>;
};

/**
 * Bounding volume hierarchy
 */
template <class TPosition, size_t tndim, class TData, BvhThreadSafety thread_safety>
class GenericBvh {
public:
    using TChildren = BvhChildren<TPosition, tndim, GenericBvh, thread_safety>::type;

    GenericBvh(const FixedArray<TPosition, tndim>& max_size, size_t level)
        : max_size_{max_size}
        , level_{level}
    {
        if (level > 32) {
            throw std::runtime_error("Too many BVH levels");
        }
    }

    decltype(auto) insert(const auto& aabb, const auto& payload) {
        return insert(AabbAndPayload{aabb, payload});
    }

    decltype(auto) insert(const auto& transformation, const auto& aabb, const auto& payload) {
        return insert(TransformedAabbAndPayload{transformation, aabb, payload});
    }

    decltype(auto) insert(const auto& entry) {
        if (level_ == 0) {
            return data_.add(entry);
        }
        using F = funpack_t<TPosition>;
        auto iscale = (uint32_t)1 << (level_ - 1);
        auto max_size_children = max_size_ * integral_to_float<F>(iscale);
        if (any(diagonal_sizes(entry.primitive()) > max_size_children)) {
            return data_.add(entry);
        }
        for (auto& c : children_.iterable()) {
            AxisAlignedBoundingBox<TPosition, tndim> bb = c->first;
            bb.extend(entry.primitive());
            // if (all(bb.size() <= TPosition(level_) * max_size_)) {
            if (all(bb.size() <= max_size_children)) {
                c->first = bb;
                return c->second.insert(entry);
            }
        }
        return children_.emplace_back(Mlib::aabb(entry.primitive()), GenericBvh{max_size_, level_ - 1})->second.insert(entry);
    }

    AxisAlignedBoundingBox<TPosition, tndim> move_a_little() {
        auto result = AxisAlignedBoundingBox<TPosition, tndim>::empty();
        for (auto& c : children_.iterable()) {
            c->first = c->second.move();
            result.extend(c->first);
        }
        result.extend(data_aabb());
        return result;
    }

    void move_a_lot() {
        *this = repackaged(max_size_, level_);
    }

    void clear() {
        data_.clear();
        children_.clear();
    }

    size_t size() const {
        size_t result = data_.size();
        for (const auto& c : children_.iterable()) {
            result += c->second.size();
        }
        return result;
    }

    size_t layer_size() const {
        return data_.size() + children_.size();
    }

    bool empty() const {
        return data_.empty() && children_.empty();
    }

    template <class... TVisitors>
    bool visit_data(const auto& aabb, TVisitors... visitors) const {
        if (!data_.visit(aabb, visitors...)) {
            return false;
        }
        return true;
    }

    template <class... TVisitors>
    bool visit(const auto& aabb, TVisitors... visitors) const {
        if (!data_.visit(aabb, visitors...)) {
            return false;
        }
        for (const auto& c : children_.iterable()) {
            if (intersects(c->first, aabb)) {
                if (!c->second.visit(aabb, visitors...)) {
                    return false;
                }
            }
        }
        return true;
    }

    template <class... TVisitors>
    bool visit_pairs(const auto& aabb, TVisitors... visitors) const {
        if (!data_.visit_pairs(aabb, visitors...)) {
            return false;
        }
        for (const auto& c : children_.iterable()) {
            if (intersects(c->first, aabb)) {
                if (!c->second.visit_pairs(aabb, visitors...)) {
                    return false;
                }
            }
        }
        return true;
    }

    AxisAlignedBoundingBox<TPosition, tndim> data_aabb() const {
        auto result = AxisAlignedBoundingBox<TPosition, tndim>::empty();
        data_.visit_all([&](const auto& d, const auto&... x){
            result.extend(d.primitive());
            return true;
        });
        return result;
    }

    AxisAlignedBoundingBox<TPosition, tndim> aabb() const {
        auto result = AxisAlignedBoundingBox<TPosition, tndim>::empty();
        data_.visit_all([&](const auto& d, const auto&... x){
            result.extend(d.primitive());
            return true;
        });
        for (const auto& c : children_.iterable()) {
            result.extend(c->first);
        }
        return result;
    }

    void print(std::ostream& ostr, const BvhPrintingOptions& opts, size_t rec = 0) const {
        std::string indent(rec, ' ');
        if (opts.level) {
            ostr << indent << "level " << level_ << '\n';
        }
        if (opts.data) {
            ostr << indent << "data " << data_.size() << '\n';
            if (opts.aabb) {
                data_.print(ostr, rec);
            }
        }
        if (opts.children) {
            ostr << indent << "children " << children_.size() << '\n';
            for (const auto& c : children_.iterable()) {
                if (opts.aabb) {
                    c->first.print(ostr, rec + 1);
                    ostr << '\n';
                }
                c->second.print(ostr, opts, rec + 1);
            }
        }
    }

    float search_time(BvhDataRadiusType data_radius_type) const {
        float res = (float)children_.size();
        for (const auto& c : children_.iterable()) {
            if (data_radius_type == BvhDataRadiusType::ZERO) {
                // The following assumptions are made:
                // 1. The query radius is rather small.
                // 2. The children do not overlap.
                res += c->second.search_time(data_radius_type) / (float)children_.size();
            } else if (data_radius_type == BvhDataRadiusType::NONZERO) {
                // The following assumptions are made:
                // 1. The query radius is zero.
                // 2. The centers of the children are typical query points.
                // Under these assumptions, compute the probability of having
                // to traverse the child "c".
                size_t nintersections = 0;
                for (const auto& other : children_.iterable()) {
                    if (c->first.contains(other->first.center())) {
                        ++nintersections;
                    }
                }
                res += c->second.search_time(data_radius_type) * (float)nintersections / (float)children_.size();
            }
        }
        res += (float)data_.size();
        return res;
    }

    template <class... TVisitors>
    bool visit_all(TVisitors... visitors) const {
        if (!data_.visit_all(visitors...)) {
            return false;
        }
        for (const auto& c : children_.iterable()) {
            if (!c->second.visit_all(visitors...)) {
                return false;
            }
        }
        return true;
    }

    void modify_bottom_up(
        const auto& node_visitor,
        const auto& leaf_visitor)
    {
        for (auto& c : children_.iterable()) {
            c->second.modify_bottom_up(node_visitor, leaf_visitor);
        }
        node_visitor(children_);
        leaf_visitor(data_);
    }

    bool visit_bvhs(const auto& visitor) const {
        if (!visitor(*this)) {
            return false;
        }
        for (const auto &c : children_.iterable()) {
            if (!c->second.visit_bvhs(visitor)) {
                return false;
            }
        }
        return true;
    }

    template <class TPayload>
    auto min_distance(
        const FixedArray<TPosition, tndim>& p,
        const TPosition& max_distance,
        const auto& compute_distance,
        const TPayload** nearest_payload = nullptr) const
    {
        using TDistance = decltype(compute_distance(*(TPayload*)nullptr));
        auto max_dist = (TDistance)max_distance;
        std::optional<TDistance> min_distance;
        visit(AxisAlignedBoundingBox<TPosition, tndim>::from_center_and_radius(p, max_distance),
            [&](const TPayload& payload)
            {
                TDistance dist = compute_distance(payload);
                if (dist > max_dist) {
                    return true;
                }
                if (min_distance.has_value() && (dist >= *min_distance)) {
                    return true;
                }
                min_distance = dist;
                if (nearest_payload != nullptr) {
                    *nearest_payload = &payload;
                }
                return true;
            });
        return min_distance;
    }

    template <class TPayload>
    std::vector<std::pair<TPosition, const TPayload*>> min_distances(
        size_t k,
        const FixedArray<TPosition, tndim>& p,
        const TPosition& max_distance,
        const auto& compute_distance) const
    {
        auto large = std::numeric_limits<TPosition>::max();
        std::vector<std::pair<TPosition, const TPayload*>> result(k);
        std::fill(result.begin(), result.end(), std::make_pair(large, nullptr));
        auto predicate = [](const auto& a, const auto& b){return a.first < b.first;};
        visit(AxisAlignedBoundingBox<TPosition, tndim>::from_center_and_radius(p, max_distance),
            [&result, &compute_distance, &predicate](const TPayload& payload)
        {
            TPosition dist = compute_distance(payload);
            if (dist < result.back().first) {
                result.resize(result.size() - 1);
                // From: https://stackoverflow.com/questions/15843525/how-do-you-insert-the-value-in-a-sorted-vector
                result.insert( 
                    std::upper_bound(
                        result.begin(),
                        result.end(),
                        std::make_pair(dist, &payload),
                        predicate),
                    std::make_pair(dist, &payload));
            }
            return true;
        });
        auto last = std::lower_bound(result.begin(), result.end(), std::make_pair(large, nullptr), predicate);
        result.resize(size_t(last - result.begin()));
        return result;
    }

    bool has_neighbor(
        const FixedArray<TPosition, tndim>& p,
        const TPosition& max_distance,
        const auto& compute_distance) const
    {
        return !visit(
            AxisAlignedBoundingBox<TPosition, tndim>::from_center_and_radius(p, max_distance),
            [&max_distance, &compute_distance](const auto& payload) {
                return compute_distance(payload) > max_distance;
            });
    }

    bool has_neighbor2(
        const FixedArray<TPosition, tndim>& p,
        const TPosition& max_distance,
        const auto& compute_distance_squared) const
    {
        return !visit(
            AxisAlignedBoundingBox<TPosition, tndim>::from_center_and_radius(p, max_distance),
            [max_distance2=squared(max_distance), &compute_distance_squared]
            (const auto& payload) {
                return compute_distance_squared(payload) > max_distance2;
            });
    }

    GenericBvh repackaged(const FixedArray<TPosition, tndim>& max_size, size_t level) const
    {
        GenericBvh result{ max_size, level };
        fill(result);
        return result;
    }

    void fill(GenericBvh& other) const
    {
        data_.fill(other);
        for (const auto& c : children_.iterable()) {
            c->second.fill(other);
        }
    }

    void optimize_search_time(BvhDataRadiusType data_radius_type, std::ostream& ostr) const {
        if (empty()) {
            return;
        }
        size_t sz = size();
        for (float max_size_fac = 0.5f; max_size_fac < 10.f; max_size_fac *= 2.f) {
            for (size_t level = 0; level < 20; ++level) {
                std::cout << "Max size fac: " << std::setw(5) << max_size_fac;
                std::cout << " Level: " << std::setw(5) << level;
                std::cout << " Speedup: " <<
                    std::setw(10) <<
                    ((float)sz / repackaged(max_size_ * max_size_fac, level).search_time(data_radius_type) - 1) <<
                    '\n';
            }
        }
    }

    template <class TSize>
    void plot_bvh(
        const FixedArray<TPosition, tndim>& origin,
        Svg<TSize>& svg,
        size_t axis0,
        size_t axis1,
        const TPosition& stroke_width = (TPosition)0.05) const
    {
        static_assert(tndim >= 2);
        auto plot_aabb_raw = [&](const AxisAlignedBoundingBox<TPosition, tndim>& aabb) {
            FixedArray<TPosition, tndim> a = aabb.min - origin;
            FixedArray<TPosition, tndim> b = aabb.max - origin;
            // svg.template draw_path<TPosition>(
            //     { a(axis0), b(axis0), b(axis0), a(axis0), a(axis0) },
            //     { a(axis1), a(axis1), b(axis1), b(axis1), a(axis1) },
            //     stroke_width);
            svg.template draw_rectangle<TPosition>(
                a(axis0), a(axis1), b(axis0), b(axis1),
                stroke_width);
        };
        auto plot_aabb = [&](const AxisAlignedBoundingBox<TPosition, tndim>& aabb) {
            if (all(aabb.min == aabb.max)) {
                plot_aabb_raw(AxisAlignedBoundingBox<TPosition, tndim>::from_center_and_radius(aabb.min, stroke_width));
            } else {
                plot_aabb_raw(aabb);
            }
        };
        data_.visit_all([&](const auto& d, const auto&... x){
            plot_aabb(Mlib::aabb(d.primitive()));
            return true;
        });
        for (const auto& c : children_.iterable()) {
            plot_aabb(c->first);
            c->second.plot_bvh(origin, svg, axis0, axis1, stroke_width);
        }
    }

    template <class TSize>
    void plot_svg(const std::string& filename, size_t axis0, size_t axis1) const {
        std::ofstream ofs{ filename };
        auto sz = aabb().template casted<TSize>().size();
        Svg<TSize> svg{ ofs, sz(axis0), sz(axis1) };
        plot_bvh(aabb().min, svg, axis0, axis1);
        svg.finish();
        ofs.flush();
        if (ofs.fail()) {
            throw std::runtime_error("Could not write to file \"" + filename + '"');
        }
    }

    const TData& data() const
    {
        return data_;
    }

    const TChildren& children() const
    {
        return children_;
    }
private:
    FixedArray<TPosition, tndim> max_size_;
    size_t level_;
    TData data_;
    TChildren children_;
};

template <class TPosition, size_t tndim, class TData>
std::ostream& operator << (std::ostream& ostr, const GenericBvh<TPosition, tndim, TData>& bvh) {
    bvh.print(ostr, BvhPrintingOptions{});
    return ostr;
}

template <class TPosition, size_t tndim, class TPayload>
class AabbAndPayload {
public:
    AabbAndPayload(
        const AxisAlignedBoundingBox<TPosition, tndim>& aabb,
        const TPayload& payload)
        : aabb_{ aabb }
        , payload_{ payload }
    {}
    inline const auto& primitive() const {
        return aabb_;
    }
    inline const auto& payload() const {
        return payload_;
    }
    inline auto& payload() {
        return payload_;
    }
    inline bool intersects(const auto& other) const {
        return Mlib::intersects(aabb_, other);
    }
    bool operator == (const AabbAndPayload& other) const {
        return (aabb_ == other.aabb_) &&
               (payload_ == other.payload_);
    }
private:
    AxisAlignedBoundingBox<TPosition, tndim> aabb_;
    TPayload payload_;
};

template <class TInner, class TOuter, size_t tndim, class TPayload>
class TransformedAabbAndPayload {
public:
    TransformedAabbAndPayload(
        const TransformedAabb<TInner, TOuter, tndim>& taabb,
        const TPayload& payload)
        : outer_aabb_{ taabb.outer_aabb() }
        , taabb_{ taabb }
        , payload_{ payload }
    {}
    TransformedAabbAndPayload(
        const TransformationMatrix<TInner, TOuter, tndim>& transformation,
        const AxisAlignedBoundingBox<TInner, tndim>& aabb,
        const TPayload& payload)
        : TransformedAabbAndPayload{
            TransformedAabb<TInner, TOuter, tndim>::from_model(transformation, aabb),
            payload}
    {}
    inline const auto& primitive() const {
        return outer_aabb_;
    }
    inline const auto& payload() const {
        return payload_;
    }
    inline auto& payload() {
        return payload_;
    }
    inline bool intersects(const auto& other) const {
        return Mlib::intersects(other, outer_aabb_) &&
               Mlib::intersects(other, taabb_);
    }
    bool operator == (const TransformedAabbAndPayload& other) const {
        return (taabb_ == other.taabb_) &&
               (payload_ == other.payload_);
    }
private:
    AxisAlignedBoundingBox<TOuter, tndim> outer_aabb_;
    TransformedAabb<TInner, TOuter, tndim> taabb_;
    TPayload payload_;
};

template <class TPosition, size_t tndim>
class PointWithoutPayload {
public:
    PointWithoutPayload(const FixedArray<TPosition, tndim>& point)
        : point_{ point }
    {}
    inline auto primitive() const {
        return point_;
    }
    inline const auto& payload() const {
        return point_;
    }
    inline bool intersects(const auto& other) const {
        return Mlib::intersects(other, point_);
    }
    bool operator == (const PointWithoutPayload& other) const {
        return all(point_ == other.point_);
    }
private:
    FixedArray<TPosition, tndim> point_;
};

template <class TPosition, size_t tndim, class TPayload>
class PointAndPayload {
public:
    PointAndPayload(
        const FixedArray<TPosition, tndim>& point,
        const TPayload& payload)
        : point_{ point }
    {}
    inline const auto& primitive() const {
        return point_;
    }
    inline const auto& payload() const {
        return payload_;
    }
    inline bool intersects(const auto& other) const {
        return Mlib::intersects(other, point_);
    }
    bool operator == (const PointAndPayload& other) const {
        return all(point_ == other.point_);
    }
private:
    FixedArray<TPosition, tndim> point_;
    TPayload payload_;
};

template <class TContainer>
class PayloadContainer {
public:
    template <class... TArgs>
    auto& add(TArgs&&... args) {
        return data_.emplace_back(std::forward<TArgs>(args)...);
    }
    void fill(auto& container) const {
        for (const auto& d : data_) {
            container.insert(d);
        }
    }
    bool visit(const auto& aabb, const auto& visitor) const {
        for (const auto& d : data_) {
            if (d.intersects(aabb)) {
                if (!visitor(d.payload())) {
                    return false;
                }
            }
        }
        return true;
    }
    bool visit_pairs(const auto& aabb, const auto& visitor) const {
        for (const auto& d : data_) {
            if (d.intersects(aabb)) {
                if (!visitor(d)) {
                    return false;
                }
            }
        }
        return true;
    }
    bool visit_all(const auto& visitor) const {
        for (const auto& d : data_) {
            if (!visitor(d)) {
                return false;
            }
        }
        return true;
    }
    void print(std::ostream& ostr, size_t rec = 0) const {
        for (const auto& d : data_) {
            Mlib::print(d.primitive(), ostr, rec + 1);
            ostr << '\n';
        }
    }
    bool empty() const {
        return data_.empty();
    }
    size_t size() const {
        return data_.size();
    }
    void clear() {
        data_.clear();
    }
private:
    TContainer data_;
};

template <class TPosition, size_t tndim, class TSmallContainer, class TLargeContainer>
class CompressedPayloadContainer {
public:
    void add(const auto& d) {
        if (empty()) {
            reference_point_ = center(d.primitive());
        }
        auto cd = compress(d, reference_point_);
        auto ucd = decompress(cd, reference_point_);
        if (ucd == d) {
            small_data_.emplace_back(cd);
        } else {
            large_data_.emplace_back(d);
        }
    }
    void fill(auto& container) const {
        for (const auto& d : small_data_) {
            container.insert(decompress(d, reference_point_));
        }
        for (const auto& d : large_data_) {
            container.insert(d);
        }
    }
    bool visit(const auto& aabb, const auto& visitor) const {
        for (const auto& d : small_data_) {
            auto ud = decompress(d, reference_point_);
            if (ud.intersects(aabb)) {
                if (!visitor(ud.payload())) {
                    return false;
                }
            }
        }
        for (const auto& d : large_data_) {
            if (d.intersects(aabb)) {
                if (!visitor(d.payload())) {
                    return false;
                }
            }
        }
        return true;
    }
    bool visit_all(const auto& visitor) const {
        for (const auto& d : small_data_) {
            if (!visitor(decompress(d,  reference_point_))) {
                return false;
            }
        }
        for (const auto& d : large_data_) {
            if (!visitor(d)) {
                return false;
            }
        }
        return true;
    }
    bool visit_pairs(const auto& aabb, const auto& visitor) const {
        for (const auto& d : small_data_) {
            auto ud = decompress(d, reference_point_);
            if (ud.intersects(aabb)) {
                if (!visitor(ud)) {
                    return false;
                }
            }
        }
        for (const auto& d : large_data_) {
            if (d.intersects(aabb)) {
                if (!visitor(d)) {
                    return false;
                }
            }
        }
        return true;
    }
    void print(std::ostream& ostr, size_t rec = 0) const {
        for (const auto& d : small_data_) {
            decompress(d, reference_point_).aabb().print(ostr, rec + 1);
            ostr << '\n';
        }
        for (const auto& d : large_data_) {
            d.aabb().print(ostr, rec + 1);
            ostr << '\n';
        }
    }
    bool empty() const {
        return small_data_.empty() && large_data_.empty();
    }
    size_t size() const {
        return small_data_.size() + large_data_.size();
    }
    size_t small_size() const {
        return small_data_.size();
    }
    size_t large_size() const {
        return large_data_.size();
    }
    void clear() {
        small_data_.clear();
        large_data_.clear();
    }
private:
    FixedArray<TPosition, tndim> reference_point_ = uninitialized;
    TSmallContainer small_data_;
    TLargeContainer large_data_;
};

}

PRAGMA_GCC_O3_END
