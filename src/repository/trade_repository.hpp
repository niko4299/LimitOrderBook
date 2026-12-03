#pragma once

#include <optional>
#include <thread>
#include <stdexcept>

#include <cassandra.h>

#include "../data_structures/trade.hpp"
#include "../utils/ringbuffer.hpp"
#include "stores.hpp"

class TradeRepository : public ITradeStore{
    
    public:
        TradeRepository(std::string&& hosts, uint32_t batch_size, std::size_t ringbuffer_size);
        
        TradeRepository() = default;

        ~TradeRepository();

        void process_messages(std::stop_token s);

        bool save(Trade trade);

        std::vector<Trade> get_all_trades();

        std::vector<Trade> get_trades_of_day(std::string_view instrument, std::int64_t timestamp_ms);

        bool run_query(std::string&& query);

        void enqueue(Trade& trade) const override;
        
        TradeRepository(TradeRepository const &) = delete;
        TradeRepository(TradeRepository &&) = delete;
        TradeRepository &operator=(TradeRepository const &) = delete;
        TradeRepository &operator=(TradeRepository &&) = delete;

    private:
    
        const CassPrepared* prepare(const char* query);

        std::vector<Trade> execute(CassStatement* statement);

        CassCluster* _cluster;
        CassSession* _session;
        CassUuidGen* _uuid_gen;
        uint32_t _batch_size;
        std::unique_ptr<RingBuffer<Trade>> _ring_buffer;
        const CassPrepared* _prepared_insert_query;
        const char* _query_all = "SELECT * FROM orderbook.trades";
        const CassPrepared* _prepared_select_by_day_query;
        std::jthread _thread; 
};
