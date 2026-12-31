#include <Mlib/Array/Chunked_Array.hpp>
#include <Mlib/Iterator/Sized_Forward_Range.hpp>
#include <Mlib/List/Thread_Safe_List.hpp>
#include <Mlib/Map/Try_Find.hpp>
#include <Mlib/Math/Math.hpp>
#include <Mlib/Memory/Dangling_Base_Class.hpp>
#include <Mlib/Memory/Dangling_Unique_Ptr.hpp>
#include <Mlib/Memory/Dangling_Value_Unordered_Map.hpp>
#include <Mlib/Memory/Destruction_Functions.hpp>
#include <Mlib/Memory/Destruction_Notifier.hpp>
#include <Mlib/Memory/Object_Pool.hpp>
#include <Mlib/Memory/Resource_Ptr.hpp>
#include <Mlib/Misc/Floating_Point_Exceptions.hpp>
#include <Mlib/Os/Io/Binary_Bitwise_Words_Reader.hpp>
#include <Mlib/Os/Io/Binary_Bitwise_Words_Writer.hpp>
#include <Mlib/Os/Os.hpp>
#include <Mlib/Os/Threads/Dispatcher.hpp>
#include <Mlib/Os/Threads/Recursive_Shared_Mutex.hpp>
#include <Mlib/Regex/Misc.hpp>
#include <Mlib/Regex/Template_Regex.hpp>
#include <Mlib/Scene_Config/Physics_Precision.hpp>
#include <Mlib/Testing/Assert.hpp>
#include <iostream>

using namespace Mlib;

struct A { int a = 3; };

void test_resource_ptr() {
    resource_ptr_target<float> v{new float(5)};
    {
        resource_ptr<float> pv = v.instantiate();
        assert_isequal(*pv, 5.f);
    }
    resource_ptr_target<A> a{new A};
    {
        resource_ptr<A> b = a.instantiate();
        assert_isequal(b->a, 3);
    }
}

void test_substitute() {
    {
        std::string str = "macro_playback create-CAR_NAME SUFFIX:SUFFIX IF_WITH_PHYSICS: IF_RACING:IF_RACING IF_RALLY:IF_RALLY";
        std::string replacements = "CAR_NAME:_XZ SUFFIX:_npc1 IF_WITH_PHYSICS: IF_RACING:# IF_RALLY:";
        assert_true(substitute(str, replacements_to_map(replacements)) == "macro_playback create_XZ SUFFIX:_npc1 IF_WITH_PHYSICS: IF_RACING:# IF_RALLY:");
    }
    {
        std::string str = "IS_SMALL";
        std::string replacements = "IS_SMALL:0";
        assert_true(substitute(str, replacements_to_map(replacements)) == "0");
    }
}

struct IntShutdown {
    int value;
    inline void shutdown() {}
};

DP_IMPLEMENT(IntShutdown);

void test_dangling_unique() {
    std::list<DanglingPtr<IntShutdown>> lst;
    {
        auto a = make_dunique<IntShutdown>(5);
        auto b = a.get(CURRENT_SOURCE_LOCATION);
        lst.push_back(a.get(CURRENT_SOURCE_LOCATION));
        lst.clear();
        assert_true(b->value == 5);
    }
}

struct Ads {
    int i;
    Ads* ptr() { return this; }
    inline void shutdown() {}
};

DP_IMPLEMENT(Ads);

struct D {
    D(DanglingRef<Ads> p) : p{ p } {}
    DanglingRef<Ads> p;
};

void test_dangling_unique2() {
    for (size_t i = 0; i < 1000; ++i) {
        auto n = make_dunique<Ads>(5);
        D n0(DanglingRef<Ads>::from_object(*n->ptr(), CURRENT_SOURCE_LOCATION));
        D n1(DanglingRef<Ads>::from_object(*n->ptr(), CURRENT_SOURCE_LOCATION));
        n.get(CURRENT_SOURCE_LOCATION);
    }
}

void test_log2() {
    linfo() << "0.2 " << floor_log2(0.2) << " - " << ceil_log2(0.2);
    linfo() << "0.4 " << floor_log2(0.4) << " - " << ceil_log2(0.4);
    linfo() << "0.5 " << floor_log2(0.5) << " - " << ceil_log2(0.5);
    linfo() << "0.6 " << floor_log2(0.6) << " - " << ceil_log2(0.6);
    linfo() << "0.8 " << floor_log2(0.8) << " - " << ceil_log2(0.8);
    linfo() << "1.0 " << floor_log2(1.0) << " - " << ceil_log2(1.0);
    linfo() << "1.2 " << floor_log2(1.2) << " - " << ceil_log2(1.2);
    linfo() << "2.0 " << floor_log2(2.0) << " - " << ceil_log2(2.0);
    linfo() << "3.0 " << floor_log2(3.0) << " - " << ceil_log2(3.0);
    linfo() << "20.0 " << floor_log2(20.0) << " - " << ceil_log2(20.0);
}

