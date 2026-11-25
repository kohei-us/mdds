/* -*- Mode: C++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

// SPDX-FileCopyrightText: 2026 Kohei Yoshida
//
// SPDX-License-Identifier: MIT

#include "test_global.hpp" // This must be the first header to be included.
#include "test_global_rtree.hpp"

#include <set>

using mdds::rtree;

void rtree_test_insert_choose_subtree()
{
    MDDS_TEST_FUNC_SCOPE;

    using rt_type = rtree<int, int, tiny_trait_2d>;
    using extent_type = rt_type::extent_type;

    rt_type::integrity_check_properties check_props;
    check_props.throw_on_first_error = true;

    rt_type tree;

    // Insert nine clusters of three values each.  The clusters are 100 apart
    // from one another in each dimension.
    int value = 0;

    for (int cx = 0; cx < 3; ++cx)
    {
        for (int cy = 0; cy < 3; ++cy)
        {
            int x = cx * 100;
            int y = cy * 100;

            tree.insert({{x, y}, {x + 1, y + 1}}, value++);
            tree.insert({{x + 2, y}, {x + 3, y + 1}}, value++);
            tree.insert({{x, y + 2}, {x + 1, y + 3}}, value++);
        }
    }

    // This value is within the extent of the first child node of the root
    // node, and outside the extents of the other two.  It must not enlarge
    // any directory node.
    tree.insert({{150, 1}, {151, 2}}, value++);

    TEST_ASSERT(tree.size() == 28);
    tree.check_integrity(check_props);

    // The order of the child nodes in a directory node is not guaranteed.
    // Store the extents in sets so that it does not affect the checks below.
    auto extent_less = [](const extent_type& left, const extent_type& right) -> bool {
        if (left.start.d[0] != right.start.d[0])
            return left.start.d[0] < right.start.d[0];

        if (left.start.d[1] != right.start.d[1])
            return left.start.d[1] < right.start.d[1];

        if (left.end.d[0] != right.end.d[0])
            return left.end.d[0] < right.end.d[0];

        return left.end.d[1] < right.end.d[1];
    };

    using extent_set_type = std::multiset<extent_type, decltype(extent_less)>;

    extent_set_type nonleaf_extents;
    extent_set_type leaf_extents;

    tree.walk([&](const rt_type::node_properties& np) {
        switch (np.type)
        {
            case rt_type::node_type::directory_nonleaf:
                nonleaf_extents.insert(np.extent);
                break;
            case rt_type::node_type::directory_leaf:
                leaf_extents.insert(np.extent);
                break;
            default:;
        }
    });

    // The root node and its three child nodes.
    TEST_ASSERT(nonleaf_extents.size() == 4);
    TEST_ASSERT(nonleaf_extents.count(extent_type({0, 0}, {203, 203})) == 1);
    TEST_ASSERT(nonleaf_extents.count(extent_type({0, 0}, {203, 3})) == 1);
    TEST_ASSERT(nonleaf_extents.count(extent_type({0, 2}, {1, 203})) == 1);
    TEST_ASSERT(nonleaf_extents.count(extent_type({2, 100}, {203, 203})) == 1);

    TEST_ASSERT(leaf_extents.size() == 9);
    TEST_ASSERT(leaf_extents.count(extent_type({0, 0}, {3, 1})) == 1);
    TEST_ASSERT(leaf_extents.count(extent_type({100, 0}, {101, 3})) == 1);
    TEST_ASSERT(leaf_extents.count(extent_type({102, 0}, {203, 3})) == 1);
    TEST_ASSERT(leaf_extents.count(extent_type({0, 2}, {1, 101})) == 1);
    TEST_ASSERT(leaf_extents.count(extent_type({0, 102}, {1, 203})) == 1);
    TEST_ASSERT(leaf_extents.count(extent_type({2, 100}, {101, 103})) == 1);
    TEST_ASSERT(leaf_extents.count(extent_type({2, 200}, {101, 203})) == 1);
    TEST_ASSERT(leaf_extents.count(extent_type({102, 100}, {203, 103})) == 1);
    TEST_ASSERT(leaf_extents.count(extent_type({102, 200}, {203, 203})) == 1);
}

/* vim:set shiftwidth=4 softtabstop=4 expandtab: */
