#pragma once

#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "../data_structures/order.hpp"
#include "../data_structures/trade.hpp"

class IOrderStore {
    public:
        virtual ~IOrderStore() = default;

        virtual void enqueue(std::shared_ptr<Order>& order) const = 0;

        virtual std::optional<std::shared_ptr<Order>> get(std::string_view order_id) = 0;

        virtual std::vector<std::shared_ptr<Order>> get_all() = 0;
};

class ITradeStore {
    public:
        virtual ~ITradeStore() = default;

        virtual void enqueue(Trade& trade) const = 0;
};
