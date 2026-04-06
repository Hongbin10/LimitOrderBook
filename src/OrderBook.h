#pragma once
#include <map>
#include <unordered_map>
#include <list>
#include <vector>
#include <optional>
#include <functional>
#include <stdexcept>
#include <iostream>
#include "Order.h"
#include "PriceLevel.h"
#include "Trade.h"

// ─────────────────────────────────────────────
// OrderBook: The core of the entire system
//
// Two main internal structures:
//
//  bids_  → Buy order book
//    key:   price (double)
//    value: PriceLevel (queue of all buy orders at this price)
//    sorting: std::greater<double> = descending order, begin() = highest bid price
//
//  asks_  → Sell order book
//    key:   price (double)
//    value: PriceLevel
//    sorting: default ascending order, begin() = lowest ask price
//
//  Why use std::map instead of std::unordered_map?
//    → map uses a red-black tree internally, with automatically ordered keys
//    → Retrieving the best bid/ask directly via begin(), O(1)
//    → unordered_map is unordered; retrieving the best price requires O(n) traversal
//
//  order_index_ → Fast order lookup table
//    key:   order_id
//    value: {reference to PriceLevel in bids_/asks_, list iterator}
//    Purpose: Locate directly in O(1) time when canceling an order, without traversing the entire book
// ─────────────────────────────────────────────

// Structure for each entry in order_index_
struct OrderLocation {
    Side side;
    double price;
    std::list<Order>::iterator it;  // Points directly to the node in PriceLevel::orders
};

class OrderBook {
public:
    // ── Add a new order ──────────────────────────────
    // Returns all generated trade records
    std::vector<Trade> add_order(Order order) {
        std::vector<Trade> trades;

        if (order.type == OrderType::MARKET) {
            // Market order: match immediately, no resting order
            match(order, trades);
            // Any unfilled remaining quantity is discarded (market orders cannot rest in the book)
        } else {
            // Limit order: attempt to match first; any unfilled portion is placed in the book
            match(order, trades);
            if (order.quantity > 0) {
                place_limit(order);
            }
        }

        return trades;
    }

    // ── Cancel an order ──────────────────────────────────
    // Interview key point: Why can cancel be done in O(1)?
    //   → order_index_ stores an iterator pointing directly to the list node
    //   → std::list::erase(iterator) is O(1)
    //   → No need to traverse the entire book
    bool cancel_order(uint64_t order_id) {
        auto it = order_index_.find(order_id);
        if (it == order_index_.end()) {
            return false;  // Edge case: canceling a non-existent ID must not cause a crash
        }

        OrderLocation& loc = it->second;

        // bids_ and asks_ have different types (different comparators), so ternary operator cannot be used
        // Must handle separately
        if (loc.side == Side::BUY) {
            auto& level = bids_.at(loc.price);
            level.remove(loc.it);
            if (level.empty()) bids_.erase(loc.price);
        } else {
            auto& level = asks_.at(loc.price);
            level.remove(loc.it);
            if (level.empty()) asks_.erase(loc.price);
        }

        order_index_.erase(it);
        return true;
    }

    // ── Queries ──────────────────────────────────
    std::optional<double> best_bid() const {
        if (bids_.empty()) return std::nullopt;
        return bids_.begin()->first;
    }

    std::optional<double> best_ask() const {
        if (asks_.empty()) return std::nullopt;
        return asks_.begin()->first;
    }

    // Bid/ask spread, the most important figure for traders
    std::optional<double> spread() const {
        auto b = best_bid();
        auto a = best_ask();
        if (!b || !a) return std::nullopt;
        return *a - *b;
    }

    size_t order_count() const { return order_index_.size(); }

