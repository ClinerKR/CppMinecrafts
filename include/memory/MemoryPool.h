// MemoryPool.h
// 고성능 메모리 풀(헤더 온리). 블록 단위 할당, atomic 프리리스트를 사용하여 빠른 할당/해제를 지원.
// 설계 목표: 게임 엔티티 같은 빈번한 작은 객체에 대해 캐시 친화적이고 낮은 지연 보장.

#ifndef MEMORY_MEMORYPOOL_H
#define MEMORY_MEMORYPOOL_H

#include <atomic>
#include <cstddef>
#include <vector>
#include <memory>
#include <new>
#include <cassert>

namespace memory {

// 간단한 intrusive node를 사용하는 lock-free 프리리스트 기반 풀
template<typename T>
class MemoryPool {
public:
    // blockSize: 한 번에 미리 할당할 객체 수
    MemoryPool(size_t blockSize = 256)
        : blockSize_(blockSize), freeList_(nullptr) {
        allocateBlock();
    }

    ~MemoryPool() {
        // 할당된 블록들 해제
        for (void* b : blocks_) ::operator delete(b);
    }

    // acquire: 객체 메모리 반환(초기화는 호출자 책임)
    T* acquire() {
        // 프리리스트에서 팝
        Node* node = popFree();
        if (!node) {
            allocateBlock();
            node = popFree();
            if (!node) return nullptr; // OOM
        }
        return reinterpret_cast<T*>(node);
    }

    // release: 인자로 받은 객체를 풀로 반납 (소멸자 호출은 호출자 책임)
    void release(T* obj) {
        pushFree(reinterpret_cast<Node*>(obj));
    }

    // convenience: new 객체 생성(placement new)
    template<typename... Args>
    T* create(Args&&... args) {
        T* mem = acquire();
        if (!mem) return nullptr;
        return new (mem) T(std::forward<Args>(args)...);
    }

    // convenience: destroy + release
    void destroy(T* obj) {
        if (!obj) return;
        obj->~T();
        release(obj);
    }

private:
    struct Node {
        Node* next;
    };

    void allocateBlock() {
        // 블록 크기만큼 T를 연속 할당
        size_t bytes = sizeof(T) * blockSize_;
        void* block = ::operator new(bytes);
        blocks_.push_back(block);
        // 개별 노드들을 프리리스트에 연결
        uint8_t* p = reinterpret_cast<uint8_t*>(block);
        for (size_t i = 0; i < blockSize_; ++i) {
            Node* node = reinterpret_cast<Node*>(p + i * sizeof(T));
            pushFree(node);
        }
    }

    // lock-free singly linked stack (Treiber stack)
    void pushFree(Node* node) {
        Node* oldHead = freeList_.load(std::memory_order_acquire);
        do {
            node->next = oldHead;
        } while (!freeList_.compare_exchange_weak(oldHead, node,
                  std::memory_order_release, std::memory_order_acquire));
    }

    Node* popFree() {
        Node* head = freeList_.load(std::memory_order_acquire);
        while (head) {
            Node* next = head->next;
            if (freeList_.compare_exchange_weak(head, next,
                    std::memory_order_acq_rel, std::memory_order_acquire)) {
                return head;
            }
        }
        return nullptr;
    }

    size_t blockSize_;
    std::vector<void*> blocks_;
    std::atomic<Node*> freeList_;
};

} // namespace memory

#endif // MEMORY_MEMORYPOOL_H
