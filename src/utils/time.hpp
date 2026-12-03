#pragma once

#include <ctime>

struct SessionEvent {
    std::time_t time;
    bool open;
};

inline std::time_t at_time_of_day(std::tm day, int hour, int minute) {
    day.tm_hour = hour;
    day.tm_min = minute;
    day.tm_sec = 0;
    day.tm_isdst = -1;

    return std::mktime(&day);
}

inline bool is_trading_day(const std::tm& day) {
    return day.tm_wday != 0 && day.tm_wday != 6;
}

inline SessionEvent next_session_event(std::time_t now, int opening_h, int opening_m, int closing_h, int closing_m) {
    std::tm day{};
    localtime_r(&now, &day);

    if (is_trading_day(day)) {
        auto opening_time = at_time_of_day(day, opening_h, opening_m);
        if (now < opening_time) {
            return {opening_time, true};
        }

        auto closing_time = at_time_of_day(day, closing_h, closing_m);
        if (now < closing_time) {
            return {closing_time, false};
        }
    }

    do {
        day.tm_mday += 1;
        day.tm_hour = 12;
        day.tm_isdst = -1;
        std::mktime(&day);
    } while (!is_trading_day(day));

    return {at_time_of_day(day, opening_h, opening_m), true};
}
