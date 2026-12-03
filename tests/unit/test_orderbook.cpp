#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "../../src/orderbook/orderbook.hpp"

class FakeOrderStore : public IOrderStore {
    public:
        void enqueue(std::shared_ptr<Order>& order) const override {
            orders.push_back(order);
        }

        std::optional<std::shared_ptr<Order>> get(std::string_view order_id) override {
            return std::nullopt;
        }

        std::vector<std::shared_ptr<Order>> get_all() override {
            return stored_orders;
        }

        mutable std::vector<std::shared_ptr<Order>> orders;
        std::vector<std::shared_ptr<Order>> stored_orders;
};

class FakeTradeStore : public ITradeStore {
    public:
        void enqueue(Trade& trade) const override {
            trades.push_back(trade);
        }

        mutable std::vector<Trade> trades;
};

class OrderBookFixture : public testing::Test  {
    protected:

        virtual void SetUp() {
            _order_repository = std::make_shared<FakeOrderStore>();
            _trade_repository = std::make_shared<FakeTradeStore>();
            _orderbook = std::make_unique<OrderBook>("eth",1000.0,_order_repository,_trade_repository);
        }

    std::shared_ptr<FakeOrderStore> _order_repository;
    std::shared_ptr<FakeTradeStore> _trade_repository;
    std::unique_ptr<OrderBook> _orderbook;
};

TEST_F(OrderBookFixture, TestAddStopOrder){
    // Add limit bid stop order
    {
        auto order = std::make_shared<Order>("order_id","f_instrument","test_user",100.5,1100.02,1100.02,Side::BUY,OrderParams::STOP, OrderType::LIMIT, time(0) );
        _orderbook->add_order(std::move(order));

        ASSERT_EQ(_orderbook->get_bid_stop_orders().size(),1);
        ASSERT_EQ(_orderbook->get_ask_stop_orders().size(),0);
    }

    // Add limit ask stop order
    {
        auto order = std::make_shared<Order>("order_id","f_instrument","test_user",100.5,900.02,900.02,Side::SELL,OrderParams::STOP, OrderType::LIMIT, time(0));
        _orderbook->add_order(std::move(order));

        ASSERT_EQ(_orderbook->get_bid_stop_orders().size(),1);
        ASSERT_EQ(_orderbook->get_ask_stop_orders().size(),1);
    }

    // Add limit bid stop order that get processed immediatly
    {
        auto order = std::make_shared<Order>("order_id","f_instrument","test_user",100.5,950.02,950.02,Side::BUY,OrderParams::STOP, OrderType::LIMIT, time(0));
        _orderbook->add_order(std::move(order));

        ASSERT_EQ(_orderbook->get_bid_stop_orders().size(),1);
        ASSERT_EQ(_orderbook->get_ask_stop_orders().size(),1);
        ASSERT_EQ(_orderbook->get_bids().size(),1);
    }

    // Add limit ask stop order that get processed immediatly
    {
        auto order = std::make_shared<Order>("order_id","f_instrument","test_user",100.5,950.02,1050.02,Side::SELL,OrderParams::STOP, OrderType::LIMIT, time(0));
        _orderbook->add_order(std::move(order));

        ASSERT_EQ(_orderbook->get_bid_stop_orders().size(),1);
        ASSERT_EQ(_orderbook->get_ask_stop_orders().size(),1);
        ASSERT_EQ(_orderbook->get_asks().size(), 0);
        ASSERT_EQ(_orderbook->get_bids().size(), 0);
    }

    // Add market bid stop order
    {
        auto order = std::make_shared<Order>("order_id","f_instrument","test_user",100.5,930.02,1200.02,Side::BUY,OrderParams::STOP, OrderType::MARKET, time(0));
        _orderbook->add_order(std::move(order));

        ASSERT_EQ(_orderbook->get_bid_stop_orders().size(),2);
        ASSERT_EQ(_orderbook->get_ask_stop_orders().size(),1);
    }

    // Add market ask stop order
    {
        auto order = std::make_shared<Order>("order_id","f_instrument","test_user",100.5,1200.02,800.02,Side::SELL,OrderParams::STOP, OrderType::MARKET, time(0));
        _orderbook->add_order(std::move(order));

        ASSERT_EQ(_orderbook->get_bid_stop_orders().size(),2);
        ASSERT_EQ(_orderbook->get_ask_stop_orders().size(),2);
    }

    // Add market bid stop order that get processed immediatly
    {
        auto order = std::make_shared<Order>("order_id","f_instrument","test_user",100.5,1100.02,900.02,Side::BUY,OrderParams::STOP, OrderType::MARKET, time(0));
        _orderbook->add_order(std::move(order));

        ASSERT_EQ(_orderbook->get_bid_stop_orders().size(),2);
        ASSERT_EQ(_orderbook->get_ask_stop_orders().size(),2);
        ASSERT_EQ(_orderbook->get_bids().size(),0);
    }

    // Add market ask stop order that get processed immediatly
    {
        auto order = std::make_shared<Order>("order_id","f_instrument","test_user",100.5,900.02,1000.02,Side::SELL,OrderParams::STOP, OrderType::MARKET, time(0));
        _orderbook->add_order(std::move(order));

        ASSERT_EQ(_orderbook->get_bid_stop_orders().size(),2);
        ASSERT_EQ(_orderbook->get_ask_stop_orders().size(),2);
        ASSERT_EQ(_orderbook->get_asks().size(), 0);
    }
}

