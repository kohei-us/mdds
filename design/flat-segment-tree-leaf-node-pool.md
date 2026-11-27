<!--
SPDX-FileCopyrightText: 2026 Kohei Yoshida

SPDX-License-Identifier: MIT
-->

# flat_segment_tree leaf node pool design notes

This document details the non-obvious design choices behind
`st::detail::leaf_node_pool`, the pool that the leaf nodes of
`flat_segment_tree` are to be taken from.

## Structure

The pool holds a `std::vector` of chunks.  Each chunk is an array of
nodes, owned through a `std::unique_ptr`.  The nodes of a chunk are
default-constructed when the chunk is allocated.

`create()` looks for a node in three places, in this order:

1. the list of released nodes,
2. the unused part of the last chunk,
3. a new chunk.

A chunk is never reallocated.  Only the vector of pointers to the chunks
grows.  A node therefore stays at the same address for as long as the
pool exists, which is what allows the tree, its iterators and its
position hints to refer to a node by a plain pointer.

The pool keeps no order of the nodes.  The order of the leaf nodes is
kept by the tree, through the `prev` and `next` pointers of the nodes.

## Chunk sizes

The first chunk has 4 nodes.  Each new chunk has twice as many nodes as
the previous one, up to 1024.

- The first chunk is small because an application may hold a large
  number of trees that each store only a few segments.  A tree with no
  segment inserted has 2 leaf nodes, and a tree with one segment
  inserted in the middle has 4.
- The size doubles so that the number of allocations stays small for a
  large tree.
- The limit bounds the memory that a large tree holds without using it,
  to the nodes of one chunk.

Both numbers are subject to tuning.

## Released nodes

`destroy()` assigns a default-constructed node to the released node,
partly to release the value stored in that node, and partly to make it
ready for its next use.

The released nodes form a singly linked list through their own `next`
pointers, so the list takes no memory of its own.  The node released
last is used first.

The pool does not return the memory of a released node to the system.
A tree that grows large and then shrinks keeps its chunks until it is
destroyed.

## Requirements on the node type

The node type must be default-constructible and assignable, and must
have a member named `next` that is a pointer to the node type.  The
`next` member of a default-constructed node must be null, because
`create()` sets it to null in a node that is used again.
