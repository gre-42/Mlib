#pragma once
#include <Mlib/Memory/Dangling_Base_Class.hpp>
#include <Mlib/Misc/Source_Location.hpp>
#include <Mlib/Os/Threads/Recursive_Shared_Mutex.hpp>
#include <list>
#include <map>
#include <memory>
#include <mutex>

namespace Mlib {

class IAdvanceTime;
template <class T>
class DestructionFunctionsTokensRef;
struct StaticWorld;

class AdvanceTimes: public virtual DanglingBaseClass {
public:
    AdvanceTimes();
    ~AdvanceTimes();
    void add_advance_time(const DanglingBaseClassRef<IAdvanceTime>& advance_time, SourceLocation loc);
    void delete_advance_time(const IAdvanceTime& advance_time, SourceLocation loc);
    void advance_time(float dt, const StaticWorld& world);
    bool empty() const;
private:
    bool advancing_time_;
    std::list<std::pair<std::unique_ptr<DestructionFunctionsTokensRef<IAdvanceTime>>, SourceLocation>> advance_times_;
    mutable SafeAtomicRecursiveSharedMutex mutex_;
};

}
