# SPDX-FileCopyrightText: 2025 Kohei Yoshida
#
# SPDX-License-Identifier: MIT

add_executable(flat-segment-tree-test-main EXCLUDE_FROM_ALL
    test_main.cpp
)

target_link_libraries(flat-segment-tree-test-main PRIVATE test-global)

add_executable(flat-segment-tree-test-leaf-node-pool EXCLUDE_FROM_ALL
    test_leaf_node_pool.cpp
)

target_link_libraries(flat-segment-tree-test-leaf-node-pool PRIVATE test-global)

add_test(flat-segment-tree-test-main flat-segment-tree-test-main)
add_test(flat-segment-tree-test-leaf-node-pool flat-segment-tree-test-leaf-node-pool)

add_dependencies(check
    flat-segment-tree-test-main
    flat-segment-tree-test-leaf-node-pool
)

add_subdirectory(perf)
