#include "order.hpp"
#include "limit.hpp"

Order::Order(std::string_view id, std::string_view instrument, std::string_view user_id, float qty, float price, Side side, OrderParams params,
             OrderType type, time_t expire_time)
    : _id{id}
    , _instrument{instrument}
    , _user_id{user_id}
    , _timestamp{time(0)}
    , _qty{qty}
    , _current_qty{qty}
    , _price{price}
    , _side{side}
    , _params{params}
    , _type{type}
    , _expire_time{expire_time} {}

Order::Order(std::string_view instrument, std::string_view user_id, float qty, float price, Side side, OrderParams params,
             OrderType type, time_t expire_time )
    : _instrument{instrument}
    , _user_id{user_id}
    , _timestamp{time(0)}
    , _qty{qty}
    , _current_qty{qty}
    , _price{price}
    , _side{side}
    , _params{params}
    , _type{type}
    , _expire_time{expire_time} {}

// Used for stop orders
Order::Order(std::string_view id, std::string_view instrument, std::string_view user_id, float qty, float price, float stop_price, Side side,
             OrderParams params, OrderType type, time_t expire_time)
    : _id{id}
    , _instrument{instrument}
    , _user_id{user_id}
    , _timestamp{time(0)}
    , _qty{qty}
    , _current_qty{qty}
    , _price{price}
    , _stop_price{stop_price}
    , _side{side}
    , _params{params}
    , _type{type}
    , _expire_time{expire_time} {}

Order::Order(std::string_view instrument, std::string_view user_id, float qty, float price, float stop_price, Side side,
             OrderParams params, OrderType type, time_t expire_time)
    : _instrument{instrument}
    , _user_id{user_id}
    , _timestamp{time(0)}
    , _qty{qty}
    , _current_qty{qty}
    , _price{price}
    , _stop_price{stop_price}
    , _side{side}
    , _params{params}
    , _type{type}
    , _expire_time{expire_time} {}

void Order::set_id(std::string_view id){
    _id = id;
}

std::string& Order::get_id() {
    return _id;
}

float Order::get_price() {
    return _price;
}

float Order::get_stop_price() {
    return _stop_price;
}

void Order::set_price(float price) {
    _price = price;
}

bool Order::is_buy() {
    return _side == Side::BUY;
}

void Order::cancel() {
    _cancelled = true;
}

bool Order::is_cancelled() {
    return _cancelled;
}

float Order::get_qty() {
    return _current_qty;
}

bool Order::is_fullfilled() {
    return _current_qty == 0;
}

void Order::set_limit_parent(std::shared_ptr<Limit>& limit) {
    _parent = limit;
}

std::shared_ptr<Limit> Order::get_limit_parent() {
    return _parent.lock();
}

void Order::increase_qty(float delta_qty) {
    _current_qty += delta_qty;
}

void Order::decrease_qty(float delta_qty) {
    if (delta_qty > _current_qty) {
        throw std::invalid_argument("Modifying quantity must not be bigger than current quantity");
    }

    _current_qty -= delta_qty;
}

void Order::fill() {
    _current_qty = 0;
}

OrderType Order::get_type() {
    return _type;
}

void Order::set_params(OrderParams params) {
    _params = params;
}

std::string& Order::get_user_id() {
    return _user_id;
}

std::string& Order::get_instrument(){
    return _instrument;
}

std::time_t Order::get_timestamp() const {
    return _timestamp;
}

float Order::get_initial_qty() const {
    return _qty;
}

std::uint8_t Order::get_type_uint8(){
    return static_cast<std::uint64_t>(_type);
}

std::uint8_t Order::get_side_uint8(){
    return static_cast<std::uint64_t>(_side);
}

std::uint64_t Order::get_params_uint64(){
    return static_cast<std::uint64_t>(_params);
}

Side Order::get_side(){
    return _side;
}

std::time_t Order::get_expire_time(){
    return _expire_time;
}

void Order::set_expire_time(uint64_t time_unix){
    _expire_time = time_unix;
}



bool Order::has_param(OrderParams param) const {
    return (static_cast<std::uint64_t>(_params) & static_cast<std::uint64_t>(param)) == static_cast<std::uint64_t>(param);
}

void Order::remove_params(OrderParams params) {
    _params = static_cast<OrderParams>(static_cast<std::uint64_t>(_params) & ~static_cast<std::uint64_t>(params));
}

void Order::set_sequence(std::uint64_t sequence) {
    _sequence = sequence;
}

std::uint64_t Order::get_sequence() const {
    return _sequence;
}

std::shared_ptr<Order> Order::clone() {
    auto order = std::make_shared<Order>(_id, _instrument, _user_id, _qty, _price, _stop_price, _side, _params, _type, _expire_time);
    order->_timestamp = _timestamp;
    order->_current_qty = _current_qty;
    order->_cancelled = _cancelled;
    order->_sequence = _sequence;

    return order;
}

bool Order::operator==(const Order& other) {
    return _id == other._id && _user_id == other._user_id && _cancelled == other._cancelled && _side == other._side &&
           _price == other._price && _qty == other._qty && _current_qty == other._current_qty && _instrument == other._instrument &&
           std::difftime(_timestamp, other._timestamp) == 0.0;
}

bool Order::operator!=(const Order& other) {
    return !(*this == other);
}
