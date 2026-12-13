#pragma once
#include <cstddef>
#include <vector>

namespace Mlib {

template <typename TBvh, typename TPayload, typename TBakeFunc>
void collect_and_bake(
    const TBvh& node,
    size_t max_elements,
    std::vector<TPayload>& scratch_buffer,
    TBakeFunc&& bake)
{
    node.visit_all([&](const auto& entry) {
        if (scratch_buffer.size() == max_elements) {
            bake(scratch_buffer);
            scratch_buffer.clear();
        }
        scratch_buffer.push_back(entry.payload());
        return true;
    });
    if (!scratch_buffer.empty()) {
        bake(scratch_buffer);
    }
}

template <typename TBvh, typename TPayload, typename TBakeFunc>
size_t extract_subtrees(
    const TBvh& node,
    size_t max_elements,
    std::vector<TPayload>& scratch_buffer,
    TBakeFunc&& bake)
{
    if (node.empty()) {
        return 0;
    }

    // Determine size of all unbaked children in O(N) (baked children return 0).
    std::vector<std::pair<const TBvh*, size_t>> unbaked_children;
    unbaked_children.reserve(node.children().size());
    size_t total_size = node.data().size();

    for (const auto& child : node.children().iterable()) {
        size_t c_size = extract_subtrees(
            child->second, max_elements, scratch_buffer, bake);
        if (c_size > 0) {
            unbaked_children.emplace_back(&child->second, c_size);
            total_size += c_size;
        }
    }

    // If the tree does not fit into the budget, do nothing and return the size.
    // This ensures that clusters contain only neighboring nodes.
    if (total_size <= max_elements) {
        return total_size;
    }

    // Budget exceeded => bake data, and all unbaked children.
    if (!node.data().empty()) {
        collect_and_bake(node, max_elements, scratch_buffer, bake);
    }
    for (const auto& [child_ptr, _] : unbaked_children) {
        scratch_buffer.clear();
        child_ptr->visit_all([&](const auto& entry) {
            scratch_buffer.push_back(entry.payload());
            return true;
        });
        if (!scratch_buffer.empty()) {
            bake(scratch_buffer);
        }
    }

    // Return 0, because this node and everything below it is processed.
    return 0;
}

template <typename TPayload, typename TBvh, typename TBakeFunc>
void cluster_bvh(
    const TBvh& bvh,
    size_t max_elements,
    TBakeFunc&& bake)
{
    std::vector<TPayload> scratch_buffer;
    scratch_buffer.reserve(max_elements);

    // If the complete BVH is <= max_elements, this returns > 0 => bake complete BVH.
    if (extract_subtrees(bvh, max_elements, scratch_buffer, bake) > 0) {
        collect_and_bake(bvh, max_elements, scratch_buffer, bake);
    }
}

}
