/* -*- Mode: C++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

// SPDX-FileCopyrightText: 2026 Kohei Yoshida
//
// SPDX-License-Identifier: MIT

#pragma once

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

namespace mdds { namespace st { namespace detail {

/**
 * Pool that leaf nodes are taken from.  It allocates the nodes in chunks,
 * and a node stays at the same address for as long as the pool exists.
 *
 * The first chunk is small, and each new chunk has twice the capacity of the
 * previous one, up to a limit.  A node that is released is used again for a
 * later request.  The chunks themselves are released only when the pool is
 * destroyed.
 *
 * @tparam NodeT Type of the node.  It must be default-constructible and
 *               assignable, and have a member named next of type NodeT*
 *               that is null in a default-constructed node.
 */
template<typename NodeT>
class leaf_node_pool
{
    std::vector<std::unique_ptr<NodeT[]>> m_chunks;
    std::size_t m_chunk_capacity = 0; /// Capacity of the last chunk.
    std::size_t m_chunk_used = 0; /// Number of nodes taken from the last chunk.
    NodeT* m_free = nullptr; /// Released nodes, linked through their next pointers.
    std::size_t m_size = 0;

public:
    /** Number of nodes in the first chunk. */
    static constexpr std::size_t first_chunk_capacity = 4;

    /** Largest number of nodes in a chunk. */
    static constexpr std::size_t max_chunk_capacity = 1024;

    leaf_node_pool() noexcept = default;
    leaf_node_pool(const leaf_node_pool&) = delete;
    leaf_node_pool& operator=(const leaf_node_pool&) = delete;

    /**
     * Find an available node from the pool.
     *
     * @return Pointer to a node in its default-constructed state.
     */
    NodeT* create()
    {
        NodeT* p = nullptr;

        if (m_free)
        {
            // At least one returned node is available.  Take it.
            p = m_free;
            m_free = p->next;
            p->next = nullptr;
        }
        else
        {
            // No returned node is available.  Claim a new slot in the chunk.
            if (m_chunk_used == m_chunk_capacity)
                // Current chunk is full.  Add a new one.
                add_chunk();

            p = &m_chunks.back()[m_chunk_used];
            assert(!p->next); // required of a default-constructed node
            ++m_chunk_used;
        }

        ++m_size;
        return p;
    }

    /**
     * Return a node to the pool.  The returned node is set back to its
     * default-constructed state, which releases the value it was holding.
     *
     * The returned node is placed at the front of the list of released nodes,
     * so the next call to create() claims it.
     *
     * @param p Pointer to a node that was taken from this pool.
     */
    void destroy(NodeT* p)
    {
        *p = NodeT();
        p->next = m_free;
        m_free = p;
        --m_size;
    }

    void swap(leaf_node_pool& other) noexcept
    {
        m_chunks.swap(other.m_chunks);
        std::swap(m_chunk_capacity, other.m_chunk_capacity);
        std::swap(m_chunk_used, other.m_chunk_used);
        std::swap(m_free, other.m_free);
        std::swap(m_size, other.m_size);
    }

    /**
     * @return Number of nodes that are currently taken from the pool.
     */
    std::size_t size() const noexcept
    {
        return m_size;
    }

    /**
     * @return Number of chunks that the pool has allocated.
     */
    std::size_t chunk_count() const noexcept
    {
        return m_chunks.size();
    }

    /**
     * @return Number of nodes that have been taken from the last chunk.  A
     *         node that was released afterward still counts.
     */
    std::size_t last_chunk_used() const noexcept
    {
        return m_chunk_used;
    }

private:
    void add_chunk()
    {
        std::size_t capacity = first_chunk_capacity;
        if (!m_chunks.empty())
            capacity = std::min(m_chunk_capacity * 2, max_chunk_capacity);

        m_chunks.push_back(std::make_unique<NodeT[]>(capacity));
        m_chunk_capacity = capacity;
        m_chunk_used = 0;
    }
};

}}} // namespace mdds::st::detail

/* vim:set shiftwidth=4 softtabstop=4 expandtab: */
