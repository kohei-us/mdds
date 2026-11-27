/* -*- Mode: C++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

// SPDX-FileCopyrightText: 2026 Kohei Yoshida
//
// SPDX-License-Identifier: MIT

#include "test_global.hpp" // This must be the first header to be included.
#include "mdds/leaf_node_pool.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <set>
#include <vector>

namespace {

struct test_node
{
    int key = 0;

    /** It shares the ownership of an object, which shows when it is released. */
    std::shared_ptr<int> value;

    test_node* next = nullptr;
};

using pool_type = mdds::st::detail::leaf_node_pool<test_node>;

void test_create_destroy()
{
    MDDS_TEST_FUNC_SCOPE;

    // An empty pool has not allocated a chunk.
    pool_type pool;
    TEST_ASSERT(pool.size() == 0);
    TEST_ASSERT(pool.chunk_count() == 0);

    test_node* p1 = pool.create();
    test_node* p2 = pool.create();
    TEST_ASSERT(p1 != p2);
    TEST_ASSERT(pool.size() == 2);

    // A new node is in its default-constructed state.
    TEST_ASSERT(p1->key == 0);
    TEST_ASSERT(!p1->value);
    TEST_ASSERT(!p1->next);
    TEST_ASSERT(p2->key == 0);
    TEST_ASSERT(!p2->value);
    TEST_ASSERT(!p2->next);

    p1->key = 10;
    p2->key = 20;

    pool.destroy(p1);
    TEST_ASSERT(pool.size() == 1);
    TEST_ASSERT(p2->key == 20);

    pool.destroy(p2);
    TEST_ASSERT(pool.size() == 0);

    // The pool keeps its chunks when no node is in use.
    TEST_ASSERT(pool.chunk_count() > 0);
}

void test_chunk_growth()
{
    MDDS_TEST_FUNC_SCOPE;

    pool_type pool;
    std::size_t capacity = pool_type::first_chunk_capacity;

    for (std::size_t chunks = 1; chunks <= 12; ++chunks)
    {
        // The first node needs a new chunk, and the rest fit in that chunk.
        for (std::size_t i = 0; i < capacity; ++i)
        {
            pool.create();
            TEST_ASSERT(pool.chunk_count() == chunks);
        }

        // The next chunk has twice the capacity, up to the limit.
        capacity = std::min(capacity * 2, pool_type::max_chunk_capacity);
    }
}

void test_reuse()
{
    MDDS_TEST_FUNC_SCOPE;

    pool_type pool;

    test_node* p1 = pool.create();
    test_node* p2 = pool.create();
    test_node* p3 = pool.create();
    p1->key = 1;
    p2->key = 2;
    p3->key = 3;
    p1->next = p2;
    p2->next = p3;

    // Take the 2nd node out of the list, then release it.  It still points
    // to the 3rd node at this point.
    p1->next = p3;
    pool.destroy(p2);
    TEST_ASSERT(pool.size() == 2);

    // The released node is used again, in its default-constructed state.
    test_node* p4 = pool.create();
    TEST_ASSERT(p4 == p2);
    TEST_ASSERT(p4->key == 0);
    TEST_ASSERT(!p4->next);
    TEST_ASSERT(pool.size() == 3);

    // The other nodes are not affected.
    TEST_ASSERT(p1->key == 1);
    TEST_ASSERT(p1->next == p3);
    TEST_ASSERT(p3->key == 3);

    // The node released last is used first.
    pool.destroy(p1);
    pool.destroy(p3);
    test_node* p5 = pool.create();
    test_node* p6 = pool.create();
    TEST_ASSERT(p5 == p3);
    TEST_ASSERT(p6 == p1);
    TEST_ASSERT(pool.size() == 3);
}

void test_reuse_across_chunks()
{
    MDDS_TEST_FUNC_SCOPE;

    pool_type pool;

    // Fill the first chunk.
    test_node* in_first_chunk = pool.create();
    for (std::size_t i = 1; i < pool_type::first_chunk_capacity; ++i)
        pool.create();

    TEST_ASSERT(pool.chunk_count() == 1);

    // The next node is in the second chunk.
    test_node* in_second_chunk = pool.create();
    TEST_ASSERT(pool.chunk_count() == 2);
    TEST_ASSERT(pool.last_chunk_used() == 1);
    TEST_ASSERT(pool.size() == pool_type::first_chunk_capacity + 1);

    // A node released in the first chunk is used again before the unused
    // nodes of the second chunk.
    pool.destroy(in_first_chunk);
    test_node* p1 = pool.create();
    TEST_ASSERT(p1 == in_first_chunk);
    TEST_ASSERT(pool.last_chunk_used() == 1);

    // The next node is a new one, and it comes from the 2nd chunk.
    test_node* p2 = pool.create();
    TEST_ASSERT(p2 != in_first_chunk);
    TEST_ASSERT(p2 != in_second_chunk);
    TEST_ASSERT(pool.chunk_count() == 2);
    TEST_ASSERT(pool.last_chunk_used() == 2);
    TEST_ASSERT(pool.size() == pool_type::first_chunk_capacity + 2);
}

