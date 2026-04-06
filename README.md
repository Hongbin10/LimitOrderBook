# order-book-cpp

A limit order book engine implemented in C++17.

## Build & Run

```bash
mkdir build && cd build
cmake ..
make

# 运行 demo
./order_book

# 运行所有测试
./run_tests
```

## 文件结构

```
src/
  Order.h       → 订单数据结构
  PriceLevel.h  → 同价格挂单队列
  Trade.h       → 成交事件
  OrderBook.h   → 核心引擎（撮合、cancel、查询）
tests/
  test_orderbook.cpp → 9个测试，覆盖所有边界case
main.cpp        → 可运行的 demo
```

## 面试时可以讲的设计决策

| 问题 | 回答 |
|------|------|
| 为什么 bid/ask 用 `std::map`？ | 红黑树自动有序，`begin()` 拿最优价 O(1) |
| 为什么 cancel 是 O(1)？ | `order_index_` 存了直接指向 list 节点的 iterator |
| 为什么同价格的订单用 `std::list`？ | 从中间删除是 O(1)，vector 删中间是 O(n) |
| 成交价格怎么确定？ | 以挂单方（resting order）的价格成交 |
| price 为什么用 double？ | 简化实现；生产环境用定点数避免浮点误差 |
