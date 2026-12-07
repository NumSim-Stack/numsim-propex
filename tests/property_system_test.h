#ifndef PROPERTY_SYSTEM_TEST_H
#define PROPERTY_SYSTEM_TEST_H

#include <gtest/gtest.h>
#include <thread>
#include <vector>
#include <memory>
#include <atomic>
#include <type_traits>
#include <stdexcept>
#include <string>

#include "propex/ownership_policies.h"
#include "propex/propex_node.h"
#include "propex/property_view.h"
#include "propex/property_view_const.h"

using namespace numsim::propex;
using namespace ownership;

// -----------------------------------------------------------------------------
// BASIC NODE + PROPERTY_VIEW TESTS
// -----------------------------------------------------------------------------

TEST(PropertyView_Basic, ByValue_ReadWriteWorks) {
    node<int, by_value> n(10);
    property_view<node<int, by_value>> v(&n);
    EXPECT_TRUE(v.valid());
    EXPECT_EQ(v.get(), 10);

    v.set(99);
    EXPECT_EQ(v.get(), 99);
    EXPECT_EQ(n.get(), 99);

    // Checked access
    EXPECT_NO_THROW(v.get_checked());
    EXPECT_EQ(v.get_checked(), 99);
}

TEST(PropertyView_Basic, ByReference_ReflectsExternalVariable) {
    int x = 7;
    node<int, by_reference> n(x);
    property_view<node<int, by_reference>> v(&n);

    EXPECT_EQ(v.get(), 7);
    x = 42;
    EXPECT_EQ(v.get(), 42);

    v = 100;
    EXPECT_EQ(x, 100);
}

TEST(PropertyView_Basic, ByShared_PropagatesAcrossNodes) {
    auto sp = std::make_shared<int>(5);
    node<int, by_shared> n1(sp);
    node<int, by_shared> n2(sp);

    property_view<node<int, by_shared>> v1(&n1);
    property_view<node<int, by_shared>> v2(&n2);

    v1 = 22;
    EXPECT_EQ(v2.get(), 22);
    EXPECT_EQ(*sp, 22);
}

TEST(PropertyView_Basic, CheckedAccessThrowsIfUnbound) {
    property_view<node<int, by_value>> v;
    EXPECT_FALSE(v.valid());
    EXPECT_THROW(v.get_checked(), std::runtime_error);
    EXPECT_THROW(v.set_checked(5), std::runtime_error);
}

// -----------------------------------------------------------------------------
// PROPERTY_VIEW_CONST TESTS
// -----------------------------------------------------------------------------

TEST(PropertyViewConst, ByValue_ReadsValueButCannotMutate) {
    node<int, by_value> n(50);
    property_view_const<node<int, by_value>> v(&n);
    EXPECT_TRUE(v.valid());
    EXPECT_EQ(v.get(), 50);

    // Mutation operations must not compile:
    // v = 10;          // ❌
    // v.set(20);       // ❌
    SUCCEED();
}

TEST(PropertyViewConst, ByReference_ReflectsExternalChanges_) {
    int val = 123;
    node<int, by_reference> n(val);
    property_view_const<node<int, by_reference>> v(&n);

    EXPECT_EQ(v.get(), 123);
    val = 777;
    EXPECT_EQ(v.get(), 777);
}

TEST(PropertyViewConst, ByShared_SeesSharedUpdates_) {
    auto sp = std::make_shared<int>(5);
    node<int, by_shared> n1(sp);
    node<int, by_shared> n2(sp);

    property_view<node<int, by_shared>> producer(&n1);
    property_view_const<node<int, by_shared>> consumer(&n2);

    producer = 999;
    EXPECT_EQ(consumer.get(), 999);
}

// -----------------------------------------------------------------------------
// COMPLEX TYPES TESTS
// -----------------------------------------------------------------------------

TEST(PropertyView_Complex, VectorBySharedModificationVisibleToAll) {
    auto sp = std::make_shared<std::vector<int>>(std::initializer_list<int>{1,2,3});
    node<std::vector<int>, by_shared> n1(sp);
    node<std::vector<int>, by_shared> n2(sp);

    property_view<node<std::vector<int>, by_shared>> producer(&n1);
    property_view_const<node<std::vector<int>, by_shared>> consumer(&n2);

    producer.get().push_back(4);
    producer.get().push_back(5);

    EXPECT_EQ(consumer.get().size(), 5u);
    EXPECT_EQ(consumer.get().back(), 5);
}

