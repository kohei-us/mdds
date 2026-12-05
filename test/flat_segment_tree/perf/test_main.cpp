/* -*- Mode: C++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */

// SPDX-FileCopyrightText: 2026 Kohei Yoshida
//
// SPDX-License-Identifier: MIT

// Benchmark for flat_segment_tree.  It uses only the public API and no other
// file of the test suite, so that this one source file can be compiled
// against different revisions of the headers:
//
//   g++ -std=c++20 -O2 -DNDEBUG -I<include dir> test_main.cpp -o fst-perf
//
// The output is CSV with one line per case and metric.
//
//   time-min-ms, time-median-ms  Duration of the measured part of the case.
//   allocs                       Number of allocations in the measured part.
//   peak-bytes                   Highest increase of the allocated bytes
//                                during the measured part.
//   end-bytes                    Change of the allocated bytes between the
//                                start and the end of the measured part.
//   checksum                     Value computed from the result.  It must not
//                                differ between two revisions of the headers.
//
// The byte counts are the usable sizes reported by the C library.  They do
// not include the header that the C library keeps per allocation.  They are
// taken with malloc_usable_size(), so this benchmark is for Linux only.
//
// Earlier cases leave the heap in a different state for later ones.  Run one
// case per process (--scenario) to get numbers that do not depend on the
// order of the cases.

#include <mdds/flat_segment_tree.hpp>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <new>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include <malloc.h>

namespace {

/**
 * Counters updated by the replaced global operator new and operator delete.
 * They are updated only while 'enabled' is true, so that the timed runs do
 * not pay for the bookkeeping.
 */
struct alloc_counters
{
    bool enabled = false;
    std::size_t allocs = 0;
    std::int64_t live_bytes = 0;
    std::int64_t peak_bytes = 0;
};

alloc_counters g_alloc;

} // namespace

void* operator new(std::size_t size)
{
    void* p = std::malloc(size ? size : 1);
    if (!p)
        throw std::bad_alloc();

    if (g_alloc.enabled)
    {
        ++g_alloc.allocs;
        g_alloc.live_bytes += static_cast<std::int64_t>(malloc_usable_size(p));
        g_alloc.peak_bytes = std::max(g_alloc.peak_bytes, g_alloc.live_bytes);
    }

    return p;
}

void operator delete(void* p) noexcept
{
    if (!p)
        return;

    if (g_alloc.enabled)
        g_alloc.live_bytes -= static_cast<std::int64_t>(malloc_usable_size(p));

    std::free(p);
}

void operator delete(void* p, std::size_t) noexcept
{
    operator delete(p);
}

namespace {

using clock_type = std::chrono::steady_clock;

using fst_type = mdds::flat_segment_tree<int, int>;
using fst_string_type = mdds::flat_segment_tree<int, std::string>;

/** Number of segments in the large trees. */
constexpr int large_size = 1'000'000;

constexpr std::size_t small_tree_count = 1'000'000;

/** Number of passes over the tree in the iterate case. */
constexpr std::size_t iterate_passes = 4;

/**
 * Value of the segment that starts at a key in the large trees.  The tree
 * merges two neighboring segments that have the same value, so the values
 * alternate.  Every key in [0, large_size) then has its own leaf node.
 */
template<typename ValueT>
ValueT make_value(int key)
{
    int v = (key % 2 == 0) ? 1 : 2;

    if constexpr (std::is_same_v<ValueT, std::string>)
    {
        // short enough to be stored without a separate allocation
        return std::string(1, static_cast<char>('a' + v));
    }
    else
    {
        return v;
    }
}

template<typename ValueT>
void fill_ordered(mdds::flat_segment_tree<int, ValueT>& db)
{
    for (int i = 0; i < large_size; ++i)
        db.insert_back(i, i + 1, make_value<ValueT>(i));
}

template<typename ValueT>
mdds::flat_segment_tree<int, ValueT> make_ordered_tree()
{
    mdds::flat_segment_tree<int, ValueT> db(0, large_size, ValueT{});
    fill_ordered(db);
    return db;
}

std::uint64_t value_checksum(int value)
{
    return static_cast<std::uint64_t>(value);
}

std::uint64_t value_checksum(const std::string& value)
{
    std::uint64_t sum = 0;

    for (char c : value)
        sum = sum * 31 + static_cast<unsigned char>(c);

    return sum;
}

/** Checksum over the key and the value of every leaf node of a tree. */
template<typename ValueT>
std::uint64_t tree_checksum(const mdds::flat_segment_tree<int, ValueT>& db)
{
    std::uint64_t sum = 0;

    for (const auto& node : db)
    {
        sum = sum * 31 + static_cast<std::uint64_t>(node.first);
        sum = sum * 31 + value_checksum(node.second);
    }

    return sum;
}

/**
 * Large tree shared by the cases that only read from it.  It is built on
 * first use.
 */
template<typename ValueT>
mdds::flat_segment_tree<int, ValueT>& ordered_tree()
{
    static mdds::flat_segment_tree<int, ValueT> db = make_ordered_tree<ValueT>();
    return db;
}

/**
 * Measures the part of a case between start() and stop().  It measures the
 * time, or the allocations when count_allocations() was called before.  The
 * two are measured in separate runs, so that the timed runs do not pay for
 * the bookkeeping.
 */
class measurement
{
    bool m_count_allocations = false;
    clock_type::time_point m_start;
    double m_time_ms = 0.0;
    alloc_counters m_allocs;

public:
    void count_allocations()
    {
        m_count_allocations = true;
    }

