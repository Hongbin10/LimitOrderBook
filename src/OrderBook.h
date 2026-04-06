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
// OrderBook：整个系统的核心
//
// 内部两个主要结构：
//
//  bids_  → 买单簿
//    key:   价格（double）
//    value: PriceLevel（该价格的所有买单队列）
//    排序:  std::greater<double> = 降序，begin() = 最高买价
//
//  asks_  → 卖单簿
//    key:   价格（double）
//    value: PriceLevel
//    排序:  默认升序，begin() = 最低卖价
//
//  为什么用 std::map 而不是 std::unordered_map？
//    → map 内部红黑树，key 自动有序
//    → 取 best bid/ask 直接 begin()，O(1)
//    → unordered_map 无序，取最优价需要 O(n) 遍历
//
//  order_index_ → 订单快速查找表
//    key:   order_id
//    value: {指向 bids_/asks_ 中 PriceLevel 的引用, list iterator}
//    用途:  cancel order 时 O(1) 直接定位，不用遍历整个 book
// ─────────────────────────────────────────────

// order_index_ 里每条记录的结构
struct OrderLocation {
    Side side;
    double price;
    std::list<Order>::iterator it;  // 直接指向 PriceLevel::orders 里的节点
};

class OrderBook {
public:
    // ── 新增订单 ──────────────────────────────
    // 返回产生的所有成交记录
    std::vector<Trade> add_order(Order order) {
        std::vector<Trade> trades;

        if (order.type == OrderType::MARKET) {
            // Market order：立即撮合，不挂单
            match(order, trades);
            // 剩余未成交部分直接丢弃（market order 不能挂单等待）
        } else {
            // Limit order：先尝试撮合，撮合不完的部分挂单
            match(order, trades);
            if (order.quantity > 0) {
                place_limit(order);
            }
        }

        return trades;
    }

    // ── 撤单 ──────────────────────────────────
    // 面试考点：为什么 cancel 能做到 O(1)？
    //   → order_index_ 存了直接指向 list 节点的 iterator
    //   → std::list 的 erase(iterator) 是 O(1)
    //   → 不需要遍历整个 book
    bool cancel_order(uint64_t order_id) {
        auto it = order_index_.find(order_id);
        if (it == order_index_.end()) {
            return false;  // 边界case：cancel 不存在的 id，不能 crash
        }

        OrderLocation& loc = it->second;

        // bids_ 和 asks_ 类型不同（comparator 不同），不能用三目运算符
        // 必须分开处理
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

    // ── 查询 ──────────────────────────────────
    std::optional<double> best_bid() const {
        if (bids_.empty()) return std::nullopt;
        return bids_.begin()->first;
    }

    std::optional<double> best_ask() const {
        if (asks_.empty()) return std::nullopt;
        return asks_.begin()->first;
    }

    // bid/ask spread，交易员最关心的数字
    std::optional<double> spread() const {
        auto b = best_bid();
        auto a = best_ask();
        if (!b || !a) return std::nullopt;
        return *a - *b;
    }

    size_t order_count() const { return order_index_.size(); }

    // 打印当前盘口（调试用）
    void print_top(int levels = 3) const {
        std::cout << "=== Order Book ===\n";
        std::cout << "  ASKS:\n";
        int i = 0;
        // asks 升序，打印时反向（高价在上）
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
    // bids 降序（最高买价在 begin()）
    std::map<double, PriceLevel, std::greater<double>> bids_;
    // asks 升序（最低卖价在 begin()）
    std::map<double, PriceLevel> asks_;
    // 全局订单索引：O(1) cancel
    std::unordered_map<uint64_t, OrderLocation> order_index_;

    // ── 挂单（limit order 未成交部分进入 book）──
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

    // ── 单次撮合（从一个 PriceLevel 的队头吃） ───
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

    // ── 撮合核心逻辑 ─────────────────────────
    void match(Order& incoming, std::vector<Trade>& trades) {
        // bids_/asks_ 类型不同，用 lambda 包一层统一接口
        // 注意：这里用模板 lambda，C++20 特性，C++17 也可以用下面的 if/else 替代
        // 为清晰起见直接分支处理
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
