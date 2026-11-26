/* -*- Mode: C++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

// SPDX-FileCopyrightText: 2018 - 2025 Kohei Yoshida
//
// SPDX-License-Identifier: MIT

#pragma once

#include <array>
#include <deque>
#include <vector>
#include <cstdlib>
#include <string>
#include <unordered_set>
#include <unordered_map>
#include <functional>

namespace mdds {

namespace rt {

/**
 * Policy for choosing the leaf directory node to insert a new value into.
 */
enum class insertion_policy_type
{
    /**
     * No policy is specified.  A tree type whose traits specify this value
     * fails to compile.
     */
    unspecified,

    /**
     * Pick the leaf directory node whose extent needs the least area
     * enlargement to include the new value.  Insertion is faster with this
     * policy than with the other one.
     */
    area_enlargement,

    /**
     * Pick the leaf directory node whose extent, when enlarged to include
     * the new value, adds the least overlap with its sibling nodes.  This is
     * the policy used in the original R*-tree.  Insertion is slower with
     * this policy, but the resulting tree may have less overlap between its
     * directory nodes, which may speed up searches.
     */
    overlap_enlargement
};

/**
 * Default traits for rtree.  A custom traits type is expected to derive from
 * this type and redefine the constants that need different values.
 */
struct default_traits
{
    /**
     * Number of dimensions in bounding rectangles.
     */
    static constexpr size_t dimensions = 2;

    /**
     * Minimum number of child nodes that must be present in each directory
     * node.  Exception is the root node, which is allowed to have less than
     * the minimum number of nodes.
     */
    static constexpr size_t min_node_size = 6;

    /**
     * Maximum number of child nodes that each directory node is allowed to
     * have.  There are no exceptions to this rule.
     */
    static constexpr size_t max_node_size = 16;

    /**
     * Maximum depth a tree is allowed to have.
     */
    static constexpr size_t max_tree_depth = 100;

    /**
     * A flag to determine whether or not to perform forced reinsertion when a
     * directory node overflows, before attempting to split the node.
     */
    static constexpr bool enable_forced_reinsertion = true;

    /**
     * Number of nodes to get re-inserted during forced reinsertion.  This
     * should be roughly 30% of max_node_size + 1, and should not be greater
     * than max_node_size - min_node_size + 1.
     */
    static constexpr size_t reinsertion_size = 5;

    /**
     * Policy for choosing which leaf directory node to insert a new value into.
     * Which policy works better depends on the data and on how often the tree
     * is modified and searched.  A custom traits type that does not define
     * this constant uses this default policy.
     */
    static constexpr insertion_policy_type insertion_policy = insertion_policy_type::area_enlargement;
};

} // namespace rt

namespace detail { namespace rtree {

/**
 * Previous name of the default traits type, kept for backward compatibility.
 */
using default_rtree_traits = rt::default_traits;

struct integrity_check_properties
{
    /**
     * When true, the integrity check will throw an exception on the first
     * validation failure.  When false, it will run through the entire tree
     * and report all encountered validation failures then throw an exception
     * if there is at least one failure.
     */
    bool throw_on_first_error = true;

    /**
     * When true, a node containing children less than the minimum node size
     * will be treated as an error.
     */
    bool error_on_min_node_size = true;
};

enum class node_type
{
    unspecified,
    directory_leaf,
    directory_nonleaf,
    value
};

enum class export_tree_type
{
    /**
     * Textural representation of a tree structure.  Indent levels represent
     * depths, and each line represents a single node.
     */
    formatted_node_properties,

    /**
     * The extents of all directory and value nodes are exported as Wavefront
     * .obj format.  Only 2 dimensional trees are supported for now.
     *
     * For a 2-dimensional tree, each depth is represented by a 2D plane
     * filled with rectangles representing the extents of either value or
     * directory nodes at that depth level.  The depth planes are then stacked
     * vertically.
     */
    extent_as_obj,

    /**
     * The extents of all directory and value nodes are exported as a scalable
     * vector graphics (SVG) format.  Only 2 dimensional trees are supported.
     */
    extent_as_svg
};

enum class search_type
{
    /**
     * Pick up all objects whose extents overlap with the specified search
     * extent.
     */
    overlap,

    /**
     * Pick up all objects whose extents exactly match the specified search
     * extent.
     */
    match,
};

template<typename NodePtrT>
struct ptr_to_string;

}} // namespace detail::rtree

template<typename KeyT, typename ValueT, typename Traits = rt::default_traits>
class rtree
{
    using traits_type = Traits;

