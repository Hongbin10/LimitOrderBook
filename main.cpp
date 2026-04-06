#include <iostream>
#include "src/OrderBook.h"

int main() {
    OrderBook book;
    uint64_t next_id = 1;

    std::cout << "\n── Building Initial Order Book ──\n";
    // Buy orders
    book.add_order(Order{next_id++, Side::BUY, OrderType::LIMIT,  99.0, 20});
    book.add_order(Order{next_id++, Side::BUY, OrderType::LIMIT, 100.0, 15});
    book.add_order(Order{next_id++, Side::BUY, OrderType::LIMIT, 100.0, 10}); // Second order at the same price
    // Sell orders
    book.add_order(Order{next_id++, Side::SELL, OrderType::LIMIT, 101.0, 12});
    book.add_order(Order{next_id++, Side::SELL, OrderType::LIMIT, 102.0, 20});
    book.print_top();

    std::cout << "\n── New buy order arrives: price=101, qty=20 (will take ask@101) ──\n";
    auto trades = book.add_order(Order{next_id++, Side::BUY, OrderType::LIMIT, 101.0, 20});
    for (auto& t : trades) {
        std::cout << "  Trade executed: price=" << t.price << " qty=" << t.quantity
                  << " (buy#" << t.buy_order_id << " x sell#" << t.sell_order_id << ")\n";
    }
    book.print_top();

    std::cout << "\n── Canceling buy order with id=1 (bid@99) ──\n";
    book.cancel_order(1);
    book.print_top();

    return 0;
}