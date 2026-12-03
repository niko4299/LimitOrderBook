#pragma once

#include<atomic>
#include<cstdint>
#include<memory>
#include<thread>

template<typename T>
class RingBuffer final {

    public:

        RingBuffer(std::size_t capacity): _capacity{capacity}, _cells(std::make_unique<Cell[]>(capacity)) {
            for (std::size_t i = 0; i < capacity; i++) {
                _cells[i].sequence.store(i, std::memory_order_relaxed);
            }
        }

        ~RingBuffer() = default;

        template <typename Arg>
        void push(Arg&& value){
            auto write_pos = _write_pos.load(std::memory_order_relaxed);
            while(true){
                auto& cell = _cells[write_pos % _capacity];
                auto sequence = cell.sequence.load(std::memory_order_acquire);
                auto diff = static_cast<std::int64_t>(sequence) - static_cast<std::int64_t>(write_pos);
                if (diff == 0) {
                    if (_write_pos.compare_exchange_weak(write_pos, write_pos + 1, std::memory_order_relaxed)) {
                        cell.value = T(std::forward<Arg>(value));
                        cell.sequence.store(write_pos + 1, std::memory_order_release);
                        return;
                    }
                } else if (diff < 0) {
                    std::this_thread::yield();
                    write_pos = _write_pos.load(std::memory_order_relaxed);
                } else {
                    write_pos = _write_pos.load(std::memory_order_relaxed);
                }
            }
        }

        bool pop(T& value){
            auto read_pos = _read_pos.load(std::memory_order_relaxed);
            while(true){
                auto& cell = _cells[read_pos % _capacity];
                auto sequence = cell.sequence.load(std::memory_order_acquire);
                auto diff = static_cast<std::int64_t>(sequence) - static_cast<std::int64_t>(read_pos + 1);
                if (diff == 0) {
                    if (_read_pos.compare_exchange_weak(read_pos, read_pos + 1, std::memory_order_relaxed)) {
                        value = std::move(cell.value);
                        cell.sequence.store(read_pos + _capacity, std::memory_order_release);
                        return true;
                    }
                } else if (diff < 0) {
                    return false;
                } else {
                    read_pos = _read_pos.load(std::memory_order_relaxed);
                }
            }
        }

    private:
        struct Cell {
            std::atomic<std::uint64_t> sequence;
            T value;
        };

        std::uint64_t _capacity;
        std::unique_ptr<Cell[]> _cells;
        alignas(64) std::atomic<std::uint64_t> _write_pos{0};
        alignas(64) std::atomic<std::uint64_t> _read_pos{0};
};
