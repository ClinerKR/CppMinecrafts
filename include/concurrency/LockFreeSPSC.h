// LockFreeSPSC.h
// 단일 프로듀서 단일 컨슈머용 lock-free 링버퍼.
// 게임 루프와 워커 스레드 간의 저지연 메시지 전송에 적합.

#ifndef CONCURRENCY_LOCKFREESPSC_H
#define CONCURRENCY_LOCKFREESPSC_H

#include <atomic>
#include <vector>
#include <cassert>
#include <optional>

namespace concurrency {

// T는 trivially copyable을 권장. 크기가 크면 포인터를 전송하세요.
template<typename T>
class LockFreeSPSC {
public:
    explicit LockFreeSPSC(size_t capacity)
        : capacity_(capacity), buffer_(capacity), head_(0), tail_(0) {
        assert(capacity >= 2);
    }

    // push: 실패하면 false 반환(버퍼 풀)
    bool push(const T& item) {
        size_t head = head_.load(std::memory_order_relaxed);
        size_t next = increment(head);
        if (next == tail_.load(std::memory_order_acquire)) {
            return false; // full
        }
        buffer_[head] = item;
        head_.store(next, std::memory_order_release);
        return true;
    }

    // pop: 성공하면 optional에 값 반환
    std::optional<T> pop() {
        size_t tail = tail_.load(std::memory_order_relaxed);
        if (tail == head_.load(std::memory_order_acquire)) {
            return std::nullopt; // empty
        }
        T val = buffer_[tail];
        tail_.store(increment(tail), std::memory_order_release);
        return val;
    }

private:
    size_t increment(size_t i) const { return (i + 1) % capacity_; }

    size_t capacity_;
    std::vector<T> buffer_;
    std::atomic<size_t> head_;
    std::atomic<size_t> tail_;
};

} // namespace concurrency

#endif // CONCURRENCY_LOCKFREESPSC_H
