#include <cassert>
#include <iostream>
#include <string>
#include "../src/OrderBook.h"

// ─────────────────────────────────────────────
// Minimal test framework (no external dependencies)
// ─────────────────────────────────────────────
int tests_run = 0, tests_passed = 0;

#define TEST(name) void name()
#define RUN(name)  do { \
    tests_run++; \
    try { name(); tests_passed++; std::cout << "  ✓ " #name "\n"; } \
    catch (std::exception& e) { std::cout << "  ✗ " #name ": " << e.what() << "\n"; } \
} while(0)

#define ASSERT(cond) do { if (!(cond)) throw std::runtime_error("ASSERT failed: " #cond); } while(0)
#define ASSERT_EQ(a, b) do { if ((a) != (b)) throw std::runtime_error( \
    std::string("ASSERT_EQ: ") + std::to_string(a) + " != " + std::to_string(b)); } while(0)

// ─────────────────────────────────────────────
// Test 1: Basic limit order placement without matching
// ─────────────────────────────────────────────
TEST(test_limit_order_no_match) {
    OrderBook book;
    // Only buy orders, no sell orders → no execution, order added to book
    auto trades = book.add_order(Order{1, Side::BUY, OrderType::LIMIT, 100.0, 10});
    ASSERT(trades.empty());
    ASSERT_EQ(book.order_count(), 1);
    ASSERT(*book.best_bid() == 100.0);
}

// ─────────────────────────────────────────────
// Test 2: Full execution (exact fill)
// ─────────────────────────────────────────────
TEST(test_full_match) {
    OrderBook book;
    book.add_order(Order{1, Side::BUY,  OrderType::LIMIT, 100.0, 10});
    auto trades = book.add_order(Order{2, Side::SELL, OrderType::LIMIT, 100.0, 10});

    ASSERT_EQ(trades.size(), 1);
    ASSERT_EQ(trades[0].quantity, 10);
    ASSERT_EQ(trades[0].price, 100.0);
    // Both orders fully filled, book should be empty
    ASSERT_EQ(book.order_count(), 0);
    ASSERT(!book.best_bid().has_value());
    ASSERT(!book.best_ask().has_value());
}

// ─────────────────────────────────────────────
// Test 3: Partial fill (common edge case in interviews)
// Buy 10, seller only has 6 → 6 filled, buyer's remaining 4 stays in book
// ─────────────────────────────────────────────
TEST(test_partial_fill) {
    OrderBook book;
    book.add_order(Order{1, Side::BUY, OrderType::LIMIT, 100.0, 10});
    auto trades = book.add_order(Order{2, Side::SELL, OrderType::LIMIT, 100.0, 6});

    ASSERT_EQ(trades.size(), 1);
    ASSERT_EQ(trades[0].quantity, 6);   // 6 filled
    ASSERT_EQ(book.order_count(), 1);   // Remaining 4 of buy order in book
    ASSERT(*book.best_bid() == 100.0);  // Buy order still exists
    ASSERT(!book.best_ask().has_value()); // Sell order fully consumed
}

// ─────────────────────────────────────────────
// Test 4: Multiple price levels + price-priority matching
// Book has buy levels at 99 and 100; new sell order matches highest bid (100) first
// ─────────────────────────────────────────────
TEST(test_price_priority) {
    OrderBook book;
    book.add_order(Order{1, Side::BUY, OrderType::LIMIT,  99.0, 10});
    book.add_order(Order{2, Side::BUY, OrderType::LIMIT, 100.0, 10});

    // Sell order at 99 can match both 100 and 99, but matches highest bid 100 first
    auto trades = book.add_order(Order{3, Side::SELL, OrderType::LIMIT, 99.0, 10});

    ASSERT_EQ(trades.size(), 1);
    ASSERT_EQ(trades[0].price, 100.0);  // Executed at 100, not 99
    ASSERT_EQ(trades[0].buy_order_id, 2);
    ASSERT_EQ(book.order_count(), 1);   // Buy order at 99 remains
}

// ─────────────────────────────────────────────
// Test 5: Cancel order (O(1) mechanism often tested in interviews)
// ─────────────────────────────────────────────
TEST(test_cancel_order) {
    OrderBook book;
    book.add_order(Order{1, Side::BUY, OrderType::LIMIT, 100.0, 10});
    ASSERT_EQ(book.order_count(), 1);

    bool ok = book.cancel_order(1);
    ASSERT(ok);
    ASSERT_EQ(book.order_count(), 0);
    // Price level should be cleared
    ASSERT(!book.best_bid().has_value());
}

// ─────────────────────────────────────────────
// Test 6: Edge case - cancel non-existent order ID
// Should not crash; return false gracefully
// ─────────────────────────────────────────────
TEST(test_cancel_nonexistent) {
    OrderBook book;
    bool ok = book.cancel_order(9999);
    ASSERT(!ok);  // Return false, no crash
}

// ─────────────────────────────────────────────
// Test 7: Edge case - automatic cleanup of empty price levels
// Empty price levels should not remain in the map after execution
// ─────────────────────────────────────────────
TEST(test_empty_level_cleanup) {
    OrderBook book;
    book.add_order(Order{1, Side::BUY, OrderType::LIMIT, 100.0, 5});
    book.add_order(Order{2, Side::SELL, OrderType::LIMIT, 100.0, 5});
    // Best bid should be empty after full execution
    ASSERT(!book.best_bid().has_value());
}

// ─────────────────────────────────────────────
// Test 8: Immediate execution of market order
// ─────────────────────────────────────────────
TEST(test_market_order) {
    OrderBook book;
    book.add_order(Order{1, Side::BUY, OrderType::LIMIT, 100.0, 10});
    // Market sell order with no specified price; takes best bid directly
    auto trades = book.add_order(Order{2, Side::SELL, OrderType::MARKET, 0.0, 10});

    ASSERT_EQ(trades.size(), 1);
    ASSERT_EQ(trades[0].quantity, 10);
    ASSERT_EQ(book.order_count(), 0);
}

// ─────────────────────────────────────────────
// Test 9: Large order sweeping multiple price levels
// Buy order qty=25 fills ask@101(10) + ask@102(10), remaining 5 posted to book
// ─────────────────────────────────────────────
TEST(test_sweep_multiple_levels) {
    OrderBook book;
    book.add_order(Order{1, Side::SELL, OrderType::LIMIT, 101.0, 10});
    book.add_order(Order{2, Side::SELL, OrderType::LIMIT, 102.0, 10});

    auto trades = book.add_order(Order{3, Side::BUY, OrderType::LIMIT, 103.0, 25});

    ASSERT_EQ(trades.size(), 2);      // Two trades executed
    ASSERT_EQ(trades[0].price, 101.0); // Takes lowest ask first
    ASSERT_EQ(trades[1].price, 102.0);
    ASSERT_EQ(book.order_count(), 1);  // Remaining 5 posted at bid@103
}

// ─────────────────────────────────────────────
int main() {
    std::cout << "\n=== Order Book Tests ===\n\n";
    RUN(test_limit_order_no_match);
    RUN(test_full_match);
    RUN(test_partial_fill);
    RUN(test_price_priority);
    RUN(test_cancel_order);
    RUN(test_cancel_nonexistent);
    RUN(test_empty_level_cleanup);
    RUN(test_market_order);
    RUN(test_sweep_multiple_levels);

    std::cout << "\n" << tests_passed << "/" << tests_run << " tests passed\n\n";
    return (tests_passed == tests_run) ? 0 : 1;
}
