#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <boost/archive/text_iarchive.hpp>
#include <boost/archive/text_oarchive.hpp>
#include <boost/serialization/shared_ptr.hpp>

#include "../../src/data_structures/order.hpp"
#include "../../src/data_structures/limit.hpp"


class OrderFixture : public testing::Test {
 protected:
  virtual void SetUp() {
    order = std::make_shared<Order>("order_id","f_instrument","test_user",100.5,1100.02,1100.02,Side::BUY, OrderParams::STOP, OrderType::LIMIT, time(0));
  }

  std::shared_ptr<Order> order;
};

TEST_F(OrderFixture, TestIsBuy){
  ASSERT_TRUE(order->is_buy());
}

TEST_F(OrderFixture, TestCancelAndIsCancelled){
  ASSERT_FALSE(order->is_cancelled());
  
  order->cancel();
  ASSERT_TRUE(order->is_cancelled());
}

TEST_F(OrderFixture, TestFillAndIsfullfilled){
  ASSERT_FALSE(order->is_fullfilled());
  
  order->fill();
  ASSERT_TRUE(order->is_fullfilled());
}

TEST_F(OrderFixture, TestSetGetLimitParent){
  auto test_limit = std::make_shared<Limit>();

  order->set_limit_parent(test_limit);
  ASSERT_EQ(order->get_limit_parent(), test_limit);
}


TEST_F(OrderFixture, TestModifyQty){
  
  // Test increase
  {
    order->increase_qty(10);
    ASSERT_EQ(order->get_qty(),110.5);
  }

  // Test decrease
  {
    order->decrease_qty(10);
    ASSERT_EQ(order->get_qty(),100.5);
  }

  // Test decrease more than qty
  {
    ASSERT_THROW(order->decrease_qty(1000),std::invalid_argument);
  }
}

TEST_F(OrderFixture, TestHasParam){
  ASSERT_TRUE(order->has_param(OrderParams::STOP));

  {
    order->set_params(OrderParams::FOK);

    ASSERT_FALSE(order->has_param(OrderParams::STOP));
    ASSERT_TRUE(order->has_param(OrderParams::AON));
    ASSERT_TRUE(order->has_param(OrderParams::IOC));
    ASSERT_TRUE(order->has_param(OrderParams::FOK));
    ASSERT_FALSE(order->has_param(OrderParams::GFD));
  }

  {
    order->set_params(OrderParams::IOC);
    ASSERT_FALSE(order->has_param(OrderParams::AON));
    ASSERT_TRUE(order->has_param(OrderParams::IOC));
    ASSERT_FALSE(order->has_param(OrderParams::FOK));
  }


  {
    order->set_params(OrderParams::AON);
    ASSERT_TRUE(order->has_param(OrderParams::AON));
    ASSERT_FALSE(order->has_param(OrderParams::IOC));
    ASSERT_FALSE(order->has_param(OrderParams::FOK));
  }
}

TEST_F(OrderFixture, TestClone){
  order->decrease_qty(0.5);
  order->set_sequence(7);
  auto cloned_order = order->clone();

  ASSERT_NE(cloned_order, order);
  ASSERT_EQ(cloned_order->get_id(), order->get_id());
  ASSERT_EQ(cloned_order->get_instrument(), order->get_instrument());
  ASSERT_EQ(cloned_order->get_user_id(), order->get_user_id());
  ASSERT_EQ(cloned_order->get_timestamp(), order->get_timestamp());
  ASSERT_FLOAT_EQ(cloned_order->get_initial_qty(), 100.5);
  ASSERT_FLOAT_EQ(cloned_order->get_qty(), 100);
  ASSERT_FLOAT_EQ(cloned_order->get_price(), 1100.02);
  ASSERT_FLOAT_EQ(cloned_order->get_stop_price(), 1100.02);
  ASSERT_EQ(cloned_order->get_sequence(), 7);
  ASSERT_TRUE(cloned_order->has_param(OrderParams::STOP));

  order->cancel();
  order->fill();
  ASSERT_FALSE(cloned_order->is_cancelled());
  ASSERT_FLOAT_EQ(cloned_order->get_qty(), 100);
}

TEST_F(OrderFixture, TestGetType){
  ASSERT_EQ(order->get_type(), OrderType::LIMIT);
}

TEST_F(OrderFixture, TestSerializationDesrialization){
    std::ostringstream oss;
    boost::archive::text_oarchive oa(oss);
    oa << order;

    std::shared_ptr<Order> order_from_db;
    std::istringstream iss(oss.str());
    boost::archive::text_iarchive ia(iss);
    ia >> order_from_db;

    std::ostringstream oss2;

    boost::archive::text_oarchive oa2(oss2);
    oa2 << order_from_db;

    ASSERT_EQ(oss.str(), oss2.str());
    ASSERT_EQ(order_from_db->get_id(), order->get_id());
}

TEST_F(OrderFixture, TestSerializationKeepsStopPrice){
    std::ostringstream oss;
    boost::archive::text_oarchive oa(oss);
    oa << order;

    std::shared_ptr<Order> order_from_db;
    std::istringstream iss(oss.str());
    boost::archive::text_iarchive ia(iss);
    ia >> order_from_db;

    ASSERT_FLOAT_EQ(order_from_db->get_stop_price(), 1100.02);
    ASSERT_TRUE(order_from_db->has_param(OrderParams::STOP));
}

class OrderWithoutStopPrice {
  public:
    std::string id{"old_order_id"};
    std::string instrument{"f_instrument"};
    std::string user_id{"test_user"};
    std::time_t timestamp{1700000000};
    float qty{10};
    float current_qty{4};
    float price{100};
    bool cancelled{false};
    Side side{Side::SELL};
    OrderType type{OrderType::LIMIT};
    OrderParams params{OrderParams::GTC};
    std::time_t expire_time{1800000000};

    template<class Archive>
    void serialize(Archive &a, const unsigned version){
      a & id & instrument & user_id & timestamp & qty & current_qty & price & cancelled & side & type & params & expire_time;
    }
};

TEST(OrderVersionTest, TestDeserializationWithoutStopPrice){
    auto old_order = std::make_shared<OrderWithoutStopPrice>();
    std::ostringstream oss;
    boost::archive::text_oarchive oa(oss);
    oa << old_order;

    std::shared_ptr<Order> order_from_db;
    std::istringstream iss(oss.str());
    boost::archive::text_iarchive ia(iss);
    ia >> order_from_db;

    ASSERT_EQ(order_from_db->get_id(), "old_order_id");
    ASSERT_EQ(order_from_db->get_user_id(), "test_user");
    ASSERT_FLOAT_EQ(order_from_db->get_initial_qty(), 10);
    ASSERT_FLOAT_EQ(order_from_db->get_qty(), 4);
    ASSERT_FLOAT_EQ(order_from_db->get_price(), 100);
    ASSERT_FLOAT_EQ(order_from_db->get_stop_price(), 0);
    ASSERT_FALSE(order_from_db->is_buy());
    ASSERT_EQ(order_from_db->get_expire_time(), 1800000000);
}

int main(int argc, char **argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
