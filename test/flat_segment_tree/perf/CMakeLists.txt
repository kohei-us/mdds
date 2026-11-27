# SPDX-FileCopyrightText: 2026 Kohei Yoshida
#
# SPDX-License-Identifier: MIT

# It needs malloc_usable_size(), which limits it to Linux.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_executable(flat-segment-tree-test-perf EXCLUDE_FROM_ALL
        test_main.cpp
    )
endif()
