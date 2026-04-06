#include <iostream>
#include "src/OrderBook.h"

int main() {
    OrderBook book;
    uint64_t next_id = 1;

    std::cout << "\n── 建立初始盘口 ──\n";
    // 买单
    book.add_order(Order{next_id++, Side::BUY, OrderType::LIMIT,  99.0, 20});
    book.add_order(Order{next_id++, Side::BUY, OrderType::LIMIT, 100.0, 15});
    book.add_order(Order{next_id++, Side::BUY, OrderType::LIMIT, 100.0, 10}); // 同价格第二张
    // 卖单
    book.add_order(Order{next_id++, Side::SELL, OrderType::LIMIT, 101.0, 12});
    book.add_order(Order{next_id++, Side::SELL, OrderType::LIMIT, 102.0, 20});
    book.print_top();

    std::cout << "\n── 新来一张买单 price=101，qty=20（会吃掉 ask@101） ──\n";
    auto trades = book.add_order(Order{next_id++, Side::BUY, OrderType::LIMIT, 101.0, 20});
    for (auto& t : trades) {
        std::cout << "  成交: price=" << t.price << " qty=" << t.quantity
                  << " (buy#" << t.buy_order_id << " x sell#" << t.sell_order_id << ")\n";
    }
    book.print_top();

    std::cout << "\n── 撤掉 id=1 的买单（bid@99） ──\n";
    book.cancel_order(1);
    book.print_top();

    return 0;
}
