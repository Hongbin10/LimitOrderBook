#pragma once
#include <cstdint>  // uint64_t
#include <string>

// ─────────────────────────────────────────────
// Order side: buy or sell
// ─────────────────────────────────────────────
enum class Side { BUY, SELL };

// ─────────────────────────────────────────────
// Order type
//   Limit  = Specify a price; if not filled, wait in the order book
//   Market = No specified price; fill immediately at the best available price
// ─────────────────────────────────────────────
enum class OrderType { LIMIT, MARKET };

// ─────────────────────────────────────────────
// Complete information for a single order
//
// Why use uint64_t for the ID?
//   → IDs can become extremely large in high-frequency scenarios, causing int overflow
//   → uint64_t supports up to approximately 1.8×10^19 orders
//
// Why use uint64_t for quantity?
//   → Share/contract counts are always positive integers; floating-point is unnecessary
//
// Why use double for price?
//   → Simplifies implementation; production systems use fixed-point numbers to avoid floating-point errors,
//     but double is sufficient for introductory use. Being able to explain this trade-off in an interview is acceptable
// ─────────────────────────────────────────────
struct Order {
    uint64_t  id;
    Side      side;
    OrderType type;
    double    price;     // Ignored for market orders
    uint64_t  quantity;  // Remaining unfilled quantity (decreases after partial fills)

    Order(uint64_t id, Side side, OrderType type, double price, uint64_t quantity)
        : id(id), side(side), type(type), price(price), quantity(quantity) {}
};