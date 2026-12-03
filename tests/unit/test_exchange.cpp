#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include <seastar/core/app-template.hh>
#include <seastar/core/smp.hh>
#include <seastar/core/thread.hh>

#include "../../src/exchange/exchange.hpp"

class FakeOrderStore : public IOrderStore {
    public:
        void enqueue(std::shared_ptr<Order>& order) const override {
            std::lock_guard lock(_mutex);
            _orders[order->get_id()] = order->clone();
        }

        std::optional<std::shared_ptr<Order>> get(std::string_view order_id) override {
            std::lock_guard lock(_mutex);
            auto order = _orders.find(std::string(order_id));
            if (order == _orders.end()) {
                return std::nullopt;
            }

            return order->second;
        }

        std::vector<std::shared_ptr<Order>> get_all() override {
            return {};
        }

    private:
        mutable std::mutex _mutex;
        mutable std::unordered_map<std::string, std::shared_ptr<Order>> _orders;
};

class FakeTradeStore : public ITradeStore {
    public:
        void enqueue(Trade& trade) const override {
            std::lock_guard lock(_mutex);
            _trades.push_back(trade);
        }

        std::size_t size() const {
            std::lock_guard lock(_mutex);
            return _trades.size();
        }

    private:
        mutable std::mutex _mutex;
        mutable std::vector<Trade> _trades;
};

class ExchangeTest : public ::testing::Test {
    protected:
        virtual void SetUp() {
            _order_repository = std::make_shared<FakeOrderStore>();
            _trade_repository = std::make_shared<FakeTradeStore>();
            _exchange = std::make_shared<Exchange>(_instruments_info, _order_repository, _trade_repository, true);
        }

        virtual void TearDown() {
            _exchange->stop().get();
        }

    std::vector<std::pair<std::string, float>> _instruments_info{{"AAPL", 1000.0}, {"GOOGL", 1000.0}};
    std::shared_ptr<FakeOrderStore> _order_repository;
    std::shared_ptr<FakeTradeStore> _trade_repository;
    std::shared_ptr<Exchange> _exchange;
};

TEST_F(ExchangeTest, AddOrder) {
    auto order = std::make_shared<Order>("order_id", "AAPL", "test_user",100.5,1000.02,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    auto status = _exchange->add_order("AAPL", std::move(order)).get();

    ASSERT_EQ(status, OrderStatus::ACCEPTED);
    ASSERT_TRUE(_exchange->get_order("order_id").has_value());
}

TEST_F(ExchangeTest, CancelOrder) {
    auto order = std::make_shared<Order>("order_id", "AAPL","test_user",100.5,1000.02,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _exchange->add_order("AAPL", std::move(order)).get();

    ASSERT_EQ(_exchange->cancel_order("AAPL", "order_id").get(), OrderStatus::CANCELLED);
    ASSERT_EQ(_exchange->cancel_order("AAPL", "order_id").get(), OrderStatus::NOT_FOUND);

    auto maybe_order = _exchange->get_order("order_id");
    ASSERT_TRUE(maybe_order.has_value());
    ASSERT_TRUE(maybe_order.value()->is_cancelled());
}

TEST_F(ExchangeTest, ModifyOrder) {
    auto order = std::make_shared<Order>("order_id", "AAPL","test_user",100.5,1000.02,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _exchange->add_order("AAPL", std::move(order)).get();

    auto new_qty = 103.5;
    auto modify_order = std::make_shared<Order>("order_id", "AAPL","test_user", new_qty,1000.02,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    ASSERT_EQ(_exchange->modify_order("AAPL", std::move(modify_order)).get(), OrderStatus::MODIFIED);

    auto maybe_order = _exchange->get_order("order_id");
    ASSERT_TRUE(maybe_order.has_value());
    ASSERT_EQ(maybe_order.value()->get_qty(), new_qty);
}

TEST_F(ExchangeTest, InstrumentsAreSeparate) {
    auto sell_order = std::make_shared<Order>("sell_id", "AAPL","test_user",10,100,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _exchange->add_order("AAPL", std::move(sell_order)).get();

    auto buy_order = std::make_shared<Order>("buy_id", "GOOGL","test_user",10,100,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
    ASSERT_EQ(_exchange->add_order("GOOGL", std::move(buy_order)).get(), OrderStatus::ACCEPTED);
    ASSERT_EQ(_trade_repository->size(), 0);

    auto aapl_snapshot = _exchange->get_orderbook_snapshot("AAPL").get();
    ASSERT_EQ(aapl_snapshot.asks.size(), 1);
    ASSERT_EQ(aapl_snapshot.bids.size(), 0);

    auto googl_snapshot = _exchange->get_orderbook_snapshot("GOOGL").get();
    ASSERT_EQ(googl_snapshot.asks.size(), 0);
    ASSERT_EQ(googl_snapshot.bids.size(), 1);

    auto matching_order = std::make_shared<Order>("buy_id_2", "AAPL","test_user",10,100,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
    ASSERT_EQ(_exchange->add_order("AAPL", std::move(matching_order)).get(), OrderStatus::MATCHED);
    ASSERT_EQ(_trade_repository->size(), 1);
}

TEST_F(ExchangeTest, CheckDateOrders) {
    auto order = std::make_shared<Order>("gfd_id", "GOOGL","test_user",10,100,Side::BUY, OrderParams::GFD, OrderType::LIMIT, time(0));
    _exchange->add_order("GOOGL", std::move(order)).get();
    ASSERT_EQ(_exchange->get_orderbook_snapshot("GOOGL").get().bids.size(), 1);

    _exchange->check_date_orders().get();

    ASSERT_EQ(_exchange->get_orderbook_snapshot("GOOGL").get().bids.size(), 0);
    ASSERT_TRUE(_exchange->get_order("gfd_id").value()->is_cancelled());
}

TEST_F(ExchangeTest, AddInstrument) {
    ASSERT_FALSE(_exchange->add_instrument("AAPL", 10));
    ASSERT_TRUE(_exchange->add_instrument("MSFT", 10));
    ASSERT_TRUE(_exchange->instrument_exists("MSFT"));

    auto order = std::make_shared<Order>("order_id", "MSFT","test_user",10,100,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
    ASSERT_EQ(_exchange->add_order("MSFT", std::move(order)).get(), OrderStatus::ACCEPTED);
}

TEST(ExchangeWorkingHoursTest, FollowsSessionSchedule) {
    std::vector<std::pair<std::string, float>> instruments_info{{"AAPL", 1000.0}};
    auto exchange = std::make_shared<Exchange>(instruments_info, std::make_shared<FakeOrderStore>(), std::make_shared<FakeTradeStore>());

    ASSERT_EQ(exchange->is_working(), !next_session_event(std::time(0), 9, 30, 17, 30).open);

    exchange->stop().get();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    seastar::app_template app;

    return app.run(argc, argv, [] {
        return seastar::async([] {
            return RUN_ALL_TESTS();
        });
    });
}
