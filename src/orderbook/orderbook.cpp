#include "orderbook.hpp"

OrderBook::OrderBook(std::string_view instrument, float market_price, std::shared_ptr<IOrderStore> order_repository, std::shared_ptr<ITradeStore> trade_repository):
     _instrument{instrument},
     _market_price{market_price},
     _order_repository{order_repository},
     _trade_repository{trade_repository} {

     auto orders = order_repository->get_all();
     for(auto& order: orders){
        if(order->get_instrument() != _instrument){
            continue;
        }

        order->set_sequence(++_sequence);
        if(order->has_param(OrderParams::STOP)){
            add_stop_order(order, order->is_buy() ? _bid_stop_orders : _ask_stop_orders);
        }else{
            auto limit = std::make_shared<Limit>(order->get_price());
            add_limit_order(order, limit, order->is_buy() ? _bid_limits : _ask_limits);
        }
        register_order(order);
     }
    }


std::uint64_t OrderBook::size() {
    return _orders.size();
}

OrderStatus OrderBook::add_order(std::shared_ptr<Order>&& order) {
    Defer enqueue_order([&](){_order_repository->enqueue(order);});

    order->set_sequence(++_sequence);
    auto status = process_order(order);
    activate_stop_orders();

    return status;
}

OrderStatus OrderBook::process_order(std::shared_ptr<Order>& order) {
    bool is_buy = order->is_buy();

    if (order->has_param(OrderParams::STOP)) {
        if (!is_stop_triggered(order)) {
            add_stop_order(order, is_buy ? _bid_stop_orders : _ask_stop_orders);
            register_order(order);

            return OrderStatus::ACCEPTED;
        }

        order->remove_params(OrderParams::STOP);
    }

    if (match_order(order, is_buy ? _ask_limits : _bid_limits)) {
        unregister_order(order);
        return OrderStatus::MATCHED;
    }

    if (order->get_type() == OrderType::MARKET || order->has_param(OrderParams::IOC)) {
        order->cancel();
        unregister_order(order);
        return OrderStatus::NOT_MATCHED;
    }

    auto limit = std::make_shared<Limit>(order->get_price());
    add_limit_order(order, limit, is_buy ? _bid_limits : _ask_limits);
    register_order(order);

    return OrderStatus::ACCEPTED;
}

void OrderBook::add_limit_order(std::shared_ptr<Order>& order, std::shared_ptr<Limit>& limit, RBTree<std::shared_ptr<Limit>, LimitComparator>& limits) {
    auto& maybe_orderbook_limit = limits.find(limit);
    if (maybe_orderbook_limit.has_value()) {
        auto orderbook_limit = *maybe_orderbook_limit;
        order->set_limit_parent(orderbook_limit);

        if (!orderbook_limit->_head) {
            orderbook_limit->_head = order;
            orderbook_limit->_tail = order.get();
        } else {
            auto pom = orderbook_limit->_tail;
            pom->_next = order;
            order->_prev = pom;
            orderbook_limit->_tail = order.get();
        }
        orderbook_limit->increase_volume(order->get_qty());
        orderbook_limit->increase_number_of_orders();

    } else {
        limits.insert(limit);
        order->set_limit_parent(limit);
        limit->_head = order;
        limit->_tail = order.get();
        limit->increase_volume(order->get_qty());
        limit->increase_number_of_orders();
    }
}

OrderStatus OrderBook::modify_order(std::shared_ptr<Order>&& order) {
    auto orderbook_entry = _orders.find(order->get_id());
    if (orderbook_entry != _orders.end() && !orderbook_entry->second->is_cancelled() && !orderbook_entry->second->is_fullfilled()) {
        auto existing_order = orderbook_entry->second;
        remove_order(existing_order);
        add_order(std::move(order));

        return OrderStatus::MODIFIED;
    }

    return OrderStatus::NOT_FOUND;
}

