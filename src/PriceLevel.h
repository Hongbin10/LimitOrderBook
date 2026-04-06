#pragma once
#include <list>
#include <cstdint>
#include "Order.h"

// ─────────────────────────────────────────────
// PriceLevel = Queue of all pending orders at the same price
//
// Why use std::list instead of std::vector?
//   → Need to cancel an order from the middle of the queue (O(1) deletion)
//   → Erasing from the middle of a vector is O(n), as all subsequent elements must be shifted
//   → list is a doubly linked list, erasing any node is O(1) (provided an iterator is already available)
//
// Why store list<Order> instead of list<Order*>?
//   → Let PriceLevel directly own the Order memory for clear lifetime management
//   → Using std::list iterators for cancellation offers the same efficiency as pointers
// ─────────────────────────────────────────────
struct PriceLevel {
    double price;
    std::list<Order> orders;  // Sorted by arrival time (first-in, first-out)

    // Total pending quantity: used to quickly assess liquidity during matching
    uint64_t total_quantity = 0;

    explicit PriceLevel(double price) : price(price) {}

    // Add a new order (appended to the end, following price-time priority)
    std::list<Order>::iterator add(Order order) {
        total_quantity += order.quantity;
        orders.push_back(std::move(order));
        return std::prev(orders.end());  // Return iterator, stored in order_index for O(1) cancellation
    }

    // Remove an order (either canceled or fully filled)
    void remove(std::list<Order>::iterator it) {
        total_quantity -= it->quantity;
        orders.erase(it);
    }

    bool empty() const { return orders.empty(); }
};