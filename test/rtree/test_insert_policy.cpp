/* -*- Mode: C++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

// SPDX-FileCopyrightText: 2026 Kohei Yoshida
//
// SPDX-License-Identifier: MIT

#include "test_global.hpp" // This must be the first header to be included.
#include "test_global_rtree.hpp"

#include <iostream>
#include <set>

using mdds::rtree;
using mdds::rt::insertion_policy_type;

namespace {

struct area_policy_trait_2d : tiny_trait_2d
{
    constexpr static insertion_policy_type insertion_policy = insertion_policy_type::area_enlargement;
};

struct overlap_policy_trait_2d : tiny_trait_2d
{
    constexpr static insertion_policy_type insertion_policy = insertion_policy_type::overlap_enlargement;
};

/**
 * This traits type does not derive from the default traits, and does not
 * specify the insertion policy.
 */
struct no_policy_trait
{
};

// A traits type that does not specify the policy gets the default one.
static_assert(
    mdds::detail::rtree::get_insertion_policy<no_policy_trait>() == mdds::rt::default_traits::insertion_policy);

/**
 * The order of the child nodes in a directory node is not guaranteed.  The
 * extents are stored in a set so that it does not affect the checks.
 */
template<typename TreeT>
struct extent_less
{
    using extent_type = typename TreeT::extent_type;

    bool operator()(const extent_type& left, const extent_type& right) const
    {
        if (left.start.d[0] != right.start.d[0])
            return left.start.d[0] < right.start.d[0];

        if (left.start.d[1] != right.start.d[1])
            return left.start.d[1] < right.start.d[1];

        if (left.end.d[0] != right.end.d[0])
            return left.end.d[0] < right.end.d[0];

        return left.end.d[1] < right.end.d[1];
    }
};

template<typename TreeT>
using extent_set_type = std::multiset<typename TreeT::extent_type, extent_less<TreeT>>;

template<typename TreeT>
extent_set_type<TreeT> get_leaf_directory_extents(const TreeT& tree)
{
    extent_set_type<TreeT> extents;

    tree.walk([&](const typename TreeT::node_properties& np) {
        if (np.type == TreeT::node_type::directory_leaf)
            extents.insert(np.extent);
    });

    return extents;
}

/**
 * Build a tree with two leaf directory nodes.  The first one is a small node
 * on the left side, and the second one is a tall and thin node on the right
 * side.  Each test then inserts a new value on the right side of the second
 * node.  The figure is not to scale.
 *
 *    y
 *   10 |             +---+
 *      |             |   |
 *    5 |  +---+      |   |
 *      |  | 1 |      | 2 |    +---+
 *    0 |  +---+      |   |    +---+ new value
 *      |             |   |
 *  -10 |             +---+
 *      +--+---+------+---+----+---+-- x
 *         0   1      6   7    9   10
 */
template<typename TreeT>
void insert_initial_values(TreeT& tree)
{
    using extent_type = typename TreeT::extent_type;

    // These values end up under the first leaf directory node.
    tree.insert({{0, 0}, {1, 1}}, 0);
    tree.insert({{0, 2}, {1, 3}}, 1);
    tree.insert({{0, 4}, {1, 5}}, 2);

    // These values end up under the second leaf directory node.
    tree.insert({{6, -10}, {7, -9}}, 3);
    tree.insert({{6, 0}, {7, 1}}, 4);
    tree.insert({{6, 9}, {7, 10}}, 5);

    // Print the tree, to show its state in case a check below fails.
    std::cout << tree.export_tree(TreeT::export_tree_type::formatted_node_properties) << std::endl;

    auto extents = get_leaf_directory_extents(tree);
    TEST_ASSERT(extents.size() == 2);
    TEST_ASSERT(extents.count(extent_type({0, 0}, {1, 5})) == 1);
    TEST_ASSERT(extents.count(extent_type({6, -10}, {7, 10})) == 1);
}

} // namespace

void rtree_test_insert_policy_area_enlargement()
{
    MDDS_TEST_FUNC_SCOPE;

    using rt_type = rtree<int, int, area_policy_trait_2d>;
    using extent_type = rt_type::extent_type;

    rt_type tree;
    insert_initial_values(tree);

    // This value is on the right side of the second node.  The first node
    // needs an area enlargement of 45 to include it, and the second node
    // needs 60.  The first node gets picked, and it now overlaps with the
    // second node.
    tree.insert({{9, 0}, {10, 1}}, 6);

    // Print the tree, to show its state in case a check below fails.
    std::cout << tree.export_tree(rt_type::export_tree_type::formatted_node_properties) << std::endl;

    auto extents = get_leaf_directory_extents(tree);
    TEST_ASSERT(extents.size() == 2);
    TEST_ASSERT(extents.count(extent_type({0, 0}, {10, 5})) == 1);
    TEST_ASSERT(extents.count(extent_type({6, -10}, {7, 10})) == 1);

    tree.check_integrity(rt_type::integrity_check_properties{});
}

void rtree_test_insert_policy_overlap_enlargement()
{
    MDDS_TEST_FUNC_SCOPE;

    using rt_type = rtree<int, int, overlap_policy_trait_2d>;
    using extent_type = rt_type::extent_type;

    rt_type tree;
    insert_initial_values(tree);

    // The first node would overlap with the second node by 5 if it included
    // this value.  The second node can include it without overlapping with
    // the first node, so the second node gets picked even though it needs a
    // larger area enlargement.
    tree.insert({{9, 0}, {10, 1}}, 6);

    // Print the tree, to show its state in case a check below fails.
    std::cout << tree.export_tree(rt_type::export_tree_type::formatted_node_properties) << std::endl;

    auto extents = get_leaf_directory_extents(tree);
    TEST_ASSERT(extents.size() == 2);
    TEST_ASSERT(extents.count(extent_type({0, 0}, {1, 5})) == 1);
    TEST_ASSERT(extents.count(extent_type({6, -10}, {10, 10})) == 1);

    tree.check_integrity(rt_type::integrity_check_properties{});
}

/* vim:set shiftwidth=4 softtabstop=4 expandtab: */