    constexpr static size_t max_dist_size = traits_type::max_node_size - traits_type::min_node_size * 2 + 2;

public:
    using key_type = KeyT;
    using value_type = ValueT;

    struct point_type
    {
        key_type d[traits_type::dimensions];

        point_type();
        point_type(std::initializer_list<key_type> vs);

        std::string to_string() const;

        bool operator==(const point_type& other) const;
    };

    struct extent_type
    {
        point_type start;
        point_type end;

        extent_type();
        extent_type(const point_type& _start, const point_type& _end);

        std::string to_string() const;

        bool is_point() const;

        bool operator==(const extent_type& other) const;

        /**
         * Determine whether or not the specified point lies within this
         * extent.
         *
         * @param pt point to query with.
         *
         * @return true if the point lies within this extent, or false
         *         otherwise.
         */
        bool contains(const point_type& pt) const;

        /**
         * Determine whether or not the specified extent lies <i>entirely</i>
         * within this extent.
         *
         * @param bb extent to query with.
         *
         * @return true if the specified extent lies entirely within this
         *         extent, or otherwise false.
         */
        bool contains(const extent_type& bb) const;

        /**
         * Determine whether or not the specified extent overlaps with this
         * extent either partially or fully.
         *
         * @param bb extent to query with.
         *
         * @return true if the specified extent overlaps with this extent, or
         *         otherwise false.
         */
        bool intersects(const extent_type& bb) const;

        /**
         * Determine whether or not another bounding box is within this
         * bounding box and shares a part of its boundaries.
         */
        bool contains_at_boundary(const extent_type& other) const;
    };

    using node_type = detail::rtree::node_type;
    using export_tree_type = detail::rtree::export_tree_type;
    using search_type = detail::rtree::search_type;
    using integrity_check_properties = detail::rtree::integrity_check_properties;

    struct node_properties
    {
        node_type type;
        extent_type extent;
    };

private:
    struct node;
    struct directory_node;

    /**
     * This class is intentionally only movable and non-copyable, to prevent
     * accidental copying of its object. To "copy" this class, you must use
     * its clone() method explicitly.
     */
    struct node_store
    {
        node_type type;
        extent_type extent;
        node_store* parent;
        node* node_ptr;
        size_t count;

        bool valid_pointer;

        node_store(const node_store&) = delete;
        node_store& operator=(const node_store&) = delete;

        node_store();
        node_store(node_store&& r);
        node_store(node_type _type, const extent_type& _extent, node* _node_ptr);
        ~node_store();

        node_store clone() const;

        static node_store create_leaf_directory_node();
        static node_store create_nonleaf_directory_node();
        static node_store create_value_node(const extent_type& extent, value_type&& v);
        static node_store create_value_node(const extent_type& extent, const value_type& v);

        node_store& operator=(node_store&& other);

        /**
         * Re-calculate the extent based on its current children.
         *
         * @return true if the extent has changed, false otherwise.
         */
        bool pack();

        /**
         * Re-calculate the extent of the parent nodes recursively all the way
         * up to the root node.
         */
        void pack_upward();

        bool is_directory() const;
        bool is_root() const;
        bool exceeds_capacity() const;

        void swap(node_store& other);

        /**
         * Swap two nodes without creating a temporary node.  Standard
         * algorithms such as std::sort use this function in place of
         * std::swap.
         */
        friend void swap(node_store& a, node_store& b)
        {
            a.swap(b);
        }

        /**
         * Have all its child nodes update their parent pointers if the memory
         * location of this node has been invalidated.  Run the tree
         * recursively until no more invalid pointers have been found.
         */
        void reset_parent_pointers_of_children();

        /**
         * Update its parent pointer and all its child nodes' parent pointers
         * if the memory location of this node has been invalidated. Run the
         * tree recursively until no more invalid pointers have been found.
         */
        void reset_parent_pointers();

        directory_node* get_directory_node();
        const directory_node* get_directory_node() const;

        bool erase_child(const node_store* p);
    };

    /**
     * Store of the child nodes of a directory node.  Its capacity is reserved
     * up front and is expected to never grow, so that appending a child node
     * never moves the existing ones.
     */
    using dir_store_type = std::vector<node_store>;

    /**
     * Store used to temporarily hold nodes when the number of nodes is not
     * known ahead of time.
     */
    using temp_store_type = std::deque<node_store>;

    template<typename IterT>
    struct store_segment
    {
        IterT begin;
        IterT end;
        size_t size;