void test_value_release()
{
    MDDS_TEST_FUNC_SCOPE;

    auto value = std::make_shared<int>(42);
    TEST_ASSERT(value.use_count() == 1);

    {
        pool_type pool;
        test_node* p1 = pool.create();
        test_node* p2 = pool.create();
        p1->value = value;
        p2->value = value;
        TEST_ASSERT(value.use_count() == 3);

        // A released node no longer holds its value.
        pool.destroy(p1);
        TEST_ASSERT(value.use_count() == 2);
    }

    // The pool releases the values of the nodes that were still in use.
    TEST_ASSERT(value.use_count() == 1);
}

void test_many_nodes()
{
    MDDS_TEST_FUNC_SCOPE;

    // Enough nodes for the pool to allocate several chunks.
    pool_type pool;
    std::vector<test_node*> nodes;

    for (int i = 0; i < 5000; ++i)
    {
        test_node* p = pool.create();
        p->key = i;
        nodes.push_back(p);
    }

    TEST_ASSERT(pool.size() == 5000);
    TEST_ASSERT(nodes.size() == 5000);

    // No node was returned twice.
    std::set<test_node*> unique_nodes(nodes.begin(), nodes.end());
    TEST_ASSERT(unique_nodes.size() == 5000);

    // The nodes created earlier have not been moved or overwritten.
    TEST_ASSERT(nodes[0]->key == 0);
    TEST_ASSERT(nodes[3]->key == 3);
    TEST_ASSERT(nodes[4]->key == 4);
    TEST_ASSERT(nodes[11]->key == 11);
    TEST_ASSERT(nodes[12]->key == 12);
    TEST_ASSERT(nodes[2043]->key == 2043);
    TEST_ASSERT(nodes[2044]->key == 2044);
    TEST_ASSERT(nodes[4999]->key == 4999);
}

void test_swap()
{
    MDDS_TEST_FUNC_SCOPE;

    // Pool 1 has one used node and one released node.
    pool_type pool1;
    test_node* p1 = pool1.create();
    test_node* p2 = pool1.create();
    p1->key = 1;
    pool1.destroy(p2);

    // Pool 2 has zero released nodes and 5 used nodes.
    pool_type pool2;
    std::vector<test_node*> nodes;
    for (int i = 0; i < 5; ++i)
    {
        test_node* p = pool2.create();
        p->key = i + 10;
        nodes.push_back(p);
    }

    TEST_ASSERT(pool1.size() == 1);
    TEST_ASSERT(pool2.size() == 5);

    pool1.swap(pool2);

    TEST_ASSERT(pool1.size() == 5);
    TEST_ASSERT(pool2.size() == 1);

    // The nodes stay at their original memory addresses after the swap.
    TEST_ASSERT(p1->key == 1);
    TEST_ASSERT(nodes[0]->key == 10);
    TEST_ASSERT(nodes[4]->key == 14);

    // Pool 2 now has the released node that was originally in pool 1.
    test_node* p3 = pool2.create();
    TEST_ASSERT(p3 == p2);
    TEST_ASSERT(pool2.size() == 2);

    // p1 was created in pool 1, but it now belongs to pool 2.
    pool2.destroy(p1);
    TEST_ASSERT(pool2.size() == 1);

    // nodes store the nodes created in pool 2, which now belong to pool 1.
    pool1.destroy(nodes[4]);
    TEST_ASSERT(pool1.size() == 4);
}

} // namespace

int main()
{
    test_create_destroy();
    test_chunk_growth();
    test_reuse();
    test_reuse_across_chunks();
    test_value_release();
    test_many_nodes();
    test_swap();

    return EXIT_SUCCESS;
}

/* vim:set shiftwidth=4 softtabstop=4 expandtab: */
