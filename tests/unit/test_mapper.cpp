#include <gtest/gtest.h>
#include <simdjson.h>

#include "../../src/mappers/orderjson_order_mapper.hpp"

class OrderMapperFixture : public testing::Test {
    protected:
        std::shared_ptr<Order> map(std::string_view json_string) {
            simdjson::padded_string json(json_string);
            simdjson::ondemand::document doc = _parser.iterate(json);
            return _mapper.map_json_to_order(doc);
        }

    OrderJsonOrderMapper _mapper;
    simdjson::ondemand::parser _parser;
};

TEST_F(OrderMapperFixture, TestMapLimitOrder){
    auto order = map(R"({"order_id":"order_id","instrument":"AAPL","user_id":"test_user","qty":10,"price":100.5,"side":"BUY","type":"LIMIT","params":8})");

    ASSERT_EQ(order->get_id(), "order_id");
    ASSERT_EQ(order->get_instrument(), "AAPL");
    ASSERT_EQ(order->get_user_id(), "test_user");
    ASSERT_FLOAT_EQ(order->get_qty(), 10);
    ASSERT_FLOAT_EQ(order->get_price(), 100.5);
    ASSERT_FLOAT_EQ(order->get_stop_price(), 0);
    ASSERT_TRUE(order->is_buy());
    ASSERT_EQ(order->get_type(), OrderType::LIMIT);
    ASSERT_TRUE(order->has_param(OrderParams::GTC));
}

TEST_F(OrderMapperFixture, TestMapStopOrder){
    auto order = map(R"({"instrument":"AAPL","user_id":"test_user","qty":10,"price":100,"side":"SELL","type":"LIMIT","params":1,"stop_price":95})");

    ASSERT_TRUE(order->has_param(OrderParams::STOP));
    ASSERT_FLOAT_EQ(order->get_stop_price(), 95);
    ASSERT_FALSE(order->is_buy());
}

TEST_F(OrderMapperFixture, TestMapStopGTDOrder){
    auto order = map(R"({"instrument":"AAPL","user_id":"test_user","qty":10,"price":100,"side":"BUY","type":"LIMIT","params":33,"stop_price":105,"expire_time":1800000000})");

    ASSERT_TRUE(order->has_param(OrderParams::STOP));
    ASSERT_TRUE(order->has_param(OrderParams::GTD));
    ASSERT_FLOAT_EQ(order->get_stop_price(), 105);
    ASSERT_EQ(order->get_expire_time(), 1800000000);
}

TEST_F(OrderMapperFixture, TestMapStopGFDMarketOrder){
    auto order = map(R"({"instrument":"AAPL","user_id":"test_user","qty":10,"price":0,"side":"SELL","type":"MARKET","params":17,"stop_price":95,"expire_time":1800000000})");

    ASSERT_TRUE(order->has_param(OrderParams::STOP));
    ASSERT_TRUE(order->has_param(OrderParams::GFD));
    ASSERT_FLOAT_EQ(order->get_stop_price(), 95);
    ASSERT_EQ(order->get_type(), OrderType::MARKET);
}

int main(int argc, char **argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
