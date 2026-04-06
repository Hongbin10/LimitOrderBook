#pragma once
#include <cstdint>  // uint64_t
#include <string>

// ─────────────────────────────────────────────
// 订单方向：买 or 卖
// ─────────────────────────────────────────────
enum class Side { BUY, SELL };

// ─────────────────────────────────────────────
// 订单类型
//   Limit  = 指定价格，不成交就挂单等待
//   Market = 不指定价格，立即以最优价成交
// ─────────────────────────────────────────────
enum class OrderType { LIMIT, MARKET };

// ─────────────────────────────────────────────
// 一张订单的完整信息
//
// 为什么用 uint64_t 做 id？
//   → 高频场景下 id 会很大，int 会溢出
//   → uint64_t 可以支持 ~1.8×10^19 个订单
//
// 为什么 quantity 也用 uint64_t？
//   → 股数/合约数永远是正整数，不需要浮点
//
// 为什么 price 用 double？
//   → 简化实现；生产系统会用定点数避免浮点误差，
//     但入门阶段 double 够用，面试时说得出这个trade-off即可
// ─────────────────────────────────────────────
struct Order {
    uint64_t  id;
    Side      side;
    OrderType type;
    double    price;     // Market order 时此字段忽略
    uint64_t  quantity;  // 剩余未成交数量（成交后会减少）

    Order(uint64_t id, Side side, OrderType type, double price, uint64_t quantity)
        : id(id), side(side), type(type), price(price), quantity(quantity) {}
};
