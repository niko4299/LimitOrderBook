#include <gtest/gtest.h>

#include "../../src/repository/trade_repository.hpp"

class TradeRepositoryFixture : public testing::Test {
    protected:
        virtual void SetUp() {
            _trade_repository = std::make_unique<TradeRepository>("172.17.0.2",100,100);
        }

        virtual void TearDown(){
            _trade_repository->run_query("TRUNCATE orderbook.trades;");
        }

    std::unique_ptr<TradeRepository> _trade_repository;
};

TEST_F(TradeRepositoryFixture, TestSave){
    auto trade = Trade{"buyer_id","seller_id","buyer_order_id","seller_order_id","eth",100.01,150.5,time(0) * 1000};
    auto saved = _trade_repository->save(trade);

    ASSERT_TRUE(saved);
}

TEST_F(TradeRepositoryFixture, TestGetAll){
    auto trade = Trade{"buyer_id","seller_id","buyer_order_id","seller_order_id","eth",100.01,150.5,time(0) * 1000};
    auto saved = _trade_repository->save(trade);

    ASSERT_TRUE(saved);

    auto all_trades = _trade_repository->get_all_trades();
    ASSERT_EQ(all_trades.size(),1);
}

TEST_F(TradeRepositoryFixture, TestGetTradesOfDay){
    std::int64_t timestamp_ms = time(0) * 1000;
    auto trade = Trade{"buyer_id_1","seller_id_1","buyer_order_id","seller_order_id","eth",100.01,150.5,timestamp_ms};

    ASSERT_TRUE(_trade_repository->save(trade));
    ASSERT_TRUE(_trade_repository->save(trade));

    auto other_instrument_trade = Trade{"buyer_id_1","seller_id_1","buyer_order_id","seller_order_id","btc",100.01,150.5,timestamp_ms};
    ASSERT_TRUE(_trade_repository->save(other_instrument_trade));

    auto trades = _trade_repository->get_trades_of_day("eth", timestamp_ms);
    ASSERT_EQ(trades.size(), 2);
    ASSERT_NE(trades[0].trade_id, trades[1].trade_id);
    ASSERT_EQ(trades[0].buyer_id, "buyer_id_1");
    ASSERT_EQ(trades[0].seller_order_id, "seller_order_id");
    ASSERT_EQ(trades[0].instrument, "eth");
    ASSERT_EQ(trades[0].timestamp_ms, timestamp_ms);
    ASSERT_FLOAT_EQ(trades[0].volume, 100.01);
    ASSERT_FLOAT_EQ(trades[0].price, 150.5);
}

int main(int argc, char **argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
