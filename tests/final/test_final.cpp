// tests/final/test_final.cpp — YOUR TEST SUITE (spec §8).
//
// You need at least 20 tests. The 8 examples below are given and count:
//   Memory  (4): heap, lru, bst, ctx
//   Policy  (2): pol x2
//   Skills  (2): graph, index
// Write at least 12 more of your own, covering the list in spec §8.
// Name tests <area>_<what> with the areas heap, lru, bst, ctx, pol, graph,
// index, so the summary groups them.
//
//   ./build/test_final              run everything
//   ./build/test_final lru_         only tests whose names start with lru_
//   ./build/test_final =lru_evicts_least_recently_used    one test, exactly
//   ./build/test_final --list       list test names
//
// If a sanitizer error (ASan/UBSan) aborts the run, the tests after it do
// not run: rerun the failing test alone with =its_name and read the FIRST
// stack frame that is in your own file.
//
// CHECK_EQ(a, b) prints both values when it fails (vectors too), so prefer
// it over CHECK(a == b).
//
// Helpers you can use (tests/test_helpers.h): TempDir, write_text,
// write_skill, FixedPolicy, ScriptedConfirmer, LinesInput, StringOutput,
// parse_ok, args1. ManualClock is in policy/policy.h.

#include "../mini_test.h"
#include "../test_helpers.h"

#include "memory/context_builder.h"
#include "memory/memory_index.h"
#include "memory/memory_store.h"
#include "policy/policies.h"
#include "policy/policy_chain.h"
#include "skills/dep_graph.h"
#include "skills/skill_catalog.h"
#include "skills/skill_index.h"
#include "util/lru_cache.h"
#include "util/min_heap.h"

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <chrono>
#include <functional>
#include <iostream>
#include <random>

// =========================================================================
// Memory — 4 examples
// =========================================================================

// Example 1 (heap): items come back smallest first, duplicates included.
TEST(heap_pops_in_order) {
    MinHeap<int> h;
    for (int x : {5, 1, 4, 1, 3}) h.push(x);
    CHECK_EQ(h.size(), std::size_t{5});
    CHECK_EQ(h.top(), 1);
    std::vector<int> got;
    while (!h.empty()) got.push_back(h.pop());
    CHECK_EQ(got, (std::vector<int>{1, 1, 3, 4, 5}));
}

TEST(heap_top_k_edge_cases) {
    std::vector<int> numbers{5, 1, 9, 3, 7};

    CHECK_EQ(top_k(numbers, 2), (std::vector<int>{9, 7}));

    CHECK_EQ(top_k(numbers, 0), (std::vector<int>{}));

    CHECK_EQ(top_k(numbers, 10), (std::vector<int>{9, 7, 5, 3, 1}));
}

TEST(heap_empty_exceptions) {
    MinHeap<int> heap;

    bool top_error = false;
    bool pop_error = false;

    try {
        heap.top();
    }
    catch (const std::out_of_range&) {
        top_error = true;
    }

    try {
        heap.pop();
    }
    catch (const std::out_of_range&) {
        pop_error = true;
    }

    CHECK(top_error);
    CHECK(pop_error);
    CHECK(heap.empty());
}

TEST(heap_top_k_vs_sort_random) {
    std::mt19937 rng(309);
    std::uniform_int_distribution<int> dist(-1000000, 1000000);

    std::vector<int> numbers;

    for (int i = 0; i < 100000; ++i) {
        numbers.push_back(dist(rng));
    }

    std::vector<int> sorted = numbers;

    // Time top_k with k = 10
    auto start1 = std::chrono::steady_clock::now();
    auto result = top_k(numbers, 10);
    auto end1 = std::chrono::steady_clock::now();

    // Time a full sort
    auto start2 = std::chrono::steady_clock::now();
    std::sort(sorted.begin(), sorted.end(), std::greater<int>{});
    auto end2 = std::chrono::steady_clock::now();

    std::vector<int> expected(sorted.begin(), sorted.begin() + 10);
    CHECK_EQ(result, expected);

    auto top_time = std::chrono::duration_cast<std::chrono::microseconds>(end1 - start1).count();

    auto sort_time = std::chrono::duration_cast<std::chrono::microseconds>(end2 - start2).count();

    std::cout << "top_k (100000 items, k=10): " << top_time << " us\n";

    std::cout << "std::sort (100000 items): " << sort_time << " us\n";
}