TEST(PropertyView_Complex, MapByValueIndependent) {
    node<std::map<std::string,int>, by_value> n1({{"a",1},{"b",2}});
    node<std::map<std::string,int>, by_value> n2({{"x",9}});

    property_view<node<std::map<std::string,int>, by_value>> v1(&n1);
    property_view<node<std::map<std::string,int>, by_value>> v2(&n2);

    v1.get()["c"] = 3;
    EXPECT_EQ(v1.get().size(), 3u);
    EXPECT_EQ(v2.get().size(), 1u);
}

// -----------------------------------------------------------------------------
// CONST-CORRECTNESS INTEGRATION TESTS
// -----------------------------------------------------------------------------

TEST(PropertyView_Integration, ProducerConsumerSharedFlow) {
    auto sp = std::make_shared<double>(3.14);
    node<double, by_shared> n_prod(sp);
    node<double, by_shared> n_cons(sp);

    property_view<node<double, by_shared>> producer(&n_prod);
    property_view_const<node<double, by_shared>> consumer(&n_cons);

    EXPECT_DOUBLE_EQ(consumer.get(), 3.14);
    producer = 2.718;
    EXPECT_DOUBLE_EQ(consumer.get(), 2.718);
}

TEST(PropertyView_Integration, ReferenceProducerConsumerFlow) {
    double ext_value = 9.81;
    node<double, by_reference> n_ref(ext_value);

    property_view<node<double, by_reference>> producer(&n_ref);
    property_view_const<node<double, by_reference>> consumer(&n_ref);

    producer = 8.88;
    EXPECT_DOUBLE_EQ(consumer.get(), 8.88);
    EXPECT_DOUBLE_EQ(ext_value, 8.88);
}

// -----------------------------------------------------------------------------
// STATIC TYPE CHECKS
// -----------------------------------------------------------------------------

TEST(PropertyView_Static, TypeTraitsAndReturnsReferenceFlags) {
    using node_type = node<int, by_value>;
    using view_type = property_view<node_type>;
    static_assert(std::is_same_v<view_type::value_type, int>);
    static_assert(view_type::returns_reference_v);
}

TEST(PropertyViewConst_Static, ImmutablePropertiesHold) {
    using node_type = node<std::vector<int>, by_shared>;
    using const_view = property_view_const<node_type>;
    static_assert(std::is_same_v<typename const_view::value_type, std::vector<int>>);
    static_assert(const_view::returns_reference_v);
}

// -----------------------------------------------------------------------------
// SANITY — MOVE, REBIND, VALIDITY
// -----------------------------------------------------------------------------

TEST(PropertyView_Sanity, MoveSemanticsPreserveBinding) {
    node<int, by_value> n(1);
    property_view<node<int, by_value>> v1(&n);
    property_view<node<int, by_value>> v2(std::move(v1));

    EXPECT_TRUE(v2.valid());
    EXPECT_FALSE(v1.valid());
    v2.set(77);
    EXPECT_EQ(n.get(), 77);
}

TEST(PropertyView_Sanity, DefaultAndCheckedBehavior) {
    property_view<node<int, by_value>> v;
    EXPECT_FALSE(v.valid());
    EXPECT_THROW(v.get_checked(), std::runtime_error);
}

// -----------------------------------------------------------------------------
// PROPERTY_VIEW_CONST EXCEPTION TESTS
// -----------------------------------------------------------------------------

TEST(PropertyViewConst, CheckedThrowsIfUnbound) {
    property_view_const<node<int, by_value>> v;
    EXPECT_THROW(v.get_checked(), std::runtime_error);
}

// -----------------------------------------------------------------------------
// STRESS — MIXED TYPE SCENARIOS
// -----------------------------------------------------------------------------

TEST(PropertyView_Mixed, SharedAndReferenceStayIndependent) {
    auto sp = std::make_shared<int>(42);
    int ext = 99;

    node<int, by_shared> ns(sp);
    node<int, by_reference> nr(ext);

    property_view<node<int, by_shared>> vs(&ns);
    property_view<node<int, by_reference>> vr(&nr);

    vs = 123;
    vr = 456;

    EXPECT_EQ(vs.get(), 123);
    EXPECT_EQ(vr.get(), 456);
    EXPECT_EQ(*sp, 123);
    EXPECT_EQ(ext, 456);
}

#endif // PROPERTY_SYSTEM_TEST_H