void test_template_regex() {
    using namespace TemplateRegex;
    auto re_hello = TemplateRegex::str("hello");
    auto re_world = TemplateRegex::str("world");
    SMatch<1> match0;
    SMatch<2> match1;
    assert_true(regex_match("hello world", match0, re_hello));
    assert_true(!regex_match("hello world", match0, re_world));
    {
        auto re_group_hello = group(re_hello);
        assert_true(regex_match("hello world", match1, re_group_hello));
        assert_true(match1[1].matched());
        assert_true(match1[1].str() == "hello");
    }
    {
        auto re_group_world = group(re_world);
        assert_true(!regex_match("hello world", match1, re_group_world));
        assert_true(!match1[1].matched());
        assert_true(match1[1].str() == "");
    }
    {
        auto re_group_world = group(star(re_hello));
        assert_true(regex_match("", match1, re_group_world));
        assert_true(match1[1].matched());
        assert_true(match1[1].str() == "");
    }
    {
        auto re_group_world = group(plus(re_hello));
        assert_true(!regex_match("", match1, re_group_world));
        assert_true(!match1[1].matched());
        assert_true(match1[1].str() == "");
    }
    {
        auto re_group_world = group(plus(re_hello));
        assert_true(regex_match("hello", match1, re_group_world));
        assert_true(match1[1].matched());
        assert_true(match1[1].str() == "hello");
    }
    {
        auto re_group_world = seq(group(plus(re_hello)), space);
        assert_true(regex_match("hello world", match1, re_group_world));
        assert_true(match1[1].matched());
        assert_true(match1[1].str() == "hello");
    }
    {
        auto re_group_world = seq(group(plus(re_hello)), no_space);
        assert_true(!regex_match("hello world", match1, re_group_world));
        assert_true(match1[1].matched());
        assert_true(match1[1].str() == "hello");
    }
    {
        using namespace std::string_view_literals;
        std::vector<std::string> ms;
        find_all_templated("hello world"sv, par(group(plus(re_hello)), group(plus(re_world)), group(space)), [&ms](const TemplateRegex::SMatch<4>& m) {
            ms.push_back(std::string{ m[1].str() });
            ms.push_back(std::string{ m[2].str() });
            ms.push_back(std::string{ m[3].str() });
            });
        assert_isequal<size_t>(ms.size(), 9);
    }
    {
        linfo() << "subst " << substitute_dollar("hello $xyz world $uv", [](std::string_view s) { return "-42-"; });
        linfo() << "subst " << substitute_dollar("../../scripts/include_all.scn.json", [](std::string_view s) { return "-42-"; });
        linfo() << "subst " << substitute_dollar("${selected_vehicle_id_$user_name}", [](std::string_view s) { return "-42-"; });
    }
    // {
    //     auto re_group_world = seq(bdry, str("hello"), bdry);
    //     assert_true(regex_match("hello world", match, re_group_world));
    // }
}

void test_parallel_block() {
    std::atomic_int ctr = 0;
    Dispatcher dispatcher{std::chrono::milliseconds{1000}};
    std::thread t0{[&](){
        for (size_t i = 0; i < 10; ++i) {
            dispatcher.produce();
            ++ctr;
        }
    }};
    std::thread t1{[&](){
        for (size_t i = 0; i < 5; ++i) {
            dispatcher.wait_for_data();
            dispatcher.consume();
            ++ctr;
        }
    }};
    t0.join();
    t1.join();
    assert_true(ctr == 15);
}

void test_destruction_functions() {
    DestructionFunctions df;
    DestructionFunctionsRemovalTokens rt{ df, CURRENT_SOURCE_LOCATION };
    rt.add([]() { linfo() << "f"; }, CURRENT_SOURCE_LOCATION);
    df.clear();
}

struct MyClass: DanglingBaseClass {
    int a = 5;
};

struct MyDerived : public MyClass {};

struct MyContainer {
    DanglingBaseClassRef<Object> o;
};

void test_dangling_base_class() {
    MyDerived a;
    DanglingBaseClassRef<MyDerived> b{ a, CURRENT_SOURCE_LOCATION };
    // a.ref<Object>(CURRENT_SOURCE_LOCATION);
    // new MyContainer{ a.ref<Object>(CURRENT_SOURCE_LOCATION) };
    auto xx = b.ptr();
    linfo() << xx->a;
    DanglingBaseClassRef<MyClass> V{ b };
    linfo() << V->a;
}

void test_object_pool_std() {
    struct A: Object {
        int i = 5;
    };
    ObjectPool p{ InObjectPoolDestructor::CLEAR };
    auto& a = p.create<A>(CURRENT_SOURCE_LOCATION);
    linfo() << a.i;
}