// Example 2 (lru): the least recently USED entry is evicted, and get()
// counts as a use.
TEST(lru_evicts_least_recently_used) {
    LruCache<std::string, int> c(2);
    c.put("a", 1);
    c.put("b", 2);
    REQUIRE(c.get("a") != nullptr);   // "a" is now the most recent
    c.put("c", 3);                    // full: "b" must go
    CHECK(c.contains("a"));
    CHECK(!c.contains("b"));
    CHECK_EQ(c.keys_mru_to_lru(), (std::vector<std::string>{"c", "a"}));
    CHECK_EQ(c.stats().evictions, std::size_t{1});
}

TEST(lru_update_and_stats) {
    LruCache<std::string, int> cache(2);

    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("a", 10);

    CHECK_EQ(cache.size(), std::size_t{2});
    CHECK_EQ(cache.stats().evictions, std::size_t{0});

    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"a", "b"}));

    const int* value = cache.get("a");

    REQUIRE(value != nullptr);
    CHECK_EQ(*value, 10);

    CHECK(cache.get("missing") == nullptr);

    CHECK_EQ(cache.stats().hits, std::size_t{1});
    CHECK_EQ(cache.stats().misses, std::size_t{1});

    cache.clear();

    CHECK_EQ(cache.size(), std::size_t{0});
}

TEST(lru_capacity_limits) {
    LruCache<std::string, int> empty(0);

    empty.put("a", 1);

    CHECK_EQ(empty.size(), std::size_t{0});
    CHECK(!empty.contains("a"));

    LruCache<std::string, int> cache(1);

    cache.put("a", 1);
    cache.put("b", 2);

    CHECK(!cache.contains("a"));
    CHECK(cache.contains("b"));

    CHECK_EQ(cache.size(), std::size_t{1});
    CHECK_EQ(cache.stats().evictions, std::size_t{1});

    CHECK(cache.erase("b"));
    CHECK(!cache.erase("b"));
    CHECK_EQ(cache.size(), std::size_t{0});
}

TEST(lru_erase_positions) {
    LruCache<std::string, int> cache(4);

    cache.put("a", 1);
    cache.put("b", 2);
    cache.put("c", 3);
    cache.put("d", 4);

    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"d", "c", "b", "a"}));

    // Remove the head
    CHECK(cache.erase("d"));
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"c", "b", "a"}));

    // Remove a middle node
    CHECK(cache.erase("b"));
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"c", "a"}));

    // Remove the tail
    CHECK(cache.erase("a"));
    CHECK_EQ(cache.keys_mru_to_lru(), (std::vector<std::string>{"c"}));

    // Remove the last node
    CHECK(cache.erase("c"));
    CHECK(cache.keys_mru_to_lru().empty());
    CHECK_EQ(cache.size(), std::size_t{0});

    // Explicit removal should not count as eviction
    CHECK_EQ(cache.stats().evictions, std::size_t{0});
}

// Example 3 (bst): removing a node with two children keeps the tree sorted,
// keeps every other record, and lowers size() by exactly one.
TEST(bst_remove_two_children) {
    MemoryIndex t;
    for (std::uint64_t id : {50, 30, 70, 60, 80}) REQUIRE(t.insert(MemoryRecord{id, "m" + std::to_string(id)}));
    REQUIRE(t.remove(70));
    std::vector<std::uint64_t> ids;
    t.for_each_in_order([&](const MemoryRecord& r) { ids.push_back(r.id); });
    CHECK_EQ(ids, (std::vector<std::uint64_t>{30, 50, 60, 80}));
    CHECK(t.find(70) == nullptr);
    REQUIRE(t.find(80) != nullptr);
    CHECK_EQ(t.find(80)->text, std::string("m80"));
    CHECK_EQ(t.size(), std::size_t{4});
}

