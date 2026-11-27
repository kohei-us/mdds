# SPDX-FileCopyrightText: 2026 Kohei Yoshida
#
# SPDX-License-Identifier: MIT

AM_CPPFLAGS = \
	-I$(top_srcdir)/include

# For Linux only.  See configure.ac.
if BUILD_FST_PERF
check_PROGRAMS = test
endif

test_SOURCES = \
	test_main.cpp
