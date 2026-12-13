#pragma once

namespace Mlib {

template <class TIterator, class TLockGuard>
class GuardedIterable {
    GuardedIterable(const GuardedIterable&) = delete;
    GuardedIterable& operator = (const GuardedIterable&) = delete;
public:
    template <class TMutex, class TContainer>
    GuardedIterable(TMutex& mutex, TContainer& container)
        : lock_{ mutex }                // 1. Obtain lock
        , begin_{ container.begin() }   // 2. Get iterators
        , end_{ container.end() }
    {}
    TIterator begin() {
        return begin_;
    }
    TIterator end() {
        return end_;
    }
private:
    TLockGuard lock_;
    TIterator begin_;
    TIterator end_;
};

}