TEST(bst_duplicate_leaf_one_child) {
    MemoryIndex t;

    for (std::uint64_t id : {10, 5, 15, 3, 7, 12, 18, 11}) {
        REQUIRE(t.insert(MemoryRecord{id, "original"}));
    }

    CHECK_EQ(t.height(), std::size_t{4});

    CHECK(!t.insert(MemoryRecord{10, "duplicate"}));
    CHECK_EQ(t.size(), std::size_t{8});

    REQUIRE(t.find(10) != nullptr);
    CHECK_EQ(t.find(10)->text, std::string("original"));

    CHECK(t.remove(3));  // leaf
    CHECK(t.remove(12)); // one child

    CHECK(!t.remove(99));
    CHECK(t.find(3) == nullptr);
    CHECK(t.find(12) == nullptr);
    CHECK(t.find(11) != nullptr);

    std::vector<std::uint64_t> ids;

    t.for_each_in_order([&](const MemoryRecord& rec) {
        ids.push_back(rec.id);
    });

    CHECK_EQ(ids, (std::vector<std::uint64_t>{5, 7, 10, 11, 15, 18}));

    CHECK_EQ(t.size(), std::size_t{6});
    CHECK_EQ(t.height(), std::size_t{3});
}

TEST(bst_empty_and_root_removal) {
    MemoryIndex t;

    CHECK_EQ(t.size(), std::size_t{0});
    CHECK_EQ(t.height(), std::size_t{0});
    CHECK(t.find(10) == nullptr);
    CHECK(!t.remove(10));

    REQUIRE(t.insert(MemoryRecord{10, "root"}));

    CHECK_EQ(t.height(), std::size_t{1});

    CHECK(t.remove(10));
    CHECK_EQ(t.size(), std::size_t{0});
    CHECK_EQ(t.height(), std::size_t{0});

    REQUIRE(t.insert(MemoryRecord{10, "root"}));
    REQUIRE(t.insert(MemoryRecord{5, "left"}));

    CHECK(t.remove(10));
    REQUIRE(t.find(5) != nullptr);
    CHECK_EQ(t.size(), std::size_t{1});

    t.clear();
    t.clear();

    CHECK_EQ(t.size(), std::size_t{0});
    CHECK_EQ(t.height(), std::size_t{0});
}

TEST(bst_successor_with_right_child) {
    MemoryIndex t;

    for (std::uint64_t id : {50, 30, 80, 70, 90, 75}) {
        REQUIRE(t.insert(MemoryRecord{id, "test"}));
    }

    CHECK(t.remove(50));

    std::vector<std::uint64_t> ids;

    t.for_each_in_order([&](const MemoryRecord& rec) {
        ids.push_back(rec.id);
    });

    CHECK_EQ(ids, (std::vector<std::uint64_t>{30, 70, 75, 80, 90}));

    CHECK(t.find(50) == nullptr);
    CHECK(t.find(75) != nullptr);
    CHECK_EQ(t.size(), std::size_t{5});
}

TEST(bst_sequential_vs_shuffled_height) {
    MemoryIndex ordered;
    MemoryIndex shuffled;

    for (std::uint64_t id = 1; id <= 1000; ++id) {
        REQUIRE(ordered.insert(MemoryRecord{id, "memory"}));
    }

    std::vector<std::uint64_t> ids;

    for (std::uint64_t id = 1; id <= 1000; ++id) {
        ids.push_back(id);
    }

    std::mt19937 rng(309);
    std::shuffle(ids.begin(), ids.end(), rng);

    for (std::uint64_t id : ids) {
        REQUIRE(shuffled.insert(MemoryRecord{id, "memory"}));
    }

    CHECK_EQ(ordered.height(), std::size_t{1000});
    CHECK(shuffled.height() < ordered.height());

    std::cout << "BST sequential height: " << ordered.height() << "\n";

    std::cout << "BST shuffled height: " << shuffled.height() << "\n";
}

// Example 4 (ctx): the worked example in spec §4.4.
TEST(ctx_spec_example) {
    std::vector<ContextItem> items{
        {Role::System, 10, false},     // 0  protected
        {Role::User, 10, false},       // 1
        {Role::Assistant, 10, false},  // 2  dropped 3rd (oldest assistant)
        {Role::Tool, 10, false},       // 3  dropped 1st
        {Role::Assistant, 10, false},  // 4
        {Role::Tool, 10, false},       // 5  dropped 2nd
        {Role::User, 10, false},       // 6  recent: protected
        {Role::Assistant, 10, false}}; // 7  recent: protected
    ContextPlan p = select_context(items, 50, 2);
    CHECK_EQ(p.keep, (std::vector<std::size_t>{0, 1, 4, 6, 7}));
    CHECK_EQ(p.total_tokens, std::size_t{50});
    CHECK(!p.over_budget);
}

