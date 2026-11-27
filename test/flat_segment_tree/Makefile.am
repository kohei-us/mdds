# SPDX-FileCopyrightText: 2025 Kohei Yoshida
#
# SPDX-License-Identifier: MIT

SUBDIRS = perf

AM_CPPFLAGS = \
	-I$(top_srcdir)/include \
	-I$(top_srcdir)/test/include \
	$(CXXFLAGS_UNITTESTS)

check_PROGRAMS = test-main test-leaf-node-pool

test_main_SOURCES = \
	test_main.cpp \
	$(top_srcdir)/test/test_global.cpp

test_leaf_node_pool_SOURCES = \
	test_leaf_node_pool.cpp \
	$(top_srcdir)/test/test_global.cpp

TESTS = test-main test-leaf-node-pool

@VALGRIND_CHECK_RULES@
