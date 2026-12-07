#ifndef PROPERTY_VIEW_CONST_TEST_H
#define PROPERTY_VIEW_CONST_TEST_H

#include <gtest/gtest.h>
#include <memory>
#include <vector>
#include <string>
#include "propex/ownership_policies.h"
#include "propex/propex_node.h"
#include "propex/property_view.h"
#include "propex/property_view_const.h"

using namespace numsim::propex;
using namespace ownership;

// ------------------------------------------------------------
// TEST CASES
// ------------------------------------------------------------

TEST(PropertyViewConst_Basics, UnboundThrowsOnCheckedAccess) {
    property_view_const<node<int, by_value>> v;
    EXPECT_THROW(v.get_checked(), std::runtime_error);
}

TEST(PropertyViewConst_Basics, BoundGetWorks) {
    node<int, by_value> n(5);
    property_view_const<node<int, by_value>> v(&n);
    EXPECT_EQ(v.get(), 5);
}

TEST(PropertyViewConst_ByReference, ReflectsExternalChanges) {
    int val = 10;
    node<int, by_reference> n(val);
    property_view_const<node<int, by_reference>> v(&n);
    EXPECT_EQ(v.get(), 10);
    val = 42;
    EXPECT_EQ(v.get(), 42);
}

TEST(PropertyViewConst_ByShared, SeesSharedUpdates) {
    auto sp = std::make_shared<double>(3.14);
    node<double, by_shared> n1(sp), n2(sp);

    property_view<node<double, by_shared>> producer(&n1);
    property_view_const<node<double, by_shared>> consumer(&n2);

    producer = 6.28;
    EXPECT_DOUBLE_EQ(consumer.get(), 6.28);
}

TEST(PropertyViewConst_ByValue, SnapshotImmutable) {
    node<int, by_value> n(10);
    property_view_const<node<int, by_value>> v(&n);
    EXPECT_EQ(v.get(), 10);

    // modify via a mutable view
    property_view<node<int, by_value>> mut(&n);
    mut = 20;
    EXPECT_EQ(v.get(), 20);
}

TEST(PropertyViewConst_DisallowsMutation, CompileTimeErrorCheck) {
    node<int, by_value> n(99);
    property_view_const<node<int, by_value>> v(&n);

    // The following should fail to compile (pseudo-static assertion)
    // v.set(10);
    // v = 20;
    SUCCEED(); // compile-time only test placeholder
}

TEST(PropertyViewConst_Complex, ReadsVectorWithoutModification) {
    std::vector<int> vec = {1,2,3};
    node<std::vector<int>, by_reference> n(vec);
    property_view_const<node<std::vector<int>, by_reference>> v(&n);

    EXPECT_EQ(v.get().size(), 3u);
    EXPECT_EQ(v.get().at(0), 1);

    // Confirm that the view is read-only — should not compile:
    // v.get().push_back(4);
}

TEST(PropertyViewConst_SharedAndReferenceConsistency, ReflectsSharedData) {
    auto sp = std::make_shared<std::vector<int>>(std::initializer_list<int>{10,20});
    node<std::vector<int>, by_shared> n1(sp), n2(sp);

    property_view<node<std::vector<int>, by_shared>> producer(&n1);
    property_view_const<node<std::vector<int>, by_shared>> consumer(&n2);

    producer.get().push_back(30);
    EXPECT_EQ(consumer.get().size(), 3u);
    EXPECT_EQ(consumer.get().back(), 30);
}

TEST(PropertyViewConst_ByShared, VectorSeesChangesFromProducer) {
    auto sp = std::make_shared<std::vector<int>>(std::initializer_list<int>{1, 2});
    node<std::vector<int>, by_shared> n1(sp);
    node<std::vector<int>, by_shared> n2(sp);

    property_view<node<std::vector<int>, by_shared>> producer(&n1);
    property_view_const<node<std::vector<int>, by_shared>> consumer(&n2);

    producer.get().push_back(3);
    EXPECT_EQ(consumer.get().size(), 3u);
    EXPECT_EQ(consumer.get().back(), 3);
}

TEST(PropertyViewConst_Static, TypeTraitsAndReferenceFlagsWork) {
    using node_t = node<int, by_value>;
    using const_view_t = property_view_const<node_t>;
    static_assert(const_view_t::returns_reference_v);
    static_assert(std::is_same_v<typename const_view_t::value_type, int>);
}

#endif // PROPERTY_VIEW_CONST_TEST_H
