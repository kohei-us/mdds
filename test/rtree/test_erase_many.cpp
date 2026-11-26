/* -*- Mode: C++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

// SPDX-FileCopyrightText: 2026 Kohei Yoshida
//
// SPDX-License-Identifier: MIT

#include "test_global.hpp" // This must be the first header to be included.
#include "test_global_rtree.hpp"

using mdds::rtree;

namespace {

struct medium_trait_2d : mdds::rt::default_traits
{
    constexpr static std::size_t dimensions = 2;
    constexpr static std::size_t min_node_size = 4;
    constexpr static std::size_t max_node_size = 10;
    constexpr static std::size_t max_tree_depth = 100;

    constexpr static bool enable_forced_reinsertion = true;
    constexpr static std::size_t reinsertion_size = 3;
};

struct medium_overlap_policy_trait_2d : medium_trait_2d
{
    constexpr static mdds::rt::insertion_policy_type insertion_policy =
        mdds::rt::insertion_policy_type::overlap_enlargement;
};

/**
 * Number of values along each side of the grid.
 */
constexpr int grid_size = 20;

constexpr int value_count = grid_size * grid_size;

/**
 * The values are visited in this stride.  It has no common factor with the
 * number of values, so every value is visited exactly once.
 */
constexpr int stride = 7;

template<typename TreeT>
typename TreeT::extent_type to_extent(int value)
{
    int x = (value / grid_size) * 2;
    int y = (value % grid_size) * 2;
    return {{x, y}, {x + 2, y + 2}};
}

template<typename TreeT>
void check_tree(const TreeT& tree, std::size_t expected_size, bool check_min_node_size)
{
    typename TreeT::integrity_check_properties check_props;
    check_props.throw_on_first_error = true;
    check_props.error_on_min_node_size = check_min_node_size;

    TEST_ASSERT(tree.size() == expected_size);
    tree.check_integrity(check_props);

    // All values must be stored at the same depth.
    auto res = tree.search(tree.extent(), TreeT::search_type::overlap);
    std::size_t n = 0;
    std::size_t depth = 0;

    for (auto it = res.begin(); it != res.end(); ++it, ++n)
    {
        if (n == 0)
            depth = it.depth();

        TEST_ASSERT(it.depth() == depth);
    }

    TEST_ASSERT(n == expected_size);
}

template<typename TreeT>
void erase_value(TreeT& tree, int value)
{
    auto res = tree.search(to_extent<TreeT>(value), TreeT::search_type::match);
    auto it = res.begin();
    TEST_ASSERT(it != res.end());
    TEST_ASSERT(*it == value);
    tree.erase(it);
}

template<typename TraitsT>
void run_erase_all_values(bool bulk_load)
{
    using rt_type = rtree<int, int, TraitsT>;

    rt_type tree;

    if (bulk_load)
    {
        typename rt_type::bulk_loader loader;
        for (int value = 0; value < value_count; ++value)
            loader.insert(to_extent<rt_type>(value), value);

        tree = loader.pack();
    }
    else
    {
        for (int value = 0; value < value_count; ++value)
            tree.insert(to_extent<rt_type>(value), value);
    }

    // The bulk loader does not guarantee the minimum node size.
    bool check_min_node_size = !bulk_load;
    check_tree(tree, value_count, check_min_node_size);

    for (int i = 0; i < value_count; ++i)
    {
        int value = (i * stride) % value_count;
        erase_value(tree, value);
        check_tree(tree, value_count - i - 1, check_min_node_size);
    }

    TEST_ASSERT(tree.empty());
}

template<typename TraitsT>
void run_erase_and_reinsert()
{
    using rt_type = rtree<int, int, TraitsT>;

    rt_type tree;

    for (int value = 0; value < value_count; ++value)
        tree.insert(to_extent<rt_type>(value), value);

    check_tree(tree, value_count, true);

    // Shrink the tree to a few values then grow it back, three times over.
    // The depth of the tree decreases and increases each time.
    const int erase_count = value_count - 3;

    for (int round = 0; round < 3; ++round)
    {
        for (int i = 0; i < erase_count; ++i)
        {
            int value = (i * stride) % value_count;
            erase_value(tree, value);
            check_tree(tree, value_count - i - 1, true);
        }

        for (int i = 0; i < erase_count; ++i)
        {
            int value = (i * stride) % value_count;
            tree.insert(to_extent<rt_type>(value), value);
            check_tree(tree, value_count - erase_count + i + 1, true);
        }
    }
}

} // namespace

void rtree_test_erase_all_values()
{
    MDDS_TEST_FUNC_SCOPE;

    run_erase_all_values<tiny_trait_2d>(false);
    run_erase_all_values<tiny_trait_2d_forced_reinsertion>(false);
    run_erase_all_values<medium_trait_2d>(false);
    run_erase_all_values<medium_overlap_policy_trait_2d>(false);
    run_erase_all_values<mdds::rt::default_traits>(false);
}

void rtree_test_erase_all_values_bulk_loaded()
{
    MDDS_TEST_FUNC_SCOPE;

    run_erase_all_values<tiny_trait_2d>(true);
    run_erase_all_values<tiny_trait_2d_forced_reinsertion>(true);
    run_erase_all_values<medium_trait_2d>(true);
    run_erase_all_values<medium_overlap_policy_trait_2d>(true);
    run_erase_all_values<mdds::rt::default_traits>(true);
}

void rtree_test_erase_and_reinsert()
{
    MDDS_TEST_FUNC_SCOPE;

    run_erase_and_reinsert<tiny_trait_2d>();
    run_erase_and_reinsert<tiny_trait_2d_forced_reinsertion>();
    run_erase_and_reinsert<medium_trait_2d>();
    run_erase_and_reinsert<medium_overlap_policy_trait_2d>();
    run_erase_and_reinsert<mdds::rt::default_traits>();
}

/* vim:set shiftwidth=4 softtabstop=4 expandtab: */