    void start()
    {
        if (m_count_allocations)
        {
            g_alloc = alloc_counters{};
            g_alloc.enabled = true;
        }

        m_start = clock_type::now();
    }

    void stop()
    {
        auto end = clock_type::now();

        if (m_count_allocations)
        {
            g_alloc.enabled = false;
            m_allocs = g_alloc;
        }

        m_time_ms = std::chrono::duration<double, std::milli>(end - m_start).count();
    }

    double time_ms() const
    {
        return m_time_ms;
    }

    const alloc_counters& allocs() const
    {
        return m_allocs;
    }
};

// Each case is a function.  It prepares its input, puts the measured part
// between start() and stop(), and returns a checksum of the result.

template<typename ValueT>
std::uint64_t fill_back(measurement& m)
{
    mdds::flat_segment_tree<int, ValueT> db(0, large_size, ValueT{});

    m.start();
    fill_ordered(db);
    m.stop();

    return tree_checksum(db);
}

template<typename ValueT>
std::uint64_t copy_tree(measurement& m)
{
    const auto& source = ordered_tree<ValueT>();

    m.start();
    mdds::flat_segment_tree<int, ValueT> copy(source);
    m.stop();

    return tree_checksum(copy);
}

template<typename ValueT>
std::uint64_t destroy_tree(measurement& m)
{
    std::optional<mdds::flat_segment_tree<int, ValueT>> copy(ordered_tree<ValueT>());

    m.start();
    copy.reset();
    m.stop();

    return 0;
}

/**
 * Remove all leaf nodes but the two at the ends, then create them again.
 * The second fill can reuse what the first one released.
 */
std::uint64_t refill(measurement& m)
{
    fst_type db = make_ordered_tree<int>();

    m.start();
    db.clear();
    fill_ordered(db);
    m.stop();

    return tree_checksum(db);
}

/**
 * Build a large tree, remove the leaf nodes at the odd keys in a random
 * order, then create them again in another random order.  Afterward the
 * order of these nodes in memory no longer follows the order of their keys.
 *
 * @param m When given, it measures the removal and the creation.
 */
fst_type make_scattered_tree(measurement* m = nullptr)
{
    // The value of a segment is its start key, so that no two neighboring
    // segments have the same value.
    fst_type db(0, large_size, 0);

    for (int i = 0; i < large_size; ++i)
        db.insert_back(i, i + 1, i);

    std::vector<fst_type::const_iterator> hints;
    std::vector<int> remove_keys;

    for (auto it = db.begin(); it != db.end(); ++it)
    {
        if (it->first % 2 == 0)
            // Even key positions are used as position hints.
            hints.push_back(it);
        else
            // Odd key positions are to be removed and added again.
            remove_keys.push_back(it->first);
    }

    std::mt19937 rng(0);
    std::shuffle(remove_keys.begin(), remove_keys.end(), rng);

    std::vector<int> create_keys = remove_keys;
    std::shuffle(create_keys.begin(), create_keys.end(), rng);

    if (m)
        m->start();

    // Remove the node at each odd key, by giving its segment the value of
    // the segment before it.
    for (int key : remove_keys)
        db.insert(hints[key / 2], key, key + 1, key - 1);

    // Create the nodes again, by giving each segment its own value back.
    for (int key : create_keys)
        db.insert(hints[key / 2], key, key + 1, key);

    if (m)
        m->stop();

    return db;
}

/** Scattered tree shared by the cases that only read from it. */
const fst_type& scattered_tree()
{
    static fst_type db = make_scattered_tree();
    return db;
}

std::uint64_t churn(measurement& m)
{
    fst_type db = make_scattered_tree(&m);
    return tree_checksum(db);
}

std::uint64_t iterate_tree(const fst_type& db, measurement& m)
{
    std::uint64_t sum = 0;

    m.start();
    for (std::size_t pass = 0; pass < iterate_passes; ++pass)
    {
        // The following range-based for loop iterates over the entire leaf node
        // chain.
        for (const auto& node : db)
        {
            sum += static_cast<std::uint64_t>(node.first);
            sum += static_cast<std::uint64_t>(node.second);
        }
    }
    m.stop();

    return sum;
}

std::uint64_t iterate(measurement& m)
{
    return iterate_tree(ordered_tree<int>(), m);
}

std::uint64_t iterate_scattered(measurement& m)
{
    return iterate_tree(scattered_tree(), m);
}

void add_small_trees(std::vector<fst_type>& trees)
{
    trees.reserve(small_tree_count);

    for (std::size_t i = 0; i < small_tree_count; ++i)
        trees.emplace_back(0, 100, 0);
}

std::uint64_t small_trees_construct(measurement& m)
{
    std::vector<fst_type> trees;

    // The storage of the vector is allocated in the measured part on
    // purpose, so that the size of the tree object itself is part of the
    // byte counts.
    m.start();
    add_small_trees(trees);
    m.stop();

    std::uint64_t sum = 0;
    for (const fst_type& tree : trees)
        sum += tree.leaf_size();

    return sum;
}

std::uint64_t small_trees_destroy(measurement& m)
{
    std::vector<fst_type> trees;
    add_small_trees(trees);

    m.start();
    trees.clear();
    m.stop();

    return 0;
}

struct bench_entry
{
    std::string_view name;
    std::uint64_t (*run)(measurement&);
};

const bench_entry entries[] = {
    {"fill-back", fill_back<int>},
    {"fill-back-string", fill_back<std::string>},
    {"copy", copy_tree<int>},
    {"copy-string", copy_tree<std::string>},
    {"destroy", destroy_tree<int>},
    {"destroy-string", destroy_tree<std::string>},
    {"refill", refill},
    {"iterate", iterate},
    {"churn", churn},
    {"iterate-scattered", iterate_scattered},
    {"small-trees-construct", small_trees_construct},
    {"small-trees-destroy", small_trees_destroy},
};

template<typename T>
void print_metric(std::string_view name, std::string_view metric, T value)
{
    std::cout << name << ',' << metric << ',' << value << std::endl;
}

void print_time_metric(std::string_view name, std::string_view metric, double ms)
{
    std::ostringstream os;
    os << std::fixed << std::setprecision(3) << ms;
    std::cout << name << ',' << metric << ',' << os.str() << std::endl;
}

void check_checksum(const bench_entry& entry, std::uint64_t expected, std::uint64_t actual)
{
    if (actual == expected)
        return;

    std::cerr << entry.name << ": checksum differs between two runs" << std::endl;
    std::abort();
}

/**
 * Run one case 'repeat' times to measure the time, then once more to count
 * the allocations.
 */
void run_case(const bench_entry& entry, std::size_t repeat)
{
    std::vector<double> times;
    times.reserve(repeat);
    std::uint64_t checksum = 0;

    for (std::size_t i = 0; i < repeat; ++i)
    {
        measurement m;
        std::uint64_t this_checksum = entry.run(m);
        times.push_back(m.time_ms());

        if (i > 0)
            check_checksum(entry, checksum, this_checksum);

        checksum = this_checksum;
    }

    measurement m;
    m.count_allocations();
    check_checksum(entry, checksum, entry.run(m));

    std::sort(times.begin(), times.end());

    print_time_metric(entry.name, "time-min-ms", times.front());
    print_time_metric(entry.name, "time-median-ms", times[times.size() / 2]);
    print_metric(entry.name, "allocs", m.allocs().allocs);

    print_metric(entry.name, "peak-bytes", m.allocs().peak_bytes);
    print_metric(entry.name, "end-bytes", m.allocs().live_bytes);
    print_metric(entry.name, "checksum", checksum);
}

void build_shared_trees()
{
    ordered_tree<int>();
    ordered_tree<std::string>();
    scattered_tree();
}

void print_tree_sizes()
{
    print_metric("sizeof-tree", "int-int-bytes", sizeof(fst_type));
    print_metric("sizeof-tree", "int-string-bytes", sizeof(fst_string_type));
}

struct options
{
    /** Names of the cases to run, in the order to run them. */
    std::vector<std::string_view> scenarios;
    std::size_t repeat = 5;
    bool list = false;
    bool tree_sizes = false;
    bool header = true;
};

void print_usage(std::ostream& os)
{
    os << "Usage: test [--scenario <name>]... [--repeat <n>] [--no-header] [--list] [--tree-sizes]" << std::endl;
}

bool parse_options(int argc, char** argv, options& opts)
{
    for (int i = 1; i < argc; ++i)
    {
        std::string_view arg = argv[i];

        if (arg == "--list")
        {
            opts.list = true;
        }
        else if (arg == "--tree-sizes")
        {
            opts.tree_sizes = true;
        }
        else if (arg == "--no-header")
        {
            opts.header = false;
        }
        else if (arg == "--scenario" && i + 1 < argc)
        {
            opts.scenarios.push_back(argv[++i]);
        }
        else if (arg == "--repeat" && i + 1 < argc)
        {
            char* end = nullptr;
            unsigned long n = std::strtoul(argv[++i], &end, 10);
            if (*end != '\0' || n == 0)
                return false;

            opts.repeat = n;
        }
        else
        {
            return false;
        }
    }

    if (opts.scenarios.empty())
    {
        // No case is named.  Run all of them.
        opts.scenarios.reserve(std::size(entries));

        for (const bench_entry& entry : entries)
            opts.scenarios.push_back(entry.name);
    }

    return true;
}

const bench_entry* find_entry(std::string_view name)
{
    for (const bench_entry& entry : entries)
    {
        if (entry.name == name)
            return &entry;
    }

    return nullptr;
}

} // namespace