TEST(ctx_protected_over_budget) {
    std::vector<ContextItem> items{
        {Role::System, 7, false},
        {Role::Tool, 4, false},
        {Role::Assistant, 6, true},
        {Role::User, 2, false},
        {Role::Tool, 5, false},
        {Role::User, 8, false}
    };

    ContextPlan plan = select_context(items, 20, 1);

    CHECK_EQ(plan.keep, (std::vector<std::size_t>{0, 2, 5}));

    CHECK_EQ(plan.total_tokens, std::size_t{21});
    CHECK(plan.over_budget);
}

TEST(ctx_priority_and_recent_boundary) {
    std::vector<ContextItem> items{
        {Role::System, 4, false},
        {Role::Assistant, 4, false},
        {Role::Tool, 4, false},
        {Role::Tool, 4, false},
        {Role::Assistant, 4, false},
        {Role::User, 4, false},
        {Role::Tool, 4, false},
        {Role::User, 4, false}
    };

    ContextPlan plan = select_context(items, 20, 2);

    CHECK_EQ(plan.keep, (std::vector<std::size_t>{0, 4, 5, 6, 7}));

    CHECK_EQ(plan.total_tokens, std::size_t{20});
    CHECK(!plan.over_budget);

    ContextPlan plan2 = select_context(items, 10, 100);

    CHECK_EQ(plan2.keep.size(), std::size_t{8});
    CHECK_EQ(plan2.total_tokens, std::size_t{32});
    CHECK(plan2.over_budget);
}

// =========================================================================
// Policy — 2 examples
// =========================================================================

// Example 5 (pol): the sliding window. A request exactly `window` seconds
// after an allowed one no longer counts it.
TEST(pol_rate_limit_window_boundary) {
    ManualClock clock(100);
    RateLimitPolicy p(2, 10.0, clock);   // at most 2 per 10 s
    CommandRequest req;
    req.program = "ls";
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 100
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 101
    clock.advance(1);
    CHECK(p.evaluate(req).kind == Decision::Kind::Deny);    // t = 102: two in the window
    clock.advance(8);
    CHECK(p.evaluate(req).kind == Decision::Kind::Allow);   // t = 110: 100 has left (110 - 100 = 10)
    CHECK(p.tracked() <= 2u);
}

// Example 6 (pol): first Deny wins and later policies are not asked; with no
// Deny, the FIRST Ask is returned unchanged.
TEST(pol_chain_first_deny_stops_first_ask_wins) {
    auto ask1 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask1");
    auto ask2 = std::make_unique<FixedPolicy>(Decision::Kind::Ask, "ask2");
    PolicyChain chain;
    REQUIRE(chain.add(std::make_unique<FixedPolicy>(Decision::Kind::Allow, "ok")));
    REQUIRE(chain.add(std::move(ask1)));
    REQUIRE(chain.add(std::move(ask2)));
    CommandRequest req;
    req.program = "git";
    Decision d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Ask);
    CHECK_EQ(d.policy, std::string("ask1"));

    auto deny = std::make_unique<FixedPolicy>(Decision::Kind::Deny, "no");
    auto after = std::make_unique<FixedPolicy>(Decision::Kind::Allow, "after");
    FixedPolicy* after_ptr = after.get();   // still valid: the chain owns it now
    REQUIRE(chain.add(std::move(deny)));
    REQUIRE(chain.add(std::move(after)));
    d = chain.evaluate(req);
    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("no"));
    CHECK_EQ(after_ptr->calls, 0);     // never evaluated: the chain stopped at the Deny
}

TEST(pol_allowlist_patterns_confirm) {
    CommandRequest req;
    req.program = "git";
    req.args = {"status"};

    AllowlistPolicy allowlist({"git", "ls"});

    CHECK(allowlist.evaluate(req).kind == Decision::Kind::Allow);

    req.program = "rm";
    req.args = {"file.txt"};

    CHECK(allowlist.evaluate(req).kind == Decision::Kind::Deny);

    ArgumentPatternPolicy patterns({";", "rm -rf", ""});

    req.program = "ls";
    req.args = {"-l"};

    CHECK(patterns.evaluate(req).kind == Decision::Kind::Allow);

    req.program = "echo";
    req.args = {"hello;world"};

    CHECK(patterns.evaluate(req).kind == Decision::Kind::Deny);

    req.program = "rm";
    req.args = {"-rf", "/"};

    CHECK(patterns.evaluate(req).kind == Decision::Kind::Deny);

    ConfirmPolicy confirm({"git", "make"});

    req.program = "git";
    req.args = {"status"};

    CHECK(confirm.evaluate(req).kind == Decision::Kind::Ask);

    req.program = "ls";
    req.args = {};

    CHECK(confirm.evaluate(req).kind == Decision::Kind::Allow);
}

