#include <cassert>
#include <iostream>
#include <string>
#include "../src/OrderBook.h"

// ─────────────────────────────────────────────
// 极简测试框架（不依赖任何库）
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
// 测试 1：基本 limit order 挂单
// ─────────────────────────────────────────────
TEST(test_limit_order_no_match) {
    OrderBook book;
    // 只有买单，没有卖单 → 不会成交，直接挂单
    auto trades = book.add_order(Order{1, Side::BUY, OrderType::LIMIT, 100.0, 10});
    ASSERT(trades.empty());
    ASSERT_EQ(book.order_count(), 1);
    ASSERT(*book.best_bid() == 100.0);
}

// ─────────────────────────────────────────────
// 测试 2：完全成交（exact fill）
// ─────────────────────────────────────────────
TEST(test_full_match) {
    OrderBook book;
    book.add_order(Order{1, Side::BUY,  OrderType::LIMIT, 100.0, 10});
    auto trades = book.add_order(Order{2, Side::SELL, OrderType::LIMIT, 100.0, 10});

    ASSERT_EQ(trades.size(), 1);
    ASSERT_EQ(trades[0].quantity, 10);
    ASSERT_EQ(trades[0].price, 100.0);
    // 双方都完全成交，book 应为空
    ASSERT_EQ(book.order_count(), 0);
    ASSERT(!book.best_bid().has_value());
    ASSERT(!book.best_ask().has_value());
}

// ─────────────────────────────────────────────
// 测试 3：Partial fill（面试必考边界case）
// 买 10，卖方只有 6 → 成交 6，买方剩 4 留在 book
// ─────────────────────────────────────────────
TEST(test_partial_fill) {
    OrderBook book;
    book.add_order(Order{1, Side::BUY, OrderType::LIMIT, 100.0, 10});
    auto trades = book.add_order(Order{2, Side::SELL, OrderType::LIMIT, 100.0, 6});

    ASSERT_EQ(trades.size(), 1);
    ASSERT_EQ(trades[0].quantity, 6);   // 成交了 6
    ASSERT_EQ(book.order_count(), 1);   // 买单剩余 4 还在 book 里
    ASSERT(*book.best_bid() == 100.0);  // 还有买单
    ASSERT(!book.best_ask().has_value()); // 卖单完全消化
}

// ─────────────────────────────────────────────
// 测试 4：多价格档位 + 价格优先撮合
// book 里有 99 和 100 两个买价档位，新来的卖单应该先吃 100
// ─────────────────────────────────────────────
TEST(test_price_priority) {
    OrderBook book;
    book.add_order(Order{1, Side::BUY, OrderType::LIMIT,  99.0, 10});
    book.add_order(Order{2, Side::BUY, OrderType::LIMIT, 100.0, 10});

    // 卖单 price=99，能与 100 和 99 都匹配，但先撮合最高买价 100
    auto trades = book.add_order(Order{3, Side::SELL, OrderType::LIMIT, 99.0, 10});

    ASSERT_EQ(trades.size(), 1);
    ASSERT_EQ(trades[0].price, 100.0);  // 成交在 100，不是 99
    ASSERT_EQ(trades[0].buy_order_id, 2);
    ASSERT_EQ(book.order_count(), 1);   // 99 的买单还在
}

// ─────────────────────────────────────────────
// 测试 5：Cancel order（面试考 O(1) 原理）
// ─────────────────────────────────────────────
TEST(test_cancel_order) {
    OrderBook book;
    book.add_order(Order{1, Side::BUY, OrderType::LIMIT, 100.0, 10});
    ASSERT_EQ(book.order_count(), 1);

    bool ok = book.cancel_order(1);
    ASSERT(ok);
    ASSERT_EQ(book.order_count(), 0);
    // price level 应该被清空
    ASSERT(!book.best_bid().has_value());
}

// ─────────────────────────────────────────────
// 测试 6：边界case - cancel 不存在的 id
// 不能 crash，要 gracefully 返回 false
// ─────────────────────────────────────────────
TEST(test_cancel_nonexistent) {
    OrderBook book;
    bool ok = book.cancel_order(9999);
    ASSERT(!ok);  // 返回 false，不 crash
}

// ─────────────────────────────────────────────
// 测试 7：边界case - Price level 空了自动清除
// 成交后空 price level 不应留在 map 里
// ─────────────────────────────────────────────
TEST(test_empty_level_cleanup) {
    OrderBook book;
    book.add_order(Order{1, Side::BUY, OrderType::LIMIT, 100.0, 5});
    book.add_order(Order{2, Side::SELL, OrderType::LIMIT, 100.0, 5});
    // 完全成交后 best_bid 应为空
    ASSERT(!book.best_bid().has_value());
}

// ─────────────────────────────────────────────
// 测试 8：Market order 立即成交
// ─────────────────────────────────────────────
TEST(test_market_order) {
    OrderBook book;
    book.add_order(Order{1, Side::BUY, OrderType::LIMIT, 100.0, 10});
    // market 卖单，不指定价格，直接吃掉最高买价
    auto trades = book.add_order(Order{2, Side::SELL, OrderType::MARKET, 0.0, 10});

    ASSERT_EQ(trades.size(), 1);
    ASSERT_EQ(trades[0].quantity, 10);
    ASSERT_EQ(book.order_count(), 0);
}

// ─────────────────────────────────────────────
// 测试 9：跨多个 price level 的大单
// 买单 qty=25，吃掉 ask@101(10) + ask@102(10)，剩 5 挂单
// ─────────────────────────────────────────────
TEST(test_sweep_multiple_levels) {
    OrderBook book;
    book.add_order(Order{1, Side::SELL, OrderType::LIMIT, 101.0, 10});
    book.add_order(Order{2, Side::SELL, OrderType::LIMIT, 102.0, 10});

    auto trades = book.add_order(Order{3, Side::BUY, OrderType::LIMIT, 103.0, 25});

    ASSERT_EQ(trades.size(), 2);      // 两笔成交
    ASSERT_EQ(trades[0].price, 101.0); // 先吃最低卖价
    ASSERT_EQ(trades[1].price, 102.0);
    ASSERT_EQ(book.order_count(), 1);  // 剩余 5 挂在 bid@103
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
