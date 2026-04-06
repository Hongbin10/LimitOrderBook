#pragma once
#include <list>
#include <cstdint>
#include "Order.h"

// ─────────────────────────────────────────────
// PriceLevel = 同一价格的所有挂单队列
//
// 为什么用 std::list 而不是 std::vector？
//   → 需要从队列中间 cancel 某个订单（O(1) 删除）
//   → vector 删除中间元素是 O(n)，要移动后面所有元素
//   → list 是双向链表，删除任意节点是 O(1)（前提是已有迭代器）
//
// 为什么存 list<Order> 而不是 list<Order*>？
//   → 让 PriceLevel 直接拥有 Order 的内存，生命周期清晰
//   → 用 std::list 的 iterator 做 cancel，效率和指针一样
// ─────────────────────────────────────────────
struct PriceLevel {
    double price;
    std::list<Order> orders;  // 按到达时间排序（先进先出）

    // 总挂单量：matching 时用来快速判断流动性
    uint64_t total_quantity = 0;

    explicit PriceLevel(double price) : price(price) {}

    // 加入一张新订单（排到队尾，price-time 优先级）
    std::list<Order>::iterator add(Order order) {
        total_quantity += order.quantity;
        orders.push_back(std::move(order));
        return std::prev(orders.end());  // 返回迭代器，存入 order_index 用于 O(1) cancel
    }

    // 移除一张订单（cancel 或成交完毕）
    void remove(std::list<Order>::iterator it) {
        total_quantity -= it->quantity;
        orders.erase(it);
    }

    bool empty() const { return orders.empty(); }
};
