#pragma once
#include <cstdint>

// ─────────────────────────────────────────────
// 每次撮合成交，生成一个 Trade 事件
// 真实系统里这会发给风控、持仓系统、报表系统等
// 这里我们存进一个 vector 方便测试验证
// ─────────────────────────────────────────────
struct Trade {
    uint64_t buy_order_id;
    uint64_t sell_order_id;
    double   price;       // 成交价（以挂单方价格为准）
    uint64_t quantity;    // 本次成交数量
};