        store_segment() : size(0)
        {}

        store_segment(IterT _begin, IterT _end, size_t _size)
            : begin(std::move(_begin)), end(std::move(_end)), size(_size)
        {}
    };

    using dir_store_segment = store_segment<typename dir_store_type::iterator>;
    using temp_store_segment = store_segment<typename temp_store_type::iterator>;

    struct distribution
    {
        dir_store_segment g1;
        dir_store_segment g2;

        distribution(size_t dist, dir_store_type& nodes)
        {
            g1.begin = nodes.begin();
            g1.end = g1.begin;
            g1.size = traits_type::min_node_size - 1 + dist;
            std::advance(g1.end, g1.size);

            g2.begin = g1.end;
            g2.end = nodes.end();
            g2.size = nodes.size() - g1.size;
        }
    };

    struct node
    {
        node();
        node(const node&) = delete;
        ~node();
    };

    struct value_node : public node
    {
        value_type value;

        value_node() = delete;
        value_node(value_type&& _value);
        value_node(const value_type& _value);
        ~value_node();
    };

    /**
     * Directory node can either contain all value nodes, or all directory
     * nodes as its child nodes.
     */
    struct directory_node : public node
    {
        dir_store_type children;

        directory_node(const directory_node&) = delete;
        directory_node& operator=(const directory_node&) = delete;

        directory_node();
        ~directory_node();

        bool erase(const node_store* p);

        node_store* get_child_with_minimal_overlap_enlargement(const extent_type& bb);
        node_store* get_child_with_minimal_area_enlargement(const extent_type& bb);

        extent_type calc_extent() const;
        bool has_leaf_directory() const;
    };

    struct orphan_node_entry
    {
        node_store ns;

        /** Number of levels between this node and the leaf directory nodes. */
        std::size_t height;
    };

    using orphan_node_entries_type = std::deque<orphan_node_entry>;

    struct insertion_point
    {
        node_store* ns;
        size_t depth;
    };

public:
    template<typename NS>
    class search_results_base
    {
        friend class rtree;

    protected:
        using node_store_type = NS;

        struct entry
        {
            node_store_type* ns;
            size_t depth;

            entry(node_store_type* _ns, size_t _depth);
        };

        using store_type = std::vector<entry>;
        store_type m_store;

        void add_node_store(node_store_type* ns, size_t depth);
    };

    class const_iterator;
    class iterator;
    class search_results;

    class const_search_results : public search_results_base<const node_store>
    {
        using base_type = search_results_base<const node_store>;
        using base_type::m_store;

    public:
        const_iterator cbegin() const;
        const_iterator cend() const;
        const_iterator begin() const;
        const_iterator end() const;
    };

    class search_results : public search_results_base<node_store>
    {
        using base_type = search_results_base<node_store>;
        using base_type::m_store;

    public:
        iterator begin();
        iterator end();
    };

    template<typename SelfIter, typename StoreIter, typename IterValueT>
    class iterator_base
    {
    public:
        using store_iterator_type = StoreIter;
        using self_iterator_type = SelfIter;

    protected:
        store_iterator_type m_pos;

        iterator_base(store_iterator_type pos);

    public:
        // iterator traits
        using value_type = IterValueT;
        using pointer = value_type*;
        using reference = value_type&;
        using difference_type = std::ptrdiff_t;
        using iterator_category = std::bidirectional_iterator_tag;

        bool operator==(const iterator_base& other) const;

        self_iterator_type& operator++();
        self_iterator_type operator++(int);

        self_iterator_type& operator--();
        self_iterator_type operator--(int);

        const extent_type& extent() const;
        size_t depth() const;
    };

    class const_iterator
        : public iterator_base<
              const_iterator, typename const_search_results::store_type::const_iterator, const rtree::value_type>
    {
        using base_type = iterator_base<
            const_iterator, typename const_search_results::store_type::const_iterator, const rtree::value_type>;

        using store_type = typename const_search_results::store_type;
        using base_type::m_pos;
        using typename base_type::store_iterator_type;

        friend class rtree;

        const_iterator(store_iterator_type pos);

    public:
        using typename base_type::value_type;

        value_type& operator*() const
        {
            return static_cast<const value_node*>(m_pos->ns->node_ptr)->value;
        }

        value_type* operator->() const
        {
            return &operator*();
        }
    };

    class iterator : public iterator_base<iterator, typename search_results::store_type::iterator, rtree::value_type>
    {
        using base_type = iterator_base<iterator, typename search_results::store_type::iterator, rtree::value_type>;