void OrderBook::remove_limit_order(std::shared_ptr<Order> orderbook_entry) {
    auto parent_limit = orderbook_entry->get_limit_parent();
    parent_limit->decrease_volume(orderbook_entry->get_qty());
    parent_limit->decrease_number_of_orders();

    if (orderbook_entry->_next && orderbook_entry->_prev) {
        orderbook_entry->_next->_prev = orderbook_entry->_prev;
        orderbook_entry->_prev->_next = orderbook_entry->_next;
    } else if (orderbook_entry->_prev) {
        orderbook_entry->_prev->_next = nullptr;
    } else if (orderbook_entry->_next) {
        orderbook_entry->_next->_prev = nullptr;
    }

    if (parent_limit->_head == orderbook_entry && parent_limit->_tail == orderbook_entry.get()) {
        parent_limit->_head = nullptr;
        parent_limit->_tail = nullptr;
    } else if (parent_limit->_head == orderbook_entry) {
        parent_limit->_head = orderbook_entry->_next;
    } else if (parent_limit->_tail == orderbook_entry.get()) {
        parent_limit->_tail = orderbook_entry->_prev;
    }

    orderbook_entry->_next = nullptr;
    orderbook_entry->_prev = nullptr;
}

bool OrderBook::match_order(std::shared_ptr<Order>& order, RBTree<std::shared_ptr<Limit>, LimitComparator>& limits) {
    const bool is_buy = order->is_buy();
    const auto order_type = order->get_type();
    if (order->has_param(OrderParams::AON) && !can_fill_order(order, limits)) {
        return false;
    }

    std::vector<std::shared_ptr<Limit>> filled_limits;
    std::vector<std::shared_ptr<Order>> changed_orders;
    Defer remove_filled_limits([&](){
        for (auto& limit : filled_limits) {
            limits.remove(limit);
        };

        for(auto& order: changed_orders){
         _order_repository->enqueue(order);
        }
    }
    );

    for (auto it = limits.begin(); it.valid(); it++) {
        auto& opposite_limit = *it;

        auto cross_price = calculate_cross_price(order, opposite_limit, order_type, is_buy);
        if(!cross_price.has_value()){
            break;
        }

        process_limit_order(opposite_limit, order, *cross_price, changed_orders);
        if (opposite_limit->empty()) {
            filled_limits.push_back(opposite_limit);
        }

        if (order->get_qty() == 0) {
            return true;
        }
    }

    return false;
}

bool OrderBook::can_fill_order(const std::shared_ptr<Order>& order, RBTree<std::shared_ptr<Limit>, LimitComparator>& limits) {
    auto remaining_qty = order->get_qty();

    for (auto it = limits.begin(); it.valid(); it++) {
        auto& opposite_limit = *it;
        if (!calculate_cross_price(order, opposite_limit, order->get_type(), order->is_buy()).has_value()) {
            return false;
        }

        for (auto curr_order = opposite_limit->_head; curr_order; curr_order = curr_order->_next) {
            if (curr_order->has_param(OrderParams::AON) && curr_order->get_qty() > remaining_qty) {
                continue;
            }

            remaining_qty -= std::min(curr_order->get_qty(), remaining_qty);
            if (remaining_qty == 0) {
                return true;
            }
        }
    }

    return false;
}

std::optional<float> OrderBook::calculate_cross_price(const std::shared_ptr<Order>& order,
                                                    const std::shared_ptr<Limit>& opposite_limit,
                                                    OrderType order_type,
                                                    bool is_buy) {
    if (order_type == OrderType::MARKET) {
        return opposite_limit->get_price();
    } else if ((is_buy && order->get_price() < opposite_limit->get_price()) ||
               (!is_buy && order->get_price() > opposite_limit->get_price())) {
        return std::nullopt;
    } else if (order_type == OrderType::LIMIT){
        return is_buy ? order->get_price() : opposite_limit->get_price();
    }

    return std::nullopt;
}

void OrderBook::process_limit_order(const std::shared_ptr<Limit>& opposite_limit, std::shared_ptr<Order>& order, float cross_price, std::vector<std::shared_ptr<Order>>& changed_orders) {
    auto curr_order = opposite_limit->_head;
    while (order->get_qty() > 0 && curr_order) {
        auto next_order = curr_order->_next;
        resolve_orders(curr_order, order, cross_price, changed_orders);
        if (curr_order->is_fullfilled()) {
            remove_limit_order(curr_order);
            unregister_order(curr_order);
        }

        curr_order = next_order;
    }
}

