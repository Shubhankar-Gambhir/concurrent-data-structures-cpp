// queue.hpp -- concurrent MPMC queue variants.
//
// Each variant must provide:
//   bool push(const T& v);   // enqueue; returns false only when full (bounded variants)
//   bool pop(T& out);        // dequeue into out; returns false when empty
//
// The test (queue/examples/test_queue.cpp) uses these types -- implement them:
//   MutexQueue<T>          -- 1 lock, std::queue (deque, chunk-amortized alloc)
//   MutexLinkedQueue<T>       -- 1 lock, linked list (apples-to-apples control vs TwoLockQueue)
//   MutexLinkedQueuePooled<T> -- 1 lock, linked list + node free-list (isolates malloc tax)
//   TwoLockQueue<T>           -- 2 locks, linked list
//
// Acceptance: `make test-queue` -> ALL PASS, clean under -Wall -Wextra.

#ifndef SYNC_BENCH_QUEUE_HPP
#define SYNC_BENCH_QUEUE_HPP

#include <cstddef>
#include <mutex>
#include <queue>
#include <atomic>

namespace sync_bench {

template <typename T>
class MutexQueue {
    std::mutex _m;
    std::queue<T> _q;
public:
    bool push(const T& v) {
        std::lock_guard l(_m);
        _q.push(v);
        return true; 
    }
    bool pop(T& out)      { 
        std::lock_guard l(_m);
        if(!_q.empty()) {
            out = std::move(_q.front());
            _q.pop();
            return true;
        }
        return false;
    }
};

template <typename T>
struct Node {
    T value{};
    std::atomic<Node*> next{NULL};
    Node() = default;
    explicit Node(const T& v) : value(v) {}
};

template <typename T>
struct NodeNA {
    T value{};
    NodeNA* next = NULL;
    NodeNA() = default;
    explicit NodeNA(const T& v) : value(v) {}
};

// Single mutex + linked list. Same Node/dummy structure as TwoLockQueue; the ONLY
// difference is that one lock guards both ends. Isolates lock-count (vs TwoLockQueue)
// and deque-vs-linked-list (vs MutexQueue). Since one lock orders everything, `next`
// does not need atomic ordering here -- but reuse Node<T> for a like-for-like compare.
template <typename T>
class MutexLinkedQueue {
    std::mutex _m;
    NodeNA<T>* head;
    NodeNA<T>* tail;
public:
    MutexLinkedQueue() {
        head = new NodeNA<T>();
        tail = head;
    }
    
    bool push(const T& v) {        
        NodeNA<T>* n = new NodeNA<T>(v);
        std::lock_guard l(_m); 
        tail->next = n;
        tail = n;
        return true;
    }
    
    bool pop(T& out) { 
        NodeNA<T>* old;
        {
            std::lock_guard l(_m);
            auto n = head->next;
            if (n == NULL) return false; 
            out = std::move(n->value);
            old = head; 
            head = n;
        }
        delete old;
        return true;
    }
    
    ~MutexLinkedQueue() {
        T out;
        while(pop(out));
        delete head;
    }

};

// Single mutex + linked list + node free-list. Same as MutexLinkedQueue, but instead of
// new/delete per item, reuse popped nodes via a free-list stack guarded by the same lock.
// Isolates the per-item malloc cost. NOTE: node acquisition now happens INSIDE the lock
// (you must hold it to touch the free list), so the critical section is a bit longer --
// that trade (extra lock time vs avoided malloc/free) is exactly what the bench measures.
// The destructor must delete BOTH the live list and everything on the free list.
template <typename T>
class MutexLinkedQueuePooled {
    std::mutex _m;
    std::mutex _f;
    NodeNA<T>* head;
    NodeNA<T>* tail;
    NodeNA<T>* freeList;
    
public:
    MutexLinkedQueuePooled() {
        head = new NodeNA<T>();
        tail = head;
        freeList = NULL;
    }
    
    NodeNA<T>* getNode() {
        {
            std::lock_guard l(_f);
            if (freeList) {                
                NodeNA<T>* n = freeList;
                freeList = freeList->next;
                n->next = NULL;
                return n;
            }
        }                                   
        return new NodeNA<T>();             
    }

    
    void freeNode(NodeNA<T>* n) {
        std::lock_guard l(_f);
        n->next = freeList;
        freeList = n;
    }
    
    
    bool push(const T& v) {        
        NodeNA<T>* n = getNode();
        n->value = v;
        std::lock_guard l(_m); 
        tail->next = n;
        tail = n;
        return true;
    }
    
    bool pop(T& out) { 
        NodeNA<T>* old;
        {
            std::lock_guard l(_m);
            auto n = head->next;
            if (n == NULL) return false; 
            out = std::move(n->value);
            old = head; 
            head = n;
        }
        freeNode(old);
        return true;
    }
    
    ~MutexLinkedQueuePooled() {
        {
            std::lock_guard l(_m);
            while(head) {
                auto old = head;
                head = head->next;
                delete old;
            }
        }
        
        {
            std::lock_guard l(_f);
            while(freeList) {
                auto old = freeList;
                freeList = freeList->next;
                delete old;
            }
        }
    }

};

template <typename T>
class TwoLockQueue {
    std::mutex _h;
    std::mutex _t;
    Node<T>* head;
    Node<T>* tail;
    
public:
    TwoLockQueue() { 
        head = new Node<T>();
        tail = head;
    }
    
    bool push(const T& v) { 
        Node<T>* n = new Node<T>(v);
        std::lock_guard l(_t); 
        tail->next.store(n, std::memory_order_release);
        tail = n;
        return true;
    }
    
    bool pop(T& out) { 
        Node<T>* old;
        {
            std::lock_guard l(_h);
            auto n = head->next.load(std::memory_order_acquire);
            if (n == NULL) return false; 
            out = std::move(n->value);
            old = head; 
            head = n;
        }
        delete old;
        return true;
    }
    
    ~TwoLockQueue() { 
        T out;
        while(pop(out));
        delete head;
    }
};

}  // namespace sync_bench

#endif  // SYNC_BENCH_QUEUE_HPP
