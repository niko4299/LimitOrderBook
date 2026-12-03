#include <gtest/gtest.h>
#include <thread>
#include <vector>

#include "../../src/utils/ringbuffer.hpp"

// Define a test fixture
class RingBufferTest : public ::testing::Test {
protected:
    void SetUp() override {
        _ringbuffer = std::make_unique<RingBuffer<int>>(_capacity);
    }

    std::size_t _capacity = 10;
    std::unique_ptr<RingBuffer<int>> _ringbuffer;
};

TEST_F(RingBufferTest, InsertPopMultiSaftey) {
    std::vector<int> test_vector = {4,5,7,2,6,7,8,9};
    int rounds = 1000;
    int sum = 0;
    int test_sum = 0;

    std::thread consumer([&](){
        for(std::size_t i = 0; i < rounds * test_vector.size(); i++){
            int n;
            while(!_ringbuffer->pop(n)){
            }
            test_sum += n;
        }
    });

    for(int round = 0; round < rounds; round++){
        for (auto i : test_vector){
            _ringbuffer->push(i);
            sum += i;
        }
    }

    consumer.join();

    EXPECT_EQ(sum, test_sum);
}

TEST_F(RingBufferTest, MultipleProducers) {
    std::size_t producers = 4;
    std::size_t pushes_per_producer = 10000;
    std::uint64_t test_sum = 0;

    std::thread consumer([&](){
        for(std::size_t i = 0; i < producers * pushes_per_producer; i++){
            int n;
            while(!_ringbuffer->pop(n)){
            }
            test_sum += n;
        }
    });

    std::vector<std::thread> threads;
    for(std::size_t producer = 0; producer < producers; producer++){
        threads.emplace_back([&, producer](){
            for(std::size_t i = 0; i < pushes_per_producer; i++){
                _ringbuffer->push(static_cast<int>(producer + 1));
            }
        });
    }

    for(auto& thread : threads){
        thread.join();
    }
    consumer.join();

    EXPECT_EQ(test_sum, pushes_per_producer * (1 + 2 + 3 + 4));
}

TEST_F(RingBufferTest, FillToCapacity) {
    for(std::size_t i = 0; i < _capacity; i++){
        _ringbuffer->push(static_cast<int>(i));
    }

    int value;
    for(std::size_t i = 0; i < _capacity; i++){
        ASSERT_TRUE(_ringbuffer->pop(value));
        ASSERT_EQ(value, static_cast<int>(i));
    }

    ASSERT_FALSE(_ringbuffer->pop(value));
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