        using store_type = typename const_search_results::store_type;
        using base_type::m_pos;
        using typename base_type::store_iterator_type;

        friend class rtree;

        iterator(store_iterator_type pos);

    public:
        using typename base_type::value_type;

        value_type& operator*()
        {
            return static_cast<value_node*>(m_pos->ns->node_ptr)->value;
        }

        value_type* operator->()
        {
            return &operator*();
        }
    };

    /**
     * Loader optimized for loading a large number of value objects.  A
     * resultant tree will have a higher chance of being well balanced than if
     * the value objects were inserted individually into the tree.
     */
    class bulk_loader
    {
        temp_store_type m_store;

    public:
        bulk_loader();

        void insert(const extent_type& extent, value_type&& value);
        void insert(const extent_type& extent, const value_type& value);

        void insert(const point_type& position, value_type&& value);
        void insert(const point_type& position, const value_type& value);

        rtree pack();

    private:
        void pack_level(temp_store_type& store, size_t depth);

        void insert_impl(const extent_type& extent, value_type&& value);
        void insert_impl(const extent_type& extent, const value_type& value);
    };

    rtree();
    rtree(rtree&& other);
    rtree(const rtree& other);

private:
    rtree(node_store&& root); // only used internally by bulk_loader.

public:
    ~rtree();

    rtree& operator=(const rtree& other);

    rtree& operator=(rtree&& other);

    /**
     * Insert a new value associated with a bounding box.  The new value
     * object will be moved into the container.
     *
     * @param extent bounding box associated with the value.
     * @param value value being inserted.
     */
    void insert(const extent_type& extent, value_type&& value);

    /**
     * Insert a new value associated with a bounding box.  A copy of the new
     * value object will be placed into the container.
     *
     * @param extent bounding box associated with the value.
     * @param value value being inserted.
     */
    void insert(const extent_type& extent, const value_type& value);

    /**
     * Insert a new value associated with a point.  The new value object will
     * be moved into the container.
     *
     * @param position point associated with the value.
     * @param value value being inserted.
     */
    void insert(const point_type& position, value_type&& value);

    /**
     * Insert a new value associated with a point.  A copy of the new value
     * object will be placed into the container.
     *
     * @param position point associated with the value.
     * @param value value being inserted.
     */
    void insert(const point_type& position, const value_type& value);

    /**
     * Search the tree and collect all value objects whose extents either
     * contain the specified point, or exactly match the specified point.
     *
     * @param pt reference point to use for the search.
     * @param st search type that determines the satisfying condition of the
     *           search with respect to the reference point.
     *
     * @return collection of all value objects that satisfy the specified
     *         search condition.  This collection is immutable.
     */
    const_search_results search(const point_type& pt, search_type st) const;

    /**
     * Search the tree and collect all value objects whose extents either
     * contain the specified point, or exactly match the specified point.
     *
     * @param pt reference point to use for the search.
     * @param st search type that determines the satisfying condition of the
     *           search with respect to the reference point.
     *
     * @return collection of all value objects that satisfy the specified
     *         search condition.  This collection is mutable.
     */
    search_results search(const point_type& pt, search_type st);

    /**
     * Search the tree and collect all value objects whose extents either
     * overlaps with the specified extent, or exactly match the specified
     * extent.
     *
     * @param extent reference extent to use for the search.
     * @param st search type that determines the satisfying condition of the
     *           search with respect to the reference extent.
     *
     * @return collection of all value objects that satisfy the specified
     *         search condition.  This collection is immutable.
     */
    const_search_results search(const extent_type& extent, search_type st) const;

    /**
     * Search the tree and collect all value objects whose extents either
     * overlaps with the specified extent, or exactly match the specified
     * extent.
     *
     * @param extent reference extent to use for the search.
     * @param st search type that determines the satisfying condition of the
     *           search with respect to the reference extent.
     *
     * @return collection of all value objects that satisfy the specified
     *         search condition.  This collection is mutable.
     */
    search_results search(const extent_type& extent, search_type st);

    /**
     * Erase the value object referenced by the iterator passed to this
     * method.
     *
     * <p>The iterator object will become invalid if the call results in an
     * erasure of a value.</p>
     *
     * @param pos iterator that refernces the value object to erase.
     */
    void erase(const_iterator pos);

