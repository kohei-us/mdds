/* -*- Mode: C++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

// SPDX-FileCopyrightText: 2021 - 2025 Kohei Yoshida
//
// SPDX-License-Identifier: MIT

#pragma once

#include "common.hpp"

template<typename mtv_type>
void mtv_test_position()
{
    MDDS_TEST_FUNC_SCOPE;

    mtv_type db(10, false);
    typename mtv_type::iterator check;
    typename mtv_type::const_iterator const_check;
    db.set(6, 1.1);
    db.set(7, 1.2);
    db.set(8, 1.3);
    db.set(9, 1.4);

    typename mtv_type::position_type pos = db.position(0);
    TEST_ASSERT(pos.first == db.begin());
    TEST_ASSERT(pos.second == 0);

    pos = db.position(1);
    TEST_ASSERT(pos.first == db.begin());
    TEST_ASSERT(pos.second == 1);

    pos = db.position(5);
    TEST_ASSERT(pos.first == db.begin());
    TEST_ASSERT(pos.second == 5);

    check = db.begin();
    ++check;

    // These positions should be on the 2nd block.

    pos = db.position(6);
    TEST_ASSERT(pos.first == check);
    TEST_ASSERT(pos.second == 0);

    pos = db.position(7);
    TEST_ASSERT(pos.first == check);
    TEST_ASSERT(pos.second == 1);

    pos = db.position(9);
    TEST_ASSERT(pos.first == check);
    TEST_ASSERT(pos.second == 3);

    {
        // Make sure you get the right element.
        typename mtv_type::iterator it = pos.first;
        TEST_ASSERT(it->type == mdds::mtv::element_type_double);
        TEST_ASSERT(it->data);
        mdds::mtv::double_element_block::iterator it_elem = mdds::mtv::double_element_block::begin(*it->data);
        advance(it_elem, pos.second);
        TEST_ASSERT(*it_elem == 1.4);
    }

    // Quick check for the const variant.
    const mtv_type& db_ref = db;
    typename mtv_type::const_position_type const_pos = db_ref.position(3);
    TEST_ASSERT(const_pos.first == db_ref.begin());
    TEST_ASSERT(const_pos.second == 3);
    const_pos = db_ref.position(const_pos.first, 7);
    const_check = db_ref.begin();
    ++const_check;
    TEST_ASSERT(const_pos.first == const_check);
    TEST_ASSERT(const_pos.second == 1);

    // Check for the variant that takes position hint.
    pos = db.position(0);
    TEST_ASSERT(pos.first == db.begin());
    TEST_ASSERT(pos.second == 0);

    pos = db.position(pos.first, 6);
    check = db.begin();
    ++check;
    TEST_ASSERT(pos.first == check);
    TEST_ASSERT(pos.second == 0);

    pos = db.position(pos.first, 7);
    TEST_ASSERT(pos.first == check);
    TEST_ASSERT(pos.second == 1);

    pos = db.position(pos.first, 9);
    TEST_ASSERT(pos.first == check);
    TEST_ASSERT(pos.second == 3);
}

template<typename mtv_type>
void mtv_test_position_next()
{
    MDDS_TEST_FUNC_SCOPE;

    mtv_type db(10);
    db.set(2, 1.1);
    db.set(3, 1.2);
    db.set(4, std::string("A"));
    db.set(5, std::string("B"));
    db.set(6, std::string("C"));
    db.set(7, true);
    db.set(8, false);

    typename mtv_type::position_type pos = db.position(0);
    TEST_ASSERT(mtv_type::logical_position(pos) == 0);
    TEST_ASSERT(pos.first->type == mdds::mtv::element_type_empty);

    pos = mtv_type::next_position(pos);
    TEST_ASSERT(mtv_type::logical_position(pos) == 1);
    TEST_ASSERT(pos.first->type == mdds::mtv::element_type_empty);

    pos = mtv_type::next_position(pos);
    TEST_ASSERT(mtv_type::logical_position(pos) == 2);
    TEST_ASSERT(pos.first->type == mdds::mtv::element_type_double);
    TEST_ASSERT(mtv_type::template get<mdds::mtv::double_element_block>(pos) == 1.1);

    pos = mtv_type::next_position(pos);
    TEST_ASSERT(mtv_type::logical_position(pos) == 3);
    TEST_ASSERT(pos.first->type == mdds::mtv::element_type_double);
    TEST_ASSERT(mtv_type::template get<mdds::mtv::double_element_block>(pos) == 1.2);

    pos = mtv_type::next_position(pos);
    TEST_ASSERT(mtv_type::logical_position(pos) == 4);
    TEST_ASSERT(pos.first->type == mdds::mtv::element_type_string);
    TEST_ASSERT(mtv_type::template get<mdds::mtv::string_element_block>(pos) == "A");

    pos = mtv_type::next_position(pos);
    TEST_ASSERT(mtv_type::logical_position(pos) == 5);
    TEST_ASSERT(pos.first->type == mdds::mtv::element_type_string);
    TEST_ASSERT(mtv_type::template get<mdds::mtv::string_element_block>(pos) == "B");

    pos = mtv_type::next_position(pos);
    TEST_ASSERT(mtv_type::logical_position(pos) == 6);
    TEST_ASSERT(pos.first->type == mdds::mtv::element_type_string);
    TEST_ASSERT(mtv_type::template get<mdds::mtv::string_element_block>(pos) == "C");

    pos = mtv_type::next_position(pos);
    TEST_ASSERT(mtv_type::logical_position(pos) == 7);
    TEST_ASSERT(pos.first->type == mdds::mtv::element_type_boolean);
    TEST_ASSERT(mtv_type::template get<mdds::mtv::boolean_element_block>(pos) == true);

    pos = mtv_type::next_position(pos);
    TEST_ASSERT(mtv_type::logical_position(pos) == 8);
    TEST_ASSERT(pos.first->type == mdds::mtv::element_type_boolean);
    TEST_ASSERT(mtv_type::template get<mdds::mtv::boolean_element_block>(pos) == false);

    pos = mtv_type::next_position(pos);
    TEST_ASSERT(mtv_type::logical_position(pos) == 9);
    TEST_ASSERT(pos.first->type == mdds::mtv::element_type_empty);

    pos = mtv_type::next_position(pos);
    TEST_ASSERT(pos.first == db.end());
}

template<typename mtv_type>
void mtv_test_position_advance()
{
    MDDS_TEST_FUNC_SCOPE;

    mtv_type db(10);
    db.set(2, 1.1);
    db.set(3, 1.2);
    db.set(4, std::string("A"));
    db.set(5, std::string("B"));
    db.set(6, std::string("C"));

    typename mtv_type::position_type pos = db.position(0);
    TEST_ASSERT(mtv_type::logical_position(pos) == 0);

    pos = mtv_type::advance_position(pos, 4);
    TEST_ASSERT(mtv_type::logical_position(pos) == 4);

    pos = mtv_type::advance_position(pos, 5);
    TEST_ASSERT(mtv_type::logical_position(pos) == 9);

    pos = mtv_type::advance_position(pos, -3);
    TEST_ASSERT(mtv_type::logical_position(pos) == 6);

    pos = mtv_type::advance_position(pos, -6);
    TEST_ASSERT(mtv_type::logical_position(pos) == 0);

    pos = mtv_type::advance_position(pos, 10);
    TEST_ASSERT(pos.first == db.end());

    // A step that does not fit in 32 bits, where size_type is wider than that.
    const std::size_t large_size = std::size_t(3) << 31;
    if (large_size > 0xFFFFFFFFu)
    {
        const auto steps = static_cast<std::ptrdiff_t>(large_size / 3 * 2);

        mtv_type large(large_size);
        pos = large.position(0);

        pos = mtv_type::advance_position(pos, steps);
        TEST_ASSERT(pos.first == large.begin());
        TEST_ASSERT(mtv_type::logical_position(pos) == large_size / 3 * 2);

        pos = mtv_type::advance_position(pos, -steps);
        TEST_ASSERT(pos.first == large.begin());
        TEST_ASSERT(mtv_type::logical_position(pos) == 0);
    }
}

/* vim:set shiftwidth=4 softtabstop=4 expandtab: */