TEST(pol_nested_chain_and_empty) {
    CommandRequest req;
    req.program = "git";
    req.args = {"status"};

    // An empty chain should deny
    PolicyChain empty;

    Decision d = empty.evaluate(req);

    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(empty.size(), std::size_t{0});
    CHECK(!empty.add(nullptr));

    // Create an inner chain
    auto inner = std::make_unique<PolicyChain>();

    REQUIRE(inner->add(std::make_unique<FixedPolicy>(Decision::Kind::Ask, "inner-ask")));

    REQUIRE(inner->add(std::make_unique<FixedPolicy>(Decision::Kind::Deny, "inner-deny")));

    // Add the inner chain to an outer chain
    PolicyChain outer;

    REQUIRE(outer.add(std::make_unique<FixedPolicy>(Decision::Kind::Ask, "outer-ask")));

    REQUIRE(outer.add(std::move(inner)));

    auto after = std::make_unique<FixedPolicy>(Decision::Kind::Allow, "after");

    FixedPolicy* after_ptr = after.get();
    REQUIRE(outer.add(std::move(after)));

    d = outer.evaluate(req);

    CHECK(d.kind == Decision::Kind::Deny);
    CHECK_EQ(d.policy, std::string("inner-deny"));

    // The last policy should never be called
    CHECK_EQ(after_ptr->calls, 0);
}

// =========================================================================
// Skills — 2 examples
// =========================================================================