    // Print the current order book (for debugging)
    void print_top(int levels = 3) const {
        std::cout << "=== Order Book ===\n";
        std::cout << "  ASKS:\n";
        int i = 0;
        // Asks are in ascending order; print in reverse (higher prices on top)
        for (auto it = asks_.rbegin(); it != asks_.rend() && i < levels; ++it, ++i) {
            std::cout << "    " << it->first << "  qty=" << it->second.total_quantity << "\n";
        }
        std::cout << "  --- spread: ";
        auto s = spread();
        if (s) std::cout << *s; else std::cout << "N/A";
        std::cout << " ---\n";
        std::cout << "  BIDS:\n";
        i = 0;
        for (auto it = bids_.begin(); it != bids_.end() && i < levels; ++it, ++i) {
            std::cout << "    " << it->first << "  qty=" << it->second.total_quantity << "\n";
        }
        std::cout << "==================\n";
    }

private:
    // Bids in descending order (highest bid at begin())
    std::map<double, PriceLevel, std::greater<double>> bids_;
    // Asks in ascending order (lowest ask at begin())
    std::map<double, PriceLevel> asks_;
    // Global order index for O(1) cancellation
    std::unordered_map<uint64_t, OrderLocation> order_index_;

    // ── Place a resting limit order (unfilled portion of a limit order enters the book) ──
    void place_limit(const Order& order) {
        if (order.side == Side::BUY) {
            if (bids_.find(order.price) == bids_.end())
                bids_.emplace(order.price, PriceLevel(order.price));
            auto list_it = bids_.at(order.price).add(order);
            order_index_[order.id] = OrderLocation{ order.side, order.price, list_it };
        } else {
            if (asks_.find(order.price) == asks_.end())
                asks_.emplace(order.price, PriceLevel(order.price));
            auto list_it = asks_.at(order.price).add(order);
            order_index_[order.id] = OrderLocation{ order.side, order.price, list_it };
        }
    }

    // ── Single fill execution (take from the front of a PriceLevel queue) ───
    void do_fill(Order& incoming, PriceLevel& level, double best_price, std::vector<Trade>& trades) {
        auto& resting = level.orders.front();
        uint64_t fill_qty = std::min(incoming.quantity, resting.quantity);

        Trade trade;
        trade.price         = best_price;
        trade.quantity      = fill_qty;
        trade.buy_order_id  = (incoming.side == Side::BUY) ? incoming.id : resting.id;
        trade.sell_order_id = (incoming.side == Side::BUY) ? resting.id  : incoming.id;
        trades.push_back(trade);

        incoming.quantity         -= fill_qty;
        level.total_quantity      -= fill_qty;
        const_cast<Order&>(resting).quantity -= fill_qty;

        if (resting.quantity == 0) {
            order_index_.erase(resting.id);
            level.orders.pop_front();
        }
    }

    // ── Core matching logic ─────────────────────────
    void match(Order& incoming, std::vector<Trade>& trades) {
        // bids_/asks_ have different types; wrap with lambdas for a unified interface
        // Note: Template lambda used here, a C++20 feature; can also be replaced with if/else in C++17
        // Direct branching for clarity
        auto match_against_asks = [&]() {
            while (incoming.quantity > 0 && !asks_.empty()) {
                auto& [best_price, best_level] = *asks_.begin();
                if (incoming.type == OrderType::LIMIT && incoming.price < best_price) break;
                do_fill(incoming, const_cast<PriceLevel&>(best_level), best_price, trades);
                if (best_level.empty()) asks_.erase(asks_.begin());
            }
        };
        auto match_against_bids = [&]() {
            while (incoming.quantity > 0 && !bids_.empty()) {
                auto& [best_price, best_level] = *bids_.begin();
                if (incoming.type == OrderType::LIMIT && incoming.price > best_price) break;
                do_fill(incoming, const_cast<PriceLevel&>(best_level), best_price, trades);
                if (best_level.empty()) bids_.erase(bids_.begin());
            }
        };

        if (incoming.side == Side::BUY)  match_against_asks();
        else                              match_against_bids();
    }
};