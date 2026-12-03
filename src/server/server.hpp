#include <iostream>
#include <chrono>
#include <memory>
#include <vector>

#include <seastar/core/seastar.hh>
#include <seastar/core/future-util.hh>
#include <seastar/core/app-template.hh>
#include <seastar/http/routes.hh>
#include <seastar/http/request.hh>
#include <seastar/http/function_handlers.hh>
#include <seastar/http/httpd.hh>
#include <seastar/core/sleep.hh>
#include <seastar/coroutine/all.hh>
#include <seastar/util/log.hh>

#include "../exchange/exchange.hpp"
#include "handlers/order_handler.hpp"
#include "handlers/orderbook_info_handler.hpp"

class SeastarServer {

    public:
        SeastarServer(std::string name, std::string address, std::uint16_t port, std::shared_ptr<Exchange>& exchange);

        void start();

        seastar::future<> stop();

    private:

        void set_routes(seastar::httpd::routes& routes);

        seastar::httpd::match_rule* create_order_route(OrderHandler& order_handler);

        seastar::httpd::match_rule* update_order_route(OrderHandler& order_handler);

        seastar::httpd::match_rule* get_order_route(OrderHandler& order_handler);

        seastar::httpd::match_rule* cancel_order_route(OrderHandler& order_handler);

        seastar::httpd::match_rule* get_orderbook_snapshot_route(OrderBookInfoHandler& orderbook_info_handler);

        std::string _address;
        std::uint16_t _port;
        std::shared_ptr<Exchange> _exchange;
        std::vector<std::unique_ptr<OrderHandler>> _order_handlers;
        std::vector<std::unique_ptr<OrderBookInfoHandler>> _orderbook_info_handlers;
        std::unique_ptr<seastar::httpd::http_server_control> _server;
};
