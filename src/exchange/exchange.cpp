#include "exchange.hpp"

#include <boost/range/irange.hpp>
#include <seastar/core/loop.hh>
#include <seastar/core/smp.hh>

Exchange::Exchange(
    std::vector<std::pair<std::string,float>>& instruments_info,
    std::shared_ptr<IOrderStore> order_repository,
    std::shared_ptr<ITradeStore> trade_repository,
    bool ignore_working_hours
): _order_repo{order_repository}, _trade_repo{trade_repository} {
    for(auto& [instrument, starting_price]: instruments_info){
        add_instrument(instrument, starting_price);
    }

    if(!ignore_working_hours){
        schedule_session_event();
    }else{
        _working = true;
    }
};

seastar::future<OrderStatus> Exchange::add_order(std::string_view instrument, std::shared_ptr<Order>&& order){
    auto idx = _instrument_idx.at(instrument);
    auto orderbook = _orderbooks[idx].get();

    return seastar::smp::submit_to(owner_shard(idx), [orderbook, order = std::move(order)]() mutable {
        return orderbook->add_order(std::move(order));
    });
};

seastar::future<OrderStatus> Exchange::modify_order(std::string_view instrument, std::shared_ptr<Order>&& order){
    auto idx = _instrument_idx.at(instrument);
    auto orderbook = _orderbooks[idx].get();

    return seastar::smp::submit_to(owner_shard(idx), [orderbook, order = std::move(order)]() mutable {
        return orderbook->modify_order(std::move(order));
    });
};

seastar::future<OrderStatus> Exchange::cancel_order(std::string_view instrument, std::string_view order_id){
    auto idx = _instrument_idx.at(instrument);
    auto orderbook = _orderbooks[idx].get();

    return seastar::smp::submit_to(owner_shard(idx), [orderbook, order_id = std::string(order_id)]() {
        return orderbook->cancel_order(order_id);
    });
};

bool Exchange::add_instrument(std::string_view instrument, float starting_price){
    if (instrument_exists(instrument)){
        return false;
    }

    _orderbooks.push_back(std::make_unique<OrderBook>(instrument, starting_price, _order_repo, _trade_repo));
    _instrument_idx[_orderbooks.back()->get_instrument()] = _orderbooks.size() - 1;

    return true;
};

bool Exchange::instrument_exists(std::string_view instrument){
    if(_instrument_idx.find(instrument) != _instrument_idx.end()){
        return true;
    }

    return false;
}

std::optional<std::shared_ptr<Order>> Exchange::get_order(std::string_view order_id) {
    return _order_repo->get(order_id);
}

// TODO: Refactor this to use snapshot repository (when implemented) and not orderbook directly.
seastar::future<Snapshot> Exchange::get_orderbook_snapshot(std::string_view instrument){
    auto idx = _instrument_idx.at(instrument);
    auto orderbook = _orderbooks[idx].get();

    return seastar::smp::submit_to(owner_shard(idx), [orderbook]() {
        return orderbook->get_snapshot();
    });
}

bool Exchange::is_working(){
    return _working.load();
}

seastar::future<> Exchange::check_date_orders(){
    return seastar::parallel_for_each(boost::irange<std::size_t>(0, _orderbooks.size()), [this](std::size_t idx) {
        auto orderbook = _orderbooks[idx].get();

        return seastar::smp::submit_to(owner_shard(idx), [orderbook]() {
            orderbook->check_date_orders();
        });
    });
};

seastar::future<> Exchange::stop(){
    _session_timer.cancel();

    return _gate.close();
}

unsigned Exchange::owner_shard(std::size_t idx){
    return idx % seastar::smp::count;
}

void Exchange::schedule_session_event(){
    auto now = std::time(0);
    auto event = next_session_event(now, opening_h, opening_m, closing_h, closing_m);

    _working = !event.open;
    _session_timer.set_callback([this, open = event.open](){
        on_session_event(open);
    });
    _session_timer.arm(std::chrono::seconds(event.time - now));
}

void Exchange::on_session_event(bool open){
    if(!open){
        _working = false;
        (void)seastar::with_gate(_gate, [this](){
            return check_date_orders();
        });
    }

    schedule_session_event();
}
