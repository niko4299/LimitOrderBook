#include <gtest/gtest.h>
#include <cstdlib>

#include "../../src/utils/time.hpp"

class SessionFixture : public testing::Test {
    protected:
        virtual void SetUp() {
            setenv("TZ", "UTC", 1);
            tzset();
        }

        std::time_t utc(int year, int month, int day, int hour, int minute) {
            std::tm time{};
            time.tm_year = year - 1900;
            time.tm_mon = month - 1;
            time.tm_mday = day;
            time.tm_hour = hour;
            time.tm_min = minute;

            return timegm(&time);
        }

        SessionEvent next_event(std::time_t now) {
            return next_session_event(now, 9, 30, 17, 30);
        }
};

TEST_F(SessionFixture, TestBeforeOpening){
    auto event = next_event(utc(2024, 3, 4, 8, 0));

    ASSERT_TRUE(event.open);
    ASSERT_EQ(event.time, utc(2024, 3, 4, 9, 30));
}

TEST_F(SessionFixture, TestAtOpening){
    auto event = next_event(utc(2024, 3, 4, 9, 30));

    ASSERT_FALSE(event.open);
    ASSERT_EQ(event.time, utc(2024, 3, 4, 17, 30));
}

TEST_F(SessionFixture, TestDuringSession){
    auto event = next_event(utc(2024, 3, 4, 12, 0));

    ASSERT_FALSE(event.open);
    ASSERT_EQ(event.time, utc(2024, 3, 4, 17, 30));
}

TEST_F(SessionFixture, TestAtClosing){
    auto event = next_event(utc(2024, 3, 4, 17, 30));

    ASSERT_TRUE(event.open);
    ASSERT_EQ(event.time, utc(2024, 3, 5, 9, 30));
}

TEST_F(SessionFixture, TestAfterClosing){
    auto event = next_event(utc(2024, 3, 4, 20, 0));

    ASSERT_TRUE(event.open);
    ASSERT_EQ(event.time, utc(2024, 3, 5, 9, 30));
}

TEST_F(SessionFixture, TestFridayAfterClosing){
    auto event = next_event(utc(2024, 3, 8, 18, 0));

    ASSERT_TRUE(event.open);
    ASSERT_EQ(event.time, utc(2024, 3, 11, 9, 30));
}

TEST_F(SessionFixture, TestSaturday){
    auto event = next_event(utc(2024, 3, 9, 12, 0));

    ASSERT_TRUE(event.open);
    ASSERT_EQ(event.time, utc(2024, 3, 11, 9, 30));
}

TEST_F(SessionFixture, TestSundayMorning){
    auto event = next_event(utc(2024, 3, 10, 8, 0));

    ASSERT_TRUE(event.open);
    ASSERT_EQ(event.time, utc(2024, 3, 11, 9, 30));
}

TEST_F(SessionFixture, TestEndOfMonth){
    auto event = next_event(utc(2024, 1, 31, 18, 0));

    ASSERT_TRUE(event.open);
    ASSERT_EQ(event.time, utc(2024, 2, 1, 9, 30));
}

int main(int argc, char **argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
