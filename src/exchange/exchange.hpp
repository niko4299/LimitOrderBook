#pragma once

#include<unordered_map>
#include<string>
#include<memory>
#include<optional>
#include<vector>
#include<atomic>
#include<ctime>

#include <seastar/core/future.hh>
#include <seastar/core/gate.hh>
#include <seastar/core/timer.hh>

#include "../orderbook/orderbook.hpp"
#include "../repository/stores.hpp"
#include "../data_structures/enums.hpp"
#include "../utils/time.hpp"

class Exchange final {
    static constexpr int opening_h = 9;
    static constexpr int opening_m = 30;

    static constexpr int closing_h = 17;
    static constexpr int closing_m = 30;

    public:
        Exchange(
            std::vector<std::pair<std::string,float>>& instruments_info,
            std::shared_ptr<IOrderStore> order_repository,
            std::shared_ptr<ITradeStore> trade_repository,
            bool ignore_working_hours = false
        );

        ~Exchange() = default;

        seastar::future<OrderStatus> add_order(std::string_view instrument, std::shared_ptr<Order>&& order);

        seastar::future<OrderStatus> modify_order(std::string_view instrument, std::shared_ptr<Order>&& order);

        seastar::future<OrderStatus> cancel_order(std::string_view instrument, std::string_view order_id);

        bool add_instrument(std::string_view instrument, float starting_price);

        bool instrument_exists(std::string_view instrument);

        bool is_working();

        std::optional<std::shared_ptr<Order>> get_order(std::string_view order_id);

        seastar::future<Snapshot> get_orderbook_snapshot(std::string_view instrument);

        seastar::future<> check_date_orders();

        seastar::future<> stop();

    private:
        unsigned owner_shard(std::size_t idx);

        void schedule_session_event();

        void on_session_event(bool open);

        std::unordered_map<std::string_view, std::size_t> _instrument_idx{};
        std::vector<std::unique_ptr<OrderBook>> _orderbooks;
        std::shared_ptr<IOrderStore> _order_repo;
        std::shared_ptr<ITradeStore> _trade_repo;
        seastar::timer<> _session_timer;
        seastar::gate _gate;
        std::atomic<bool> _working{false};
};
