# Limit-Order-Book-cpp

A limit order book engine implemented in C++17.

## Build & Run

```bash
mkdir build && cd build
cmake ..
make

# Run the demo
./order_book

# Run all tests
./run_tests
```

## File structure

```
src/
  Order.h       → Order data structure
  PriceLevel.h  → Order queue at the same price level
  Trade.h       → Trade event
  OrderBook.h   → Core engine (matching, cancellation, querying)
tests/
  test_orderbook.cpp → 9 test cases covering edge cases
main.cpp        → Runnable demo
```

## Design Decisions

| Question | Answer |
|------|------|
| Why use `std::map` for bid/ask? | Red-black tree maintains automatic ordering; optimal price can be retrieved via `begin()` in O(1) time |
| Why is cancel an O(1) operation? | `order_index_` stores iterators pointing directly to list nodes |
| Why use `std::list` for orders at the same price? | Deletion from the middle is O(1), whereas vector deletion from the middle is O(n) |
| How is the trade price determined? | Trades are executed at the price of the resting order |
| Why is `double` used for price? | To simplify implementation; fixed-point numbers should be used in production to avoid floating-point errors |