void test_object_pool_unique() {
    struct A: Object {
        int i = 5;
    };
    ObjectPool p{ InObjectPoolDestructor::CLEAR };
    auto& a = p.add(std::make_unique<A>(), CURRENT_SOURCE_LOCATION);
    linfo() << a.i;
}

void test_try_find() {
    std::map<int, std::string> m;
    if (try_find(m, 42) != nullptr) {
        throw std::runtime_error("Expected nullptr");
    }
}

void test_log() {
    linfo() << "a\nbc\nd";
}

void test_atomic_recursive_shared_mutex() {
    SafeAtomicRecursiveSharedMutex m;
    std::scoped_lock lock{ m };
    std::scoped_lock lock2{ m };
}

void test_chunked_array() {
    ChunkedArray<std::list<std::vector<int>>> ar{ 3 };
    for (const auto& e : ar) { linfo() << e; }; linfo() << "-";
    ar.emplace_back(5);
    for (const auto& e : ar) { linfo() << e; }; linfo() << "-";
    ar.emplace_back(6);
    for (const auto& e : ar) { linfo() << e; }; linfo() << "-";
    ar.emplace_back(7);
    for (const auto& e : ar) { linfo() << e; }; linfo() << "-";
    ar.emplace_back(8);
    for (const auto& e : ar) { linfo() << e; }; linfo() << "-";
    ar.emplace_back(9);
    for (const auto& e : ar) { linfo() << e; }; linfo() << "-";
}

void test_thread_safe_list() {
    ThreadSafeList<int> lst(3u, 42);
    lst.emplace_back(5);
    for (const auto& e : lst.scoped()) {
        linfo() << e;
    }
}

void test_bitwise_io() {
    std::stringstream sstr;
    auto reader = BinaryBitwiseWordsReader{sstr, nullptr, IoVerbosity::DATA | IoVerbosity::METADATA};
    auto writer = BinaryBitwiseWordsWriter{sstr, nullptr};
    writer.write_bits(uint32_t(3), 2, "write 3");
    writer.write_bits(uint32_t(0x40FEE123), 31, "write 0x40FEE123");
    writer.write_bool_bit(true, "write \"true\"");
    writer.flush_partial("flush test");
    // reader.seek_relative_positive(10);
    linfo() << "0x" << std::hex << reader.read_bits<uint32_t>(2, "read 3");
    linfo() << "0x" << std::hex << reader.read_bits<uint32_t>(31, "read 0x40FEE123");
    linfo() << "0x" << std::hex << (uint32_t)reader.read_bool_bit("test \"true\"");
}

struct S final: public virtual DanglingBaseClass, public virtual DestructionNotifier {
    explicit S(DanglingValueUnorderedMap<int, S>& m): m{m} {}
    ~S() {
        linfo() << " a " << m.size();
        on_destroy.clear();
        linfo() << " b " << m.size();
    }
    DanglingValueUnorderedMap<int, S>& m;
};

void test_dangling_containers() {
    DanglingValueUnorderedMap<int, S> m;
    linfo() << m.size();
    {
        S s{m};
        m.emplace(4, DanglingBaseClassRef<S>{s, CURRENT_SOURCE_LOCATION}, CURRENT_SOURCE_LOCATION);
        linfo() << m.size();
    }
    linfo() << m.size();
}

void itfunc1(const SizedForwardRange<const int32_t&>& it) {
    for (const auto& v : it.iterable()) {
        linfo() << "v1: " << v;
    }
}

void itfunc2(const SizedForwardRange<int32_t>& it) {
    for (const auto& v : it.iterable()) {
        linfo() << "v2: " << v;
    }
}

void test_as_sized_forward_range() {
    {
        itfunc1(std::list<int32_t>{1, 5, 2, 9});
        itfunc1(std::vector<int32_t>{1, 5, 2, 9});
        std::list<int32_t> a{1, 5, 2, 9};
        itfunc1(a);
    }
    {
        itfunc2(std::list<int32_t>{1, 5, 2, 9});
        itfunc2(std::vector<int32_t>{1, 5, 2, 9});
        std::list<int32_t> a{1, 5, 2, 9};
        itfunc2(a);
    }
}

int main(int argc, const char** argv) {
    enable_floating_point_exceptions();
    append_mount_point({FileStorageLocationType::EXTERNAL, "."});

    try {
        test_as_sized_forward_range();
        test_dangling_containers();
        test_log2();
        test_bitwise_io();
        test_chunked_array();
        test_thread_safe_list();
        test_resource_ptr();
        test_substitute();
        test_dangling_unique();
        test_template_regex();
        test_parallel_block();
        test_destruction_functions();
        test_dangling_base_class();
        test_object_pool_std();
        test_object_pool_unique();
        test_dangling_unique2();
        test_try_find();
        test_log();
        test_atomic_recursive_shared_mutex();
    } catch (const std::exception& e) {
        lerr() << "Test failed: " << e.what();
        return 1;
    }
    return 0;
}