void OrderBook::resolve_orders(std::shared_ptr<Order>& curr_order,
                               std::shared_ptr<Order>& order, float cross_price,
                               std::vector<std::shared_ptr<Order>>& changed_orders) {
    auto curr_order_qty = curr_order->get_qty();
    auto order_qty = order->get_qty();
    auto before_trade = order_qty;

    if (curr_order->has_param(OrderParams::AON) && curr_order_qty > order_qty) {
        return;
    }

    if (curr_order_qty >= order_qty) {
        curr_order->decrease_qty(order_qty);
        order->fill();
    } else {
        order->decrease_qty(curr_order_qty);
        curr_order->fill();
    }

    if (order->get_qty() != before_trade) {
        auto volume = before_trade - order->get_qty();
        curr_order->get_limit_parent()->decrease_volume(volume);
        set_market_price(cross_price);
        handle_trade(order, curr_order, volume, cross_price);
        changed_orders.push_back(curr_order);
    }
}

Spread OrderBook::get_spread() {
    auto& best_bid = _bid_limits.last();
    auto& best_ask = _ask_limits.first();
    float best_ask_price = -1;
    float best_bid_price = -1;
    if (best_ask.has_value()) {
        best_ask_price = best_ask.value()->get_price();
    }

    if (best_bid.has_value()) {
        best_bid_price = best_bid.value()->get_price();
    }

    return {best_bid_price, best_ask_price, _market_price};
}

OrderStatus OrderBook::cancel_order(std::string_view order_id) {
    auto orderbook_entry = _orders.find(order_id);
    if (orderbook_entry != _orders.end()) {
        auto order = orderbook_entry->second;
        remove_order(order);

        return OrderStatus::CANCELLED;
    }

    return OrderStatus::NOT_FOUND;
}

void OrderBook::remove_order(std::shared_ptr<Order>& order) {
    order->cancel();
    if (order->has_param(OrderParams::STOP)) {
        remove_stop_order(order);
    } else {
        auto parent_limit = order->get_limit_parent();
        remove_limit_order(order);
        if (parent_limit->empty()) {
            (order->is_buy() ? _bid_limits : _ask_limits).remove(parent_limit);
        }
    }

    unregister_order(order);
    _order_repository->enqueue(order);
}

void OrderBook::register_order(std::shared_ptr<Order>& order) {
    auto orderbook_entry = _orders.find(order->get_id());
    if (orderbook_entry != _orders.end()) {
        _orders.erase(orderbook_entry);
    }
    _orders.emplace(order->get_id(), order);

    if (order->has_param(OrderParams::GFD) || order->has_param(OrderParams::GTD)) {
        _date_orders.insert(order);
    }
}

void OrderBook::unregister_order(const std::shared_ptr<Order>& order) {
    auto orderbook_entry = _orders.find(order->get_id());
    if (orderbook_entry != _orders.end() && orderbook_entry->second == order) {
        _orders.erase(orderbook_entry);
    }

    if (order->has_param(OrderParams::GFD) || order->has_param(OrderParams::GTD)) {
        _date_orders.remove(order);
    }
}

void OrderBook::add_stop_order(std::shared_ptr<Order>& order, RBTree<std::shared_ptr<Order>, OrderComparator>& orders) {
    orders.insert(order);
}

void OrderBook::remove_stop_order(std::shared_ptr<Order>& stop_order) {
    if (stop_order->is_buy()) {
        _bid_stop_orders.remove(stop_order);
    } else {
        _ask_stop_orders.remove(stop_order);
    }
}

std::vector<std::shared_ptr<Order>> OrderBook::get_bids() {
    std::vector<std::shared_ptr<Order>> bid_orders{};

    for (auto it = _bid_limits.begin(); it.valid(); it++) {
        auto order = (*it)->_head;
        while (order) {
            bid_orders.push_back(order);
            order = order->_next;
        }
    }

    return bid_orders;
}

std::vector<std::shared_ptr<Order>> OrderBook::get_asks() {
    std::vector<std::shared_ptr<Order>> ask_orders{};

    for (auto it = _ask_limits.begin(); it.valid(); it++) {
        auto order = (*it)->_head;
        while (order) {
            ask_orders.push_back(order);
            order = order->_next;
        }
    }

    return ask_orders;
}

std::vector<std::shared_ptr<Order>> OrderBook::get_bid_stop_orders() {
    std::vector<std::shared_ptr<Order>> bid_stop_orders{};

    for (auto it = _bid_stop_orders.begin(); it.valid(); it++) {
        bid_stop_orders.push_back(*it);
    }

    return bid_stop_orders;
}

