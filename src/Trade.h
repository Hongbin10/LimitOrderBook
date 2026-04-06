#pragma once
#include <cstdint>

// ─────────────────────────────────────────────
// A Trade event is generated for each matched transaction
// In a real system, this will be sent to risk control, position systems, reporting systems, etc.
// Here we store it in a vector for convenient testing and verification
// ─────────────────────────────────────────────
struct Trade {
    uint64_t buy_order_id;
    uint64_t sell_order_id;
    double   price;       // Transaction price (based on the price of the order placer)
    uint64_t quantity;    // Quantity of this transaction
};