// Example 7 (graph): post-order load order, and a cycle message that lists
// only the nodes still on the DFS path (b is already finished).
TEST(graph_order_and_cycle_message) {
    DepGraph g;
    for (const char* n : {"a", "b", "c", "d"}) g.add_node(n);
    g.add_edge("a", "b");   // a requires b
    g.add_edge("a", "c");
    g.add_edge("b", "d");
    g.add_edge("c", "d");   // diamond: d is reached twice, but it is not a cycle
    std::vector<std::string> order;
    std::string error;
    REQUIRE(g.order_from("a", &order, &error));
    CHECK_EQ(order, (std::vector<std::string>{"d", "b", "c", "a"}));

    g.add_edge("c", "a");   // now a -> c -> a is a cycle
    CHECK(!g.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> c -> a"));
}

TEST(graph_missing_requirement_and_chain) {
    DepGraph g;

    CHECK(g.add_node("report"));
    CHECK(g.add_node("format"));
    CHECK(!g.add_node("report"));

    CHECK(g.add_edge("report", "format"));
    CHECK(g.add_edge("format", "parser"));

    std::vector<std::string> order;
    std::string error;

    // Parser has not been added yet
    CHECK(!g.order_from("report", &order, &error));
    CHECK_EQ(error, std::string("missing: parser (required by format)"));

    CHECK(g.add_node("parser"));

    REQUIRE(g.order_from("report", &order, &error));

    CHECK_EQ(order, (std::vector<std::string>{"parser", "format", "report"}));

    CHECK(!g.order_from("unknown", &order, &error));
    CHECK_EQ(error, std::string("unknown: unknown"));
}

TEST(graph_cycles_and_dependents_bfs) {
    DepGraph cycle;

    for (const char* name : {"a", "b", "c"}) {
        CHECK(cycle.add_node(name));
    }

    CHECK(cycle.add_edge("a", "b"));
    CHECK(cycle.add_edge("b", "c"));
    CHECK(cycle.add_edge("c", "a"));

    std::vector<std::string> order;
    std::string error;

    CHECK(!cycle.order_from("a", &order, &error));
    CHECK_EQ(error, std::string("cycle: a -> b -> c -> a"));

    DepGraph self;
    CHECK(self.add_node("solo"));
    CHECK(self.add_edge("solo", "solo"));

    CHECK(!self.order_from("solo", &order, &error));
    CHECK_EQ(error, std::string("cycle: solo -> solo"));

    // Create a graph for testing dependents
    DepGraph g;

    for (const char* name : {"root", "alpha", "beta", "gamma", "delta", "omega"}) {
        CHECK(g.add_node(name));
    }

    CHECK(g.add_edge("alpha", "root"));
    CHECK(g.add_edge("beta", "root"));
    CHECK(g.add_edge("gamma", "alpha"));
    CHECK(g.add_edge("gamma", "beta"));
    CHECK(g.add_edge("delta", "beta"));
    CHECK(g.add_edge("omega", "gamma"));

    CHECK_EQ(g.dependents("root"), (std::vector<std::string>{"alpha", "beta", "delta", "gamma", "omega"}));

    CHECK(g.dependents("unknown").empty());
}

// Example 8 (index): rank by number of distinct query words; ties go to the
// smaller doc id.
TEST(index_ranking_and_ties) {
    SkillIndex ix;
    ix.add(0, "format numbers");
    ix.add(1, "csv report with table and numbers");
    ix.add(2, "table format");
    ix.add(3, "unrelated");
    CHECK_EQ(ix.search("csv table numbers", 10), (std::vector<std::size_t>{1, 0, 2}));
    CHECK_EQ(ix.search("format table", 1), (std::vector<std::size_t>{2}));
    REQUIRE(ix.postings("numbers") != nullptr);
    CHECK_EQ(*ix.postings("numbers"), (std::vector<std::size_t>{0, 1}));
}

TEST(index_duplicates_and_empty_queries) {
    SkillIndex index;

    index.add(2, "APPLE apple Banana banana");
    index.add(4, "apple cherry");
    index.add(7, "banana cherry cherry");

    CHECK_EQ(index.word_count(), std::size_t{3});

    // Repeated words should only appear once per document
    REQUIRE(index.postings("apple") != nullptr);
    CHECK_EQ(*index.postings("apple"), (std::vector<std::size_t>{2, 4}));

    REQUIRE(index.postings("banana") != nullptr);
    CHECK_EQ(*index.postings("banana"), (std::vector<std::size_t>{2, 7}));

    CHECK(index.postings("missing") == nullptr);

    // Check ranking and duplicate query words
    CHECK_EQ(index.search("apple apple banana", 10), (std::vector<std::size_t>{2, 4, 7}));

    CHECK_EQ(index.search("banana cherry", 3), (std::vector<std::size_t>{7, 2, 4}));

    // Empty and invalid searches
    CHECK(index.search("", 5).empty());
    CHECK(index.search("unknown", 5).empty());
    CHECK(index.search("apple", 0).empty());
}

TEST(index_vs_linear_performance) {
    std::vector<std::size_t> sizes{100, 1000, 5000};
    std::string query = "csv table numbers";
    const int repetitions = 25;

    for (std::size_t n : sizes) {
        SkillIndex index;
        std::vector<std::string> docs;

        // Generate documents
        for (std::size_t i = 0; i < n; ++i) {
            std::string text = "programming data structures";

            if (i % 13 == 0) text += " csv";
            if (i % 17 == 0) text += " table";
            if (i % 19 == 0) text += " numbers";

            docs.push_back(text);
            index.add(i, text);
        }

        // Both searches should return the same results
        CHECK_EQ(index.search(query, 10), linear_search(docs, query, 10));

        std::size_t index_sum = 0;

        auto start1 = std::chrono::steady_clock::now();

        for (int i = 0; i < repetitions; ++i) {
            index_sum += index.search(query, 10).size();
        }

        auto end1 = std::chrono::steady_clock::now();

        std::size_t linear_sum = 0;

        auto start2 = std::chrono::steady_clock::now();

        for (int i = 0; i < repetitions; ++i) {
            linear_sum += linear_search(docs, query, 10).size();
        }

        auto end2 = std::chrono::steady_clock::now();

        CHECK_EQ(index_sum, linear_sum);

        double index_ms = std::chrono::duration<double, std::milli>(end1 - start1).count() / repetitions;

        double linear_ms = std::chrono::duration<double, std::milli>(end2 - start2).count() / repetitions;

        std::cout << n << " documents:\n";
        std::cout << "  Index: " << index_ms << " ms/query\n";
        std::cout << "  Linear: " << linear_ms << " ms/query\n";
    }
}

// =========================================================================
// Your tests (at least 12 more). Spec §8 lists what they must cover.
// =========================================================================

int main(int argc, char** argv) { return mt::run_all(argc, argv); }