std::vector<std::shared_ptr<Order>> OrderBook::get_ask_stop_orders() {
    std::vector<std::shared_ptr<Order>> ask_stop_orders{};

    for (auto it = _ask_stop_orders.begin(); it.valid(); it++) {
        ask_stop_orders.push_back(*it);
    }

    return ask_stop_orders;
}

bool OrderBook::is_stop_triggered(const std::shared_ptr<Order>& stop_order) {
    if (stop_order->is_buy()) {
        return _market_price >= stop_order->get_stop_price();
    }

    return _market_price <= stop_order->get_stop_price();
}

std::vector<std::shared_ptr<Order>> OrderBook::get_triggered_stop_orders() {
    std::vector<std::shared_ptr<Order>> triggered_orders;

    for (auto it = _bid_stop_orders.begin(); it.valid() && is_stop_triggered(*it); it++) {
        triggered_orders.push_back(*it);
    }

    for (auto it = _ask_stop_orders.begin(); it.valid() && is_stop_triggered(*it); it++) {
        triggered_orders.push_back(*it);
    }

    return triggered_orders;
}

void OrderBook::activate_stop_orders() {
    auto triggered_orders = get_triggered_stop_orders();
    while (!triggered_orders.empty()) {
        for (auto& order : triggered_orders) {
            remove_stop_order(order);
            order->remove_params(OrderParams::STOP);
        }

        for (auto& order : triggered_orders) {
            process_order(order);
            _order_repository->enqueue(order);
        }

        triggered_orders = get_triggered_stop_orders();
    }
}

std::vector<SnapshotLimit> OrderBook::get_snapshot_bids() {
    std::vector<SnapshotLimit> bid_orders{};

    for (auto it = _bid_limits.begin(); it.valid(); it++) {
        bid_orders.push_back(SnapshotLimit{(*it)->get_price(), (*it)->get_active_volume()});
    }

    return bid_orders;
}

std::vector<SnapshotLimit> OrderBook::get_snapshot_asks() {
    std::vector<SnapshotLimit> ask_orders{};

    for (auto it = _ask_limits.begin(); it.valid(); it++) {
        ask_orders.push_back(SnapshotLimit{(*it)->get_price(), (*it)->get_active_volume()});
    }

    return ask_orders;
}

Snapshot OrderBook::get_snapshot(){
    return Snapshot{get_snapshot_asks(), get_snapshot_bids(), get_spread()};
}

std::string_view OrderBook::get_instrument() {
    return _instrument;
}

float OrderBook::get_market_price() {
    return _market_price;
}

void OrderBook::set_market_price(float price) {
    _market_price = price;
}

void OrderBook::handle_trade(std::shared_ptr<Order>& recieved_order, std::shared_ptr<Order>& orderbook_entry, float volume, float price){
        Trade trade;

        trade.timestamp_ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
        trade.instrument = _instrument;
        if(recieved_order->is_buy()){
            trade.buyer_id = recieved_order->get_user_id();
            trade.buyer_order_id = recieved_order->get_id();
            trade.seller_id = orderbook_entry->get_user_id();
            trade.seller_order_id = orderbook_entry->get_id();
        }else{
            trade.buyer_id = orderbook_entry->get_user_id();
            trade.buyer_order_id = orderbook_entry->get_id();
            trade.seller_id = recieved_order->get_user_id();
            trade.seller_order_id = recieved_order->get_id();
        }
        trade.volume = volume;
        trade.price = price;

        _trade_repository->enqueue(trade);
}


// Run at the end of each day.
void OrderBook::check_date_orders(){
    std::vector<std::shared_ptr<Order>> removed_orders;
    std::time_t now = std::time(0) + 3600; // add one hour

    for(auto it = _date_orders.begin(); it.valid(); it++){
        if((*it)->has_param(OrderParams::GFD) || (*it)->get_expire_time() < now){
            removed_orders.push_back(*it);
        }else{
            break;
        }
    }

    for(auto& order: removed_orders){
        remove_order(order);
    }
}

std::vector<std::shared_ptr<Order>> OrderBook::get_orders_with_experation(){
    std::vector<std::shared_ptr<Order>> orders;

    for (auto it = _date_orders.begin(); it.valid(); it++) {
        orders.push_back(*it);
    }

    return orders;
}