TEST_F(OrderBookFixture, TestAddGTCOrder){
    auto buy_order_id = "order_id_1";
    auto sell_order_id = "order_id_2";

    // Add GTC buy limit order
    {
        auto order = std::make_shared<Order>(buy_order_id,"f_instrument","test_user",100.5,950.02,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
        _orderbook->add_order(std::move(order));

        ASSERT_EQ(_orderbook->get_bids().size(),1);
        ASSERT_EQ(_orderbook->get_asks().size(),0);
    }

    // Add GTC sell limit order
    {
        auto order = std::make_shared<Order>(sell_order_id,"f_instrument","test_user",100.5,1000.02,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
        _orderbook->add_order(std::move(order));

        ASSERT_EQ(_orderbook->get_bids().size(), 1);
        ASSERT_EQ(_orderbook->get_asks().size(), 1);
    }

    // Cancel GTC buy limit order
    {
        _orderbook->cancel_order(buy_order_id);
        ASSERT_EQ(_orderbook->get_bids().size(), 0);
        ASSERT_EQ(_orderbook->get_asks().size(), 1);
    }

    // Cancel GTC sell limit order
    {
        _orderbook->cancel_order(sell_order_id);
        ASSERT_EQ(_orderbook->get_bids().size(), 0);
        ASSERT_EQ(_orderbook->get_asks().size(), 0);
    }
}

TEST_F(OrderBookFixture, TestAddIOCOrder){
    auto buy_order_id = "order_id_1";
    auto sell_order_id = "order_id_2";

    // Add IOC buy market order which gets cancelled
    {
        auto order = std::make_shared<Order>(buy_order_id,"f_instrument","test_user",100.5,950.02,Side::BUY, OrderParams::IOC, OrderType::MARKET, time(0));
        _orderbook->add_order(std::move(order));

        ASSERT_EQ(_orderbook->get_bids().size(),0);
        ASSERT_EQ(_orderbook->get_asks().size(),0);
    }

    // Add IOC buy market order which gets matched
    {
        auto limit_order = std::make_shared<Order>(sell_order_id,"f_instrument","test_user",100.5,950.02,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
        _orderbook->add_order(std::move(limit_order));

        auto market_order = std::make_shared<Order>(buy_order_id,"f_instrument","test_user",100.5,950.02,Side::BUY, OrderParams::IOC, OrderType::MARKET, time(0));
        _orderbook->add_order(std::move(market_order));

        ASSERT_EQ(_orderbook->get_bids().size(),0);
        ASSERT_EQ(_orderbook->get_asks().size(),0);
    }

    // Add IOC sell market order which gets cancelled
    {
        auto order = std::make_shared<Order>(sell_order_id,"f_instrument","test_user",100.5,950.02,Side::SELL, OrderParams::IOC, OrderType::MARKET, time(0));
        _orderbook->add_order(std::move(order));

        ASSERT_EQ(_orderbook->get_bids().size(),0);
        ASSERT_EQ(_orderbook->get_asks().size(),0);
    }

    // Add IOC sell market order which gets matched
    {
        auto limit_order = std::make_shared<Order>(buy_order_id,"f_instrument","test_user",100.5,950.02,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
        _orderbook->add_order(std::move(limit_order));

        auto market_order = std::make_shared<Order>(sell_order_id,"f_instrument","test_user",100.5,950.02,Side::SELL, OrderParams::IOC, OrderType::MARKET, time(0));
        _orderbook->add_order(std::move(market_order));

        ASSERT_EQ(_orderbook->get_bids().size(),0);
        ASSERT_EQ(_orderbook->get_asks().size(),0);
    }
}

TEST_F(OrderBookFixture, TestAddAONOrder){
    auto buy_order_id = "order_id_1";
    auto sell_order_id = "order_id_2";

    // Add AON buy market order which gets cancelled
    {
        auto order = std::make_shared<Order>(buy_order_id,"f_instrument","test_user",100.5,950.02,Side::BUY, OrderParams::AON, OrderType::MARKET, time(0));
        _orderbook->add_order(std::move(order));

        ASSERT_EQ(_orderbook->get_bids().size(),0);
        ASSERT_EQ(_orderbook->get_asks().size(),0);
    }

    // Add AON buy market order which gets cancelled because there is not same or bigger size sell limit
    {
        auto limit_order = std::make_shared<Order>(sell_order_id,"f_instrument","test_user",80.5,950.02,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
        _orderbook->add_order(std::move(limit_order));

        auto market_order = std::make_shared<Order>(buy_order_id,"f_instrument","test_user",99.5,950.02,Side::BUY, OrderParams::AON, OrderType::MARKET, time(0));
        _orderbook->add_order(std::move(market_order));

        ASSERT_EQ(_orderbook->get_bids().size(),0);
        ASSERT_EQ(_orderbook->get_asks().size(),1);
    }

    // Add AON buy market order which get matched
    {
        auto limit_order = std::make_shared<Order>(sell_order_id,"f_instrument","test_user",100.5,950.02,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
        _orderbook->add_order(std::move(limit_order));
        ASSERT_EQ(_orderbook->get_asks().size(), 2);

        auto market_order = std::make_shared<Order>(buy_order_id,"f_instrument","test_user",100.5,950.02,Side::BUY, OrderParams::AON, OrderType::MARKET, time(0));
        _orderbook->add_order(std::move(market_order));

        ASSERT_EQ(_orderbook->get_bids().size(),0);
        ASSERT_EQ(_orderbook->get_asks().size(),1);
    }

    // Add AON sell market order which gets cancelled
    {
        auto order = std::make_shared<Order>(sell_order_id,"f_instrument","test_user",100.5,950.02,Side::SELL, OrderParams::AON, OrderType::MARKET, time(0));
        _orderbook->add_order(std::move(order));

        ASSERT_EQ(_orderbook->get_bids().size(),0);
        ASSERT_EQ(_orderbook->get_asks().size(),1);
    }

    // Add AON sell market order which gets cancelled because there is not same or bigger size buy limit
    {
        auto limit_order = std::make_shared<Order>(buy_order_id,"f_instrument","test_user",80.5,600.02, Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
        _orderbook->add_order(std::move(limit_order));
        ASSERT_EQ(_orderbook->get_bids().size(),1);


        auto market_order = std::make_shared<Order>(sell_order_id,"f_instrument","test_user",99.5,600.02,Side::SELL, OrderParams::AON, OrderType::MARKET, time(0));
        _orderbook->add_order(std::move(market_order));

        ASSERT_EQ(_orderbook->get_bids().size(),1);
        ASSERT_EQ(_orderbook->get_asks().size(),1);
    }

    // Add AON sell market order which gets matched
    {
        auto limit_order = std::make_shared<Order>(buy_order_id,"f_instrument","test_user",100.5,600.02, Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
        _orderbook->add_order(std::move(limit_order));
        ASSERT_EQ(_orderbook->get_bids().size(),2);

        auto market_order = std::make_shared<Order>(sell_order_id,"f_instrument","test_user",100.5,600.02,Side::SELL, OrderParams::AON, OrderType::MARKET, time(0));
        _orderbook->add_order(std::move(market_order));

        ASSERT_EQ(_orderbook->get_bids().size(),1);
        ASSERT_EQ(_orderbook->get_asks().size(),1);
    }
}

TEST_F(OrderBookFixture, TestAddAFOKOrder){
    auto buy_order_id = "order_id_1";
    auto sell_order_id = "order_id_2";

    // Add AON buy market order which gets cancelled
    {
        auto order = std::make_shared<Order>(buy_order_id,"f_instrument","test_user",100.5,950.02,Side::BUY, OrderParams::FOK, OrderType::MARKET, time(0));
        _orderbook->add_order(std::move(order));

        ASSERT_EQ(_orderbook->get_bids().size(),0);
        ASSERT_EQ(_orderbook->get_asks().size(),0);
    }

    // Add AON buy market order which gets cancelled because there is not same or bigger size sell limit
    {
        auto limit_order = std::make_shared<Order>(sell_order_id,"f_instrument","test_user",80.5,950.02,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
        _orderbook->add_order(std::move(limit_order));

        auto market_order = std::make_shared<Order>(buy_order_id,"f_instrument","test_user",99.5,950.02,Side::BUY, OrderParams::FOK, OrderType::MARKET, time(0));
        _orderbook->add_order(std::move(market_order));

        ASSERT_EQ(_orderbook->get_bids().size(),0);
        ASSERT_EQ(_orderbook->get_asks().size(),1);
    }

    // Add AON buy market order which get matched
    {
        auto limit_order = std::make_shared<Order>(sell_order_id,"f_instrument","test_user",100.5,950.02,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
        _orderbook->add_order(std::move(limit_order));
        ASSERT_EQ(_orderbook->get_asks().size(), 2);

        auto market_order = std::make_shared<Order>(buy_order_id,"f_instrument","test_user",100.5,950.02,Side::BUY, OrderParams::FOK, OrderType::MARKET, time(0));
        _orderbook->add_order(std::move(market_order));

        ASSERT_EQ(_orderbook->get_bids().size(),0);
        ASSERT_EQ(_orderbook->get_asks().size(),1);
    }

    // Add AON sell market order which gets cancelled
    {
        auto order = std::make_shared<Order>(sell_order_id,"f_instrument","test_user",100.5,950.02,Side::SELL, OrderParams::FOK, OrderType::MARKET, time(0));
        _orderbook->add_order(std::move(order));

        ASSERT_EQ(_orderbook->get_bids().size(),0);
        ASSERT_EQ(_orderbook->get_asks().size(),1);
    }

    // Add AON sell market order which gets cancelled because there is not same or bigger size buy limit
    {
        auto limit_order = std::make_shared<Order>(buy_order_id,"f_instrument","test_user",80.5,600.02, Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
        _orderbook->add_order(std::move(limit_order));
        ASSERT_EQ(_orderbook->get_bids().size(),1);


        auto market_order = std::make_shared<Order>(sell_order_id,"f_instrument","test_user",99.5,600.02,Side::SELL, OrderParams::FOK, OrderType::MARKET, time(0));
        _orderbook->add_order(std::move(market_order));

        ASSERT_EQ(_orderbook->get_bids().size(),1);
        ASSERT_EQ(_orderbook->get_asks().size(),1);
    }

    // Add AON sell market order which gets matched
    {
        auto limit_order = std::make_shared<Order>(buy_order_id,"f_instrument","test_user",100.5,600.02, Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
        _orderbook->add_order(std::move(limit_order));
        ASSERT_EQ(_orderbook->get_bids().size(),2);

        auto market_order = std::make_shared<Order>(sell_order_id,"f_instrument","test_user",100.5,600.02,Side::SELL, OrderParams::FOK, OrderType::MARKET, time(0));
        _orderbook->add_order(std::move(market_order));

        ASSERT_EQ(_orderbook->get_bids().size(),1);
        ASSERT_EQ(_orderbook->get_asks().size(),1);
    }
}

TEST_F(OrderBookFixture, TestGetprice){
    auto buy_order_id = "order_id_1";
    auto sell_order_id = "order_id_2";

    // Empty price
    {
       auto price = _orderbook->get_spread();
       ASSERT_FLOAT_EQ(price.best_ask_price, -1);
       ASSERT_FLOAT_EQ(price.best_bid_price, -1);
       ASSERT_FLOAT_EQ(price.market_price, 1000);
    }

    // Non empty-price
    {
        auto buy_limit_order = std::make_shared<Order>(buy_order_id,"f_instrument","test_user",80.5,600.02, Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
        _orderbook->add_order(std::move(buy_limit_order));

        auto sell_limit_order = std::make_shared<Order>(sell_order_id,"f_instrument","test_user",80.5,950.02,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
        _orderbook->add_order(std::move(sell_limit_order));

        auto price = _orderbook->get_spread();
        ASSERT_FLOAT_EQ(price.best_ask_price, 950.02);
        ASSERT_FLOAT_EQ(price.best_bid_price, 600.02);
        ASSERT_FLOAT_EQ(price.market_price, 1000);
    }
}

TEST_F(OrderBookFixture, TestGFDOrders){
    auto buy_limit_order_gfd = std::make_shared<Order>("123","f_instrument","test_user",80.5,600.02, Side::BUY, OrderParams::GFD, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(buy_limit_order_gfd));
    ASSERT_EQ(_orderbook->get_orders_with_experation().size(), 1);
    _orderbook->check_date_orders();
    ASSERT_EQ(_orderbook->get_orders_with_experation().size(), 0);
}


TEST_F(OrderBookFixture, TestGTDOrders){
    // GTD expires now.
    {
        auto gtd_expire_now = std::make_shared<Order>("123","f_instrument","test_user",80.5,600.02, Side::BUY, OrderParams::GTD, OrderType::LIMIT, time(0));
        _orderbook->add_order(std::move(gtd_expire_now));
        ASSERT_EQ(_orderbook->get_orders_with_experation().size(), 1);
        _orderbook->check_date_orders();
        ASSERT_EQ(_orderbook->get_orders_with_experation().size(), 0);
    }

    // GTD expires somewhere in the future.
    {
        auto gtd_expire_future = std::make_shared<Order>("123","f_instrument","test_user",80.5,600.02, Side::BUY, OrderParams::GTD, OrderType::LIMIT, time(0) + 100000);
        _orderbook->add_order(std::move(gtd_expire_future));
        ASSERT_EQ(_orderbook->get_orders_with_experation().size(), 1);
        _orderbook->check_date_orders();
        ASSERT_EQ(_orderbook->get_orders_with_experation().size(), 1);
    }
}

TEST_F(OrderBookFixture, TestTradeIsRecorded){
    auto sell_order = std::make_shared<Order>("sell_id","f_instrument","seller",10,100,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(sell_order));

    auto buy_order = std::make_shared<Order>("buy_id","f_instrument","buyer",10,100,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
    auto status = _orderbook->add_order(std::move(buy_order));

    ASSERT_EQ(status, OrderStatus::MATCHED);
    ASSERT_EQ(_trade_repository->trades.size(), 1);

    auto& trade = _trade_repository->trades[0];
    ASSERT_EQ(trade.buyer_id, "buyer");
    ASSERT_EQ(trade.seller_id, "seller");
    ASSERT_EQ(trade.buyer_order_id, "buy_id");
    ASSERT_EQ(trade.seller_order_id, "sell_id");
    ASSERT_EQ(trade.instrument, "eth");
    ASSERT_FLOAT_EQ(trade.volume, 10);
    ASSERT_FLOAT_EQ(trade.price, 100);
    ASSERT_FLOAT_EQ(_orderbook->get_market_price(), 100);
}

TEST_F(OrderBookFixture, TestFilledLimitIsRemoved){
    auto sell_order = std::make_shared<Order>("sell_id","f_instrument","test_user",10,100,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(sell_order));

    auto buy_order = std::make_shared<Order>("buy_id","f_instrument","test_user",10,100,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(buy_order));

    auto snapshot = _orderbook->get_snapshot();
    ASSERT_EQ(snapshot.asks.size(), 0);
    ASSERT_EQ(snapshot.bids.size(), 0);
    ASSERT_FLOAT_EQ(snapshot.spread.best_ask_price, -1);
    ASSERT_FLOAT_EQ(snapshot.spread.best_bid_price, -1);
    ASSERT_EQ(_orderbook->size(), 0);
}

TEST_F(OrderBookFixture, TestPartialFillDecreasesLimitVolume){
    auto sell_order = std::make_shared<Order>("sell_id","f_instrument","test_user",10,100,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(sell_order));

    auto buy_order = std::make_shared<Order>("buy_id","f_instrument","test_user",4,100,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
    auto status = _orderbook->add_order(std::move(buy_order));

    ASSERT_EQ(status, OrderStatus::MATCHED);
    ASSERT_EQ(_trade_repository->trades.size(), 1);
    ASSERT_FLOAT_EQ(_trade_repository->trades[0].volume, 4);

    auto asks = _orderbook->get_asks();
    ASSERT_EQ(asks.size(), 1);
    ASSERT_FLOAT_EQ(asks[0]->get_qty(), 6);

    auto snapshot = _orderbook->get_snapshot();
    ASSERT_EQ(snapshot.asks.size(), 1);
    ASSERT_FLOAT_EQ(snapshot.asks[0].qty, 6);
}

TEST_F(OrderBookFixture, TestMarketPriceChangesOnlyOnTrade){
    auto sell_order = std::make_shared<Order>("sell_id","f_instrument","test_user",10,90,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(sell_order));

    auto buy_order = std::make_shared<Order>("buy_id","f_instrument","test_user",10,90,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(buy_order));
    ASSERT_FLOAT_EQ(_orderbook->get_market_price(), 90);

    auto second_buy_order = std::make_shared<Order>("buy_id_2","f_instrument","test_user",1,100,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(second_buy_order));

    ASSERT_FLOAT_EQ(_orderbook->get_market_price(), 90);
    ASSERT_EQ(_trade_repository->trades.size(), 1);
    ASSERT_EQ(_orderbook->get_bids().size(), 1);
}

TEST_F(OrderBookFixture, TestCancelRemovesEmptyLimit){
    auto order = std::make_shared<Order>("order_id","f_instrument","test_user",10,100,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(order));

    ASSERT_EQ(_orderbook->cancel_order("order_id"), OrderStatus::CANCELLED);

    auto snapshot = _orderbook->get_snapshot();
    ASSERT_EQ(snapshot.bids.size(), 0);
    ASSERT_FLOAT_EQ(snapshot.spread.best_bid_price, -1);
    ASSERT_EQ(_orderbook->size(), 0);
    ASSERT_TRUE(_order_repository->orders.back()->is_cancelled());
    ASSERT_EQ(_orderbook->cancel_order("order_id"), OrderStatus::NOT_FOUND);
}

TEST_F(OrderBookFixture, TestCancelKeepsOtherOrdersInLimit){
    auto first_order = std::make_shared<Order>("order_id_1","f_instrument","test_user",10,100,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(first_order));

    auto second_order = std::make_shared<Order>("order_id_2","f_instrument","test_user",5,100,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(second_order));

    auto third_order = std::make_shared<Order>("order_id_3","f_instrument","test_user",3,100,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(third_order));

    ASSERT_EQ(_orderbook->cancel_order("order_id_2"), OrderStatus::CANCELLED);

    auto bids = _orderbook->get_bids();
    ASSERT_EQ(bids.size(), 2);
    ASSERT_EQ(bids[0]->get_id(), "order_id_1");
    ASSERT_EQ(bids[1]->get_id(), "order_id_3");

    auto snapshot = _orderbook->get_snapshot();
    ASSERT_EQ(snapshot.bids.size(), 1);
    ASSERT_FLOAT_EQ(snapshot.bids[0].qty, 13);

    ASSERT_EQ(_orderbook->cancel_order("order_id_3"), OrderStatus::CANCELLED);
    ASSERT_EQ(_orderbook->cancel_order("order_id_1"), OrderStatus::CANCELLED);
    ASSERT_EQ(_orderbook->get_snapshot().bids.size(), 0);
}

TEST_F(OrderBookFixture, TestModifyOrder){
    auto order = std::make_shared<Order>("order_id","f_instrument","test_user",10,100,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(order));

    auto modified_order = std::make_shared<Order>("order_id","f_instrument","test_user",5,95,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
    ASSERT_EQ(_orderbook->modify_order(std::move(modified_order)), OrderStatus::MODIFIED);

    auto bids = _orderbook->get_bids();
    ASSERT_EQ(bids.size(), 1);
    ASSERT_FLOAT_EQ(bids[0]->get_price(), 95);
    ASSERT_FLOAT_EQ(bids[0]->get_qty(), 5);

    auto snapshot = _orderbook->get_snapshot();
    ASSERT_EQ(snapshot.bids.size(), 1);
    ASSERT_FLOAT_EQ(snapshot.bids[0].price, 95);
    ASSERT_FLOAT_EQ(snapshot.bids[0].qty, 5);

    ASSERT_EQ(_orderbook->cancel_order("order_id"), OrderStatus::CANCELLED);
    ASSERT_EQ(_orderbook->get_bids().size(), 0);
}

TEST_F(OrderBookFixture, TestModifyOrderMatches){
    auto sell_order = std::make_shared<Order>("sell_id","f_instrument","test_user",10,100,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(sell_order));

    auto buy_order = std::make_shared<Order>("buy_id","f_instrument","test_user",10,90,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(buy_order));
    ASSERT_EQ(_trade_repository->trades.size(), 0);

    auto modified_order = std::make_shared<Order>("buy_id","f_instrument","test_user",10,100,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
    ASSERT_EQ(_orderbook->modify_order(std::move(modified_order)), OrderStatus::MODIFIED);

    ASSERT_EQ(_trade_repository->trades.size(), 1);
    ASSERT_EQ(_orderbook->get_bids().size(), 0);
    ASSERT_EQ(_orderbook->get_asks().size(), 0);
}

TEST_F(OrderBookFixture, TestModifyStopOrder){
    auto order = std::make_shared<Order>("stop_id","f_instrument","test_user",10,1100,1100,Side::BUY,OrderParams::STOP, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(order));

    auto modified_order = std::make_shared<Order>("stop_id","f_instrument","test_user",10,1200,1200,Side::BUY,OrderParams::STOP, OrderType::LIMIT, time(0));
    ASSERT_EQ(_orderbook->modify_order(std::move(modified_order)), OrderStatus::MODIFIED);

    auto stop_orders = _orderbook->get_bid_stop_orders();
    ASSERT_EQ(stop_orders.size(), 1);
    ASSERT_FLOAT_EQ(stop_orders[0]->get_stop_price(), 1200);

    ASSERT_EQ(_orderbook->cancel_order("stop_id"), OrderStatus::CANCELLED);
    ASSERT_EQ(_orderbook->get_bid_stop_orders().size(), 0);
}

TEST_F(OrderBookFixture, TestModifyNotFound){
    auto order = std::make_shared<Order>("order_id","f_instrument","test_user",10,100,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
    ASSERT_EQ(_orderbook->modify_order(std::move(order)), OrderStatus::NOT_FOUND);
}

TEST_F(OrderBookFixture, TestAONOrderRests){
    auto order = std::make_shared<Order>("order_id","f_instrument","test_user",10,100,Side::BUY, OrderParams::AON, OrderType::LIMIT, time(0));
    ASSERT_EQ(_orderbook->add_order(std::move(order)), OrderStatus::ACCEPTED);
    ASSERT_EQ(_orderbook->get_bids().size(), 1);
}

TEST_F(OrderBookFixture, TestAONOrderFillsAcrossLevels){
    auto first_sell_order = std::make_shared<Order>("sell_id_1","f_instrument","test_user",5,100,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(first_sell_order));

    auto second_sell_order = std::make_shared<Order>("sell_id_2","f_instrument","test_user",5,101,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(second_sell_order));

    auto buy_order = std::make_shared<Order>("buy_id","f_instrument","test_user",10,101,Side::BUY, OrderParams::AON, OrderType::LIMIT, time(0));
    ASSERT_EQ(_orderbook->add_order(std::move(buy_order)), OrderStatus::MATCHED);

    ASSERT_EQ(_trade_repository->trades.size(), 2);
    ASSERT_EQ(_orderbook->get_asks().size(), 0);
    ASSERT_EQ(_orderbook->get_bids().size(), 0);
}

TEST_F(OrderBookFixture, TestAONOrderWaitsForFullQuantity){
    auto sell_order = std::make_shared<Order>("sell_id","f_instrument","test_user",5,100,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(sell_order));

    auto buy_order = std::make_shared<Order>("buy_id","f_instrument","test_user",10,100,Side::BUY, OrderParams::AON, OrderType::LIMIT, time(0));
    ASSERT_EQ(_orderbook->add_order(std::move(buy_order)), OrderStatus::ACCEPTED);

    ASSERT_EQ(_trade_repository->trades.size(), 0);
    ASSERT_EQ(_orderbook->get_bids().size(), 1);
    ASSERT_EQ(_orderbook->get_asks().size(), 1);
}

TEST_F(OrderBookFixture, TestRestingAONOrderIsNotPartiallyFilled){
    auto buy_order = std::make_shared<Order>("buy_id","f_instrument","test_user",10,100,Side::BUY, OrderParams::AON, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(buy_order));

    auto first_sell_order = std::make_shared<Order>("sell_id_1","f_instrument","test_user",4,100,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    ASSERT_EQ(_orderbook->add_order(std::move(first_sell_order)), OrderStatus::ACCEPTED);

    ASSERT_EQ(_trade_repository->trades.size(), 0);
    ASSERT_FLOAT_EQ(_orderbook->get_bids()[0]->get_qty(), 10);
    ASSERT_EQ(_orderbook->get_asks().size(), 1);

    auto second_sell_order = std::make_shared<Order>("sell_id_2","f_instrument","test_user",10,100,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    ASSERT_EQ(_orderbook->add_order(std::move(second_sell_order)), OrderStatus::MATCHED);

    ASSERT_EQ(_trade_repository->trades.size(), 1);
    ASSERT_FLOAT_EQ(_trade_repository->trades[0].volume, 10);
    ASSERT_EQ(_orderbook->get_bids().size(), 0);
    ASSERT_EQ(_orderbook->get_asks().size(), 1);
}

TEST_F(OrderBookFixture, TestAONOrderSkipsLargerRestingAONOrder){
    auto aon_sell_order = std::make_shared<Order>("sell_id_1","f_instrument","test_user",10,100,Side::SELL, OrderParams::AON, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(aon_sell_order));

    auto sell_order = std::make_shared<Order>("sell_id_2","f_instrument","test_user",5,100,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(sell_order));

    auto buy_order = std::make_shared<Order>("buy_id","f_instrument","test_user",5,100,Side::BUY, OrderParams::AON, OrderType::LIMIT, time(0));
    ASSERT_EQ(_orderbook->add_order(std::move(buy_order)), OrderStatus::MATCHED);

    ASSERT_EQ(_trade_repository->trades.size(), 1);
    ASSERT_EQ(_trade_repository->trades[0].seller_order_id, "sell_id_2");

    auto asks = _orderbook->get_asks();
    ASSERT_EQ(asks.size(), 1);
    ASSERT_EQ(asks[0]->get_id(), "sell_id_1");
    ASSERT_FLOAT_EQ(asks[0]->get_qty(), 10);
}

TEST_F(OrderBookFixture, TestFOKOrderFillsAcrossLevels){
    auto first_sell_order = std::make_shared<Order>("sell_id_1","f_instrument","test_user",5,100,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(first_sell_order));

    auto second_sell_order = std::make_shared<Order>("sell_id_2","f_instrument","test_user",5,101,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(second_sell_order));

    auto buy_order = std::make_shared<Order>("buy_id","f_instrument","test_user",10,101,Side::BUY, OrderParams::FOK, OrderType::LIMIT, time(0));
    ASSERT_EQ(_orderbook->add_order(std::move(buy_order)), OrderStatus::MATCHED);

    ASSERT_EQ(_trade_repository->trades.size(), 2);
    ASSERT_EQ(_orderbook->get_asks().size(), 0);
}

TEST_F(OrderBookFixture, TestIOCOrderCancelsRemainder){
    auto sell_order = std::make_shared<Order>("sell_id","f_instrument","test_user",5,100,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(sell_order));

    auto buy_order = std::make_shared<Order>("buy_id","f_instrument","test_user",10,100,Side::BUY, OrderParams::IOC, OrderType::LIMIT, time(0));
    ASSERT_EQ(_orderbook->add_order(std::move(buy_order)), OrderStatus::NOT_MATCHED);

    ASSERT_EQ(_trade_repository->trades.size(), 1);
    ASSERT_FLOAT_EQ(_trade_repository->trades[0].volume, 5);
    ASSERT_EQ(_orderbook->get_bids().size(), 0);
    ASSERT_EQ(_orderbook->get_asks().size(), 0);
}

TEST_F(OrderBookFixture, TestFOKOrderDoesNotPartiallyFill){
    auto sell_order = std::make_shared<Order>("sell_id","f_instrument","test_user",5,100,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(sell_order));

    auto buy_order = std::make_shared<Order>("buy_id","f_instrument","test_user",10,100,Side::BUY, OrderParams::FOK, OrderType::LIMIT, time(0));
    ASSERT_EQ(_orderbook->add_order(std::move(buy_order)), OrderStatus::NOT_MATCHED);

    ASSERT_EQ(_trade_repository->trades.size(), 0);
    ASSERT_EQ(_orderbook->get_bids().size(), 0);

    auto asks = _orderbook->get_asks();
    ASSERT_EQ(asks.size(), 1);
    ASSERT_FLOAT_EQ(asks[0]->get_qty(), 5);
}

TEST_F(OrderBookFixture, TestMarketOrderIgnoresPrice){
    auto sell_order = std::make_shared<Order>("sell_id","f_instrument","test_user",10,100,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(sell_order));

    auto buy_order = std::make_shared<Order>("buy_id","f_instrument","test_user",4,0,Side::BUY, OrderParams::GTC, OrderType::MARKET, time(0));
    ASSERT_EQ(_orderbook->add_order(std::move(buy_order)), OrderStatus::MATCHED);
    ASSERT_FLOAT_EQ(_trade_repository->trades[0].price, 100);
    ASSERT_FLOAT_EQ(_orderbook->get_asks()[0]->get_qty(), 6);

    auto second_buy_order = std::make_shared<Order>("buy_id_2","f_instrument","test_user",20,0,Side::BUY, OrderParams::GTC, OrderType::MARKET, time(0));
    ASSERT_EQ(_orderbook->add_order(std::move(second_buy_order)), OrderStatus::NOT_MATCHED);

    ASSERT_EQ(_trade_repository->trades.size(), 2);
    ASSERT_EQ(_orderbook->get_asks().size(), 0);
    ASSERT_EQ(_orderbook->get_bids().size(), 0);
}

TEST_F(OrderBookFixture, TestBuyStopOrdersTrigger){
    auto first_stop_order = std::make_shared<Order>("stop_id_1","f_instrument","test_user",10,1100,1050,Side::BUY,OrderParams::STOP, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(first_stop_order));

    auto second_stop_order = std::make_shared<Order>("stop_id_2","f_instrument","test_user",10,1200,1090,Side::BUY,OrderParams::STOP, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(second_stop_order));
    ASSERT_EQ(_orderbook->get_bid_stop_orders().size(), 2);

    auto first_sell_order = std::make_shared<Order>("sell_id_1","f_instrument","test_user",10,1060,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(first_sell_order));

    auto second_sell_order = std::make_shared<Order>("sell_id_2","f_instrument","test_user",5,1050,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(second_sell_order));

    auto third_sell_order = std::make_shared<Order>("sell_id_3","f_instrument","test_user",10,1150,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(third_sell_order));

    auto buy_order = std::make_shared<Order>("buy_id","f_instrument","test_user",5,1055,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
    ASSERT_EQ(_orderbook->add_order(std::move(buy_order)), OrderStatus::MATCHED);

    ASSERT_EQ(_orderbook->get_bid_stop_orders().size(), 0);
    ASSERT_EQ(_orderbook->get_asks().size(), 0);
    ASSERT_EQ(_orderbook->get_bids().size(), 0);
    ASSERT_EQ(_trade_repository->trades.size(), 3);
    ASSERT_EQ(_trade_repository->trades[1].buyer_order_id, "stop_id_1");
    ASSERT_EQ(_trade_repository->trades[2].buyer_order_id, "stop_id_2");
    ASSERT_FLOAT_EQ(_orderbook->get_market_price(), 1200);
}

TEST_F(OrderBookFixture, TestSellStopOrderTriggers){
    auto stop_order = std::make_shared<Order>("stop_id","f_instrument","test_user",10,900,950,Side::SELL,OrderParams::STOP, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(stop_order));
    ASSERT_EQ(_orderbook->get_ask_stop_orders().size(), 1);

    auto first_buy_order = std::make_shared<Order>("buy_id_1","f_instrument","test_user",10,940,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(first_buy_order));

    auto second_buy_order = std::make_shared<Order>("buy_id_2","f_instrument","test_user",5,950,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(second_buy_order));

    auto sell_order = std::make_shared<Order>("sell_id","f_instrument","test_user",5,950,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    ASSERT_EQ(_orderbook->add_order(std::move(sell_order)), OrderStatus::MATCHED);

    ASSERT_EQ(_orderbook->get_ask_stop_orders().size(), 0);
    ASSERT_EQ(_orderbook->get_bids().size(), 0);
    ASSERT_EQ(_orderbook->get_asks().size(), 0);
    ASSERT_EQ(_trade_repository->trades.size(), 2);
    ASSERT_EQ(_trade_repository->trades[1].seller_order_id, "stop_id");
    ASSERT_FLOAT_EQ(_orderbook->get_market_price(), 940);
}

TEST_F(OrderBookFixture, TestCancelStopOrder){
    auto order = std::make_shared<Order>("stop_id","f_instrument","test_user",10,1100,1100,Side::BUY,OrderParams::STOP, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(order));

    ASSERT_EQ(_orderbook->cancel_order("stop_id"), OrderStatus::CANCELLED);
    ASSERT_EQ(_orderbook->get_bid_stop_orders().size(), 0);
    ASSERT_EQ(_orderbook->cancel_order("stop_id"), OrderStatus::NOT_FOUND);
}

TEST_F(OrderBookFixture, TestStopOrdersWithSamePriceAreKept){
    auto first_order = std::make_shared<Order>("stop_id_1","f_instrument","test_user",10,1100,1100,Side::BUY,OrderParams::STOP, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(first_order));

    auto second_order = std::make_shared<Order>("stop_id_2","f_instrument","test_user",5,1100,1100,Side::BUY,OrderParams::STOP, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(second_order));

    ASSERT_EQ(_orderbook->get_bid_stop_orders().size(), 2);
}

TEST_F(OrderBookFixture, TestDateOrdersWithSameExpireTime){
    auto expire_time = time(0);
    auto first_order = std::make_shared<Order>("order_id_1","f_instrument","test_user",10,100,Side::BUY, OrderParams::GFD, OrderType::LIMIT, expire_time);
    _orderbook->add_order(std::move(first_order));

    auto second_order = std::make_shared<Order>("order_id_2","f_instrument","test_user",10,101,Side::BUY, OrderParams::GFD, OrderType::LIMIT, expire_time);
    _orderbook->add_order(std::move(second_order));
    ASSERT_EQ(_orderbook->get_orders_with_experation().size(), 2);

    _orderbook->check_date_orders();
    ASSERT_EQ(_orderbook->get_orders_with_experation().size(), 0);
    ASSERT_EQ(_orderbook->get_bids().size(), 0);
}

TEST_F(OrderBookFixture, TestFilledDateOrderIsRemovedFromExpiration){
    auto order = std::make_shared<Order>("order_id","f_instrument","test_user",10,100,Side::BUY, OrderParams::GTD, OrderType::LIMIT, time(0) + 100000);
    _orderbook->add_order(std::move(order));
    ASSERT_EQ(_orderbook->get_orders_with_experation().size(), 1);

    auto sell_order = std::make_shared<Order>("sell_id","f_instrument","test_user",10,100,Side::SELL, OrderParams::GTC, OrderType::LIMIT, time(0));
    _orderbook->add_order(std::move(sell_order));

    ASSERT_EQ(_orderbook->get_orders_with_experation().size(), 0);
}

TEST_F(OrderBookFixture, TestOrdersAreReleased){
    std::weak_ptr<Order> first_order;
    std::weak_ptr<Order> second_order;

    {
        auto order = std::make_shared<Order>("order_id_1","f_instrument","test_user",10,100,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
        first_order = order;
        _orderbook->add_order(std::move(order));
    }

    {
        auto order = std::make_shared<Order>("order_id_2","f_instrument","test_user",10,100,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0));
        second_order = order;
        _orderbook->add_order(std::move(order));
    }

    _orderbook.reset();
    _order_repository->orders.clear();

    ASSERT_TRUE(first_order.expired());
    ASSERT_TRUE(second_order.expired());
}

TEST_F(OrderBookFixture, TestRestoreOrders){
    auto order_repository = std::make_shared<FakeOrderStore>();
    order_repository->stored_orders.push_back(std::make_shared<Order>("limit_id","eth","test_user",10,100,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0)));
    order_repository->stored_orders.push_back(std::make_shared<Order>("stop_id","eth","test_user",10,1100,1100,Side::BUY,OrderParams::STOP, OrderType::LIMIT, time(0)));
    order_repository->stored_orders.push_back(std::make_shared<Order>("other_id","btc","test_user",10,100,Side::BUY, OrderParams::GTC, OrderType::LIMIT, time(0)));

    auto orderbook = std::make_unique<OrderBook>("eth",1000.0,order_repository,_trade_repository);

    ASSERT_EQ(orderbook->size(), 2);
    ASSERT_EQ(orderbook->get_bids().size(), 1);
    ASSERT_EQ(orderbook->get_bid_stop_orders().size(), 1);
    ASSERT_EQ(orderbook->cancel_order("limit_id"), OrderStatus::CANCELLED);
    ASSERT_EQ(orderbook->cancel_order("stop_id"), OrderStatus::CANCELLED);
    ASSERT_EQ(orderbook->size(), 0);
}

int main(int argc, char **argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
