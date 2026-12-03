#include "trade_repository.hpp"


TradeRepository::TradeRepository(std::string&& hosts, uint32_t batch_size, std::size_t ringbuffer_size) {
    _cluster = cass_cluster_new();
    _session = cass_session_new();
    _uuid_gen = cass_uuid_gen_new();

    cass_cluster_set_contact_points(_cluster, hosts.c_str());
    auto connect_future = std::unique_ptr<CassFuture, decltype(&cass_future_free)>(cass_session_connect(_session, _cluster), &cass_future_free);

    if (cass_future_error_code(connect_future.get()) != CASS_OK){
      throw std::runtime_error("Failed connecting to scylla db.");
    }

    _prepared_insert_query = prepare("INSERT INTO orderbook.trades (instrument, trade_date, timestamp, trade_id, buyer_id, seller_id, buyer_order_id, seller_order_id, volume, price) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?);");
    _prepared_select_by_day_query = prepare("SELECT * FROM orderbook.trades WHERE instrument=? AND trade_date=?;");

    _batch_size = batch_size;
    _ring_buffer = std::make_unique<RingBuffer<Trade>>(ringbuffer_size);
    _thread = std::jthread(std::bind_front(&TradeRepository::process_messages, this));
}

const CassPrepared* TradeRepository::prepare(const char* query){
    auto prepare_future = std::unique_ptr<CassFuture, decltype(&cass_future_free)>(cass_session_prepare(_session, query), &cass_future_free);
    if (cass_future_error_code(prepare_future.get()) != CASS_OK){
      throw std::runtime_error(std::string("Failed preparing query: ") + query);
    }

    return cass_future_get_prepared(prepare_future.get());
}

void TradeRepository::enqueue(Trade& trade) const {
    _ring_buffer->push(trade);
}

void TradeRepository::process_messages(std::stop_token s){
    Trade trade;
    while(!s.stop_requested()){
        if(_ring_buffer->pop(trade)){
            save(trade);
        }
    }
}

TradeRepository::~TradeRepository() {
    _thread.request_stop();
    _thread.join();

    cass_prepared_free(_prepared_insert_query);
    cass_prepared_free(_prepared_select_by_day_query);

    auto close_future = cass_session_close(_session);
    cass_future_wait(close_future);
    cass_future_free(close_future);

    cass_session_free(_session);
    cass_cluster_free(_cluster);
    cass_uuid_gen_free(_uuid_gen);
}

bool TradeRepository::save(Trade trade) {
    CassUuid trade_id;
    cass_uuid_gen_time(_uuid_gen, &trade_id);

    CassStatement* bound_statement = cass_prepared_bind(_prepared_insert_query);
    cass_statement_bind_string_n(bound_statement, 0, trade.instrument.data(), trade.instrument.size());
    cass_statement_bind_uint32(bound_statement, 1, cass_date_from_epoch(trade.timestamp_ms / 1000));
    cass_statement_bind_int64(bound_statement, 2, trade.timestamp_ms);
    cass_statement_bind_uuid(bound_statement, 3, trade_id);
    cass_statement_bind_string_n(bound_statement, 4, trade.buyer_id.data(), trade.buyer_id.size());
    cass_statement_bind_string_n(bound_statement, 5, trade.seller_id.data(), trade.seller_id.size());
    cass_statement_bind_string_n(bound_statement, 6, trade.buyer_order_id.data(), trade.buyer_order_id.size());
    cass_statement_bind_string_n(bound_statement, 7, trade.seller_order_id.data(), trade.seller_order_id.size());
    cass_statement_bind_float(bound_statement, 8, trade.volume);
    cass_statement_bind_float(bound_statement, 9, trade.price);

    CassFuture* exec_future = cass_session_execute(_session, bound_statement);
    cass_future_wait(exec_future);

    bool ok = cass_future_error_code(exec_future) == CASS_OK;

    cass_future_free(exec_future);
    cass_statement_free(bound_statement);

    return ok;
}

std::string get_column_string(const CassRow* row, const char* column_name){
    const CassValue* value = cass_row_get_column_by_name(row, column_name);
    const char* column_value;
    size_t length;
    cass_value_get_string(value, &column_value, &length);

    return std::string(column_value, length);
}

float get_column_float(const CassRow* row, const char* column_name){
    const CassValue* value = cass_row_get_column_by_name(row, column_name);
    float column_value;
    cass_value_get_float(value, &column_value);

    return column_value;
}

std::int64_t get_column_int64(const CassRow* row, const char* column_name){
    const CassValue* value = cass_row_get_column_by_name(row, column_name);
    cass_int64_t column_value;
    cass_value_get_int64(value, &column_value);

    return column_value;
}

std::string get_column_uuid(const CassRow* row, const char* column_name){
    const CassValue* value = cass_row_get_column_by_name(row, column_name);
    CassUuid column_value;
    cass_value_get_uuid(value, &column_value);

    char uuid_string[CASS_UUID_STRING_LENGTH];
    cass_uuid_string(column_value, uuid_string);

    return std::string(uuid_string);
}

Trade convert_to_trade(const CassRow* row){
    Trade trade;

    trade.buyer_id = get_column_string(row, "buyer_id");
    trade.seller_id = get_column_string(row, "seller_id");
    trade.buyer_order_id = get_column_string(row, "buyer_order_id");
    trade.seller_order_id = get_column_string(row, "seller_order_id");
    trade.instrument = get_column_string(row, "instrument");
    trade.volume = get_column_float(row, "volume");
    trade.price = get_column_float(row, "price");
    trade.timestamp_ms = get_column_int64(row, "timestamp");
    trade.trade_id = get_column_uuid(row, "trade_id");

    return trade;
}

std::vector<Trade> TradeRepository::execute(CassStatement* statement){
    CassFuture* result_future = cass_session_execute(_session, statement);
    std::vector<Trade> trades{};

    if (cass_future_error_code(result_future) == CASS_OK) {
        const CassResult* result = cass_future_get_result(result_future);
        CassIterator* iterator = cass_iterator_from_result(result);

        while (cass_iterator_next(iterator)) {
            trades.push_back(convert_to_trade(cass_iterator_get_row(iterator)));
        }

        cass_iterator_free(iterator);
        cass_result_free(result);
    }

    cass_statement_free(statement);
    cass_future_free(result_future);

    return trades;
}

std::vector<Trade> TradeRepository::get_all_trades(){
    return execute(cass_statement_new(_query_all, 0));
}

std::vector<Trade> TradeRepository::get_trades_of_day(std::string_view instrument, std::int64_t timestamp_ms){
    auto statement = cass_prepared_bind(_prepared_select_by_day_query);

    cass_statement_bind_string_n(statement, 0, instrument.data(), instrument.size());
    cass_statement_bind_uint32(statement, 1, cass_date_from_epoch(timestamp_ms / 1000));

    return execute(statement);
}

bool TradeRepository::run_query(std::string&& query){
    CassStatement* statement = cass_statement_new(query.c_str(), 0);

    CassFuture* result_future = cass_session_execute(_session, statement);
    bool ok = cass_future_error_code(result_future) == CASS_OK;

    cass_statement_free(statement);
    cass_future_free(result_future);
    return ok;
}