int main(int argc, char** argv)
{
    options opts;
    if (!parse_options(argc, argv, opts))
    {
        print_usage(std::cerr);
        return EXIT_FAILURE;
    }

    if (opts.list)
    {
        for (const bench_entry& entry : entries)
            std::cout << entry.name << std::endl;

        return EXIT_SUCCESS;
    }

    std::vector<const bench_entry*> selected;
    selected.reserve(opts.scenarios.size());

    for (std::string_view name : opts.scenarios)
    {
        const bench_entry* entry = find_entry(name);
        if (!entry)
        {
            std::cerr << "unknown scenario: " << name << std::endl;
            return EXIT_FAILURE;
        }

        selected.push_back(entry);
    }

    if (opts.header)
        std::cout << "case,metric,value" << std::endl;

    if (opts.tree_sizes)
    {
        print_tree_sizes();
        return EXIT_SUCCESS;
    }

    if (selected.size() > 1)
    {
        // Shared trees are built on first use.  With several cases, that
        // would place their nodes on a heap the earlier cases have already
        // used, so build them all now.  A single case builds only its own.
        build_shared_trees();
    }

    for (const bench_entry* entry : selected)
        run_case(*entry, opts.repeat);

    return EXIT_SUCCESS;
}

/* vim:set shiftwidth=4 softtabstop=4 expandtab: */