    /**
     * Erase the value object referenced by the iterator passed to this
     * method.
     *
     * <p>The iterator object will become invalid if the call results in an
     * erasure of a value.</p>
     *
     * @param pos iterator that refernces the value object to erase.
     */
    void erase(iterator pos);

    /**
     * Get the minimum bounding extent of the root node of the tree. The
     * extent returned from this method is the minimum extent that contains
     * the extents of all objects stored in the tree.
     *
     * @return immutable reference to the extent of the root node of the tree.
     */
    const extent_type& extent() const;

    /**
     * Check whether or not the tree stores any objects.
     *
     * @return true if the tree is empty, otherwise false.
     */
    bool empty() const;

    /**
     * Return the number of value nodes currently stored in the tree.
     *
     * @return number of value nodes currently in the tree.
     */
    size_t size() const;

    /**
     * Swap the content of the tree with another instance.
     *
     * @param other another instance to swap the content with.
     */
    void swap(rtree& other);

    /**
     * Empty the entire container.
     */
    void clear();

    /**
     * Walk down the entire tree depth first.
     *
     * @param func function or function object that gets called at each node in
     *       the tree.
     */
    template<typename FuncT>
    void walk(FuncT func) const;

    /**
     * Check the integrity of the entire tree structure.
     *
     * @param props specify how the check is to be performed.
     *
     * @exception integrity_error if the integrity check fails.
     */
    void check_integrity(const integrity_check_properties& props) const;

    /**
     * Export the structure of a tree in textural format.
     *
     * @param mode specify the format in which to represent the structure of a
     *             tree.
     *
     * @return string representation of the tree structure.
     */
    std::string export_tree(export_tree_type mode) const;

private:
    void insert_impl(const point_type& start, const point_type& end, value_type&& value);
    void insert_impl(const point_type& start, const point_type& end, const value_type& value);

    void erase_impl(const node_store* ns);

    /**
     * Build and return a callable function object that you can call in order
     * to convert node's memory location to a normalized unique string still
     * representative of that node.
     */
    detail::rtree::ptr_to_string<const node_store*> build_ptr_to_string_map() const;

    std::string export_tree_formatted() const;
    std::string export_tree_extent_as_obj() const;
    std::string export_tree_extent_as_svg() const;

    void insert(node_store&& ns, std::unordered_set<size_t>* reinserted_depths);
    /**
     * Insert a directory node into the tree.
     *
     * @param ns Directory node to insert.
     * @param height Number of levels between the directory node to insert and
     *               the leaf directory nodes.
     */
    void insert_dir(node_store&& ns, std::size_t height);

    /**
     * Split an overfilled node.  The node to split is expected to have
     * exactly M+1 child nodes where M is the maximum number of child nodes a
     * single node is allowed to have.
     *
     * @param ns node to split.
     */
    void split_node(node_store* ns);

    void perform_forced_reinsertion(node_store* ns, std::unordered_set<size_t>& reinserted_depth);

    /**
     * Determine the best dimension to split by, and sort the child nodes by
     * that dimension.
     *
     * @param children child nodes to sort.
     */
    void sort_dir_store_by_split_dimension(dir_store_type& children);

    void sort_dir_store_by_dimension(size_t dim, dir_store_type& children);

    size_t pick_optimal_distribution(dir_store_type& children) const;

    insertion_point find_leaf_directory_node_for_insertion(const extent_type& bb);
    /**
     * Find a non-leaf directory node to insert a directory node into.
     *
     * @param bb Extent of the directory node to insert.
     * @param height Number of levels between the directory node to find and
     *               the leaf directory nodes.
     */
    node_store* find_nonleaf_directory_node_for_insertion(const extent_type& bb, std::size_t height);

    /**
     * Calculate the number of levels between the root node and the leaf
     * directory nodes.
     */
    std::size_t calc_root_height() const;

    template<typename FuncT>
    void descend_with_func(FuncT func) const;

    /**
     * Collect all values under a directory node that satisfy the value
     * condition.  The directory node itself is not tested against the
     * directory condition.  Only its child directory nodes are.
     */
    template<typename ResT, typename DirCondT, typename ValueCondT>
    void search_descend(
        std::size_t depth, const DirCondT& dir_cond, const ValueCondT& value_cond, typename ResT::node_store_type& ns,
        ResT& results) const;

    void shrink_tree_upward(node_store* ns, const extent_type& bb_affected);

private:
    node_store m_root;
};

} // namespace mdds

#include "rtree_def.inl"

/* vim:set shiftwidth=4 softtabstop=4 expandtab: */
