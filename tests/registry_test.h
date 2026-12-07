#ifndef REGISTRY_TEST_H
#define REGISTRY_TEST_H

#include <gtest/gtest.h>
#include "propex/propex_registry.h"
#include "propex/propex_node.h"
#include "propex/ownership_policies.h"
#include "propex/property_view.h"
#include "propex/property_view_const.h"

#include <string>
#include <map>
#include <unordered_map>
#include <memory>
#include <stdexcept>
#include <typeinfo>

using namespace numsim::propex;

// -----------------------------------------------------------------------------
// Simple mock node for core tests
// -----------------------------------------------------------------------------
struct TestNode : public node_base<void> {
    explicit TestNode(int v = 0) : value(v) {}
    int value{};
    const std::type_info& underlying_type() const noexcept override { return typeid(int); }
};

// -----------------------------------------------------------------------------
// Test node type for property-view tests (by_value ownership)
// -----------------------------------------------------------------------------
using IntNode = node<int, ownership::by_value>;
using DoubleNode = node<double, ownership::by_value>;
using StringNode = node<std::string, ownership::by_value>;

// -----------------------------------------------------------------------------
// Custom key traits — use semicolon instead of colon
// -----------------------------------------------------------------------------
template <typename KeyType>
struct semicolon_traits final : public key_traits<KeyType, ';'> {
    using key_traits<KeyType, ';'>::merge;
    using key_traits<KeyType, ';'>::split;
};

// -----------------------------------------------------------------------------
// Type combinations for testing
// -----------------------------------------------------------------------------
template <
    template<class...> class Ptr,
    template<class...> class Map,
    template<class> class Traits
    >
struct RegistryCombo {
    using Reg = registry<std::string, TestNode, Ptr, Map, Traits>;
};

using Combos = ::testing::Types<
    RegistryCombo<std::unique_ptr, std::unordered_map, key_traits>,
    RegistryCombo<std::shared_ptr, std::unordered_map, key_traits>,
    RegistryCombo<std::unique_ptr, std::map, key_traits>,
    RegistryCombo<std::shared_ptr, std::map, key_traits>,
    RegistryCombo<std::unique_ptr, std::unordered_map, semicolon_traits>,
    RegistryCombo<std::shared_ptr, std::unordered_map, semicolon_traits>
    >;

// -----------------------------------------------------------------------------
// Fixture (typed test)
// -----------------------------------------------------------------------------
template <typename Combo>
class RegistryTypedTest : public ::testing::Test {
protected:
    using Reg = typename Combo::Reg;
    Reg reg;
};

TYPED_TEST_SUITE(RegistryTypedTest, Combos);

// -----------------------------------------------------------------------------
// Basic insertion, lookup, removal
// -----------------------------------------------------------------------------
TYPED_TEST(RegistryTypedTest, AddAndFindSingleKey) {
    this->reg.add(typename TypeParam::Reg::node_pointer(new TestNode(42)), "key");
    auto* n = this->reg.find("key");
    ASSERT_NE(n, nullptr);
    EXPECT_EQ(n->value, 42);
}

TYPED_TEST(RegistryTypedTest, AddAndFindMergedKey) {
    this->reg.add(typename TypeParam::Reg::node_pointer(new TestNode(10)), "obj", "prop");
    auto colon = this->reg.find("obj:prop");
    auto semi  = this->reg.find("obj;prop");
    ASSERT_TRUE(colon || semi);
    EXPECT_EQ((colon ? colon->value : semi->value), 10);
}

TYPED_TEST(RegistryTypedTest, Contains) {
    [[maybe_unused]] auto temp{this->reg.add(typename TypeParam::Reg::node_pointer(new TestNode(3)), "a", "b")};
    EXPECT_TRUE(this->reg.contains("a:b") || this->reg.contains("a;b"));
    EXPECT_FALSE(this->reg.contains("unknown:key"));
}

TYPED_TEST(RegistryTypedTest, ContainsVariadic) {
    [[maybe_unused]] auto temp{this->reg.add(typename TypeParam::Reg::node_pointer(new TestNode(5)), "x", "y")};
    EXPECT_TRUE(this->reg.contains("x", "y"));
    EXPECT_FALSE(this->reg.contains("x", "z"));
}

// -----------------------------------------------------------------------------
// Checked access
// -----------------------------------------------------------------------------
TYPED_TEST(RegistryTypedTest, AtReturnsRefAndIsMutable) {
    [[maybe_unused]] auto temp{this->reg.add(typename TypeParam::Reg::node_pointer(new TestNode(5)), "entry")};
    auto& node = this->reg.at("entry");
    EXPECT_EQ(node.value, 5);
    node.value = 8;
    EXPECT_EQ(this->reg.at("entry").value, 8);
}

TYPED_TEST(RegistryTypedTest, AtThrowsIfMissing) {
    EXPECT_THROW(this->reg.at("nope"), std::out_of_range);
}

// -----------------------------------------------------------------------------
// Erase, clear
// -----------------------------------------------------------------------------
TYPED_TEST(RegistryTypedTest, EraseExisting) {
    [[maybe_unused]] auto temp{this->reg.add(typename TypeParam::Reg::node_pointer(new TestNode(22)), "temp")};
    EXPECT_TRUE(this->reg.erase("temp"));
    EXPECT_FALSE(this->reg.contains("temp"));
}

TYPED_TEST(RegistryTypedTest, EraseByFragments) {
    [[maybe_unused]] auto temp{this->reg.add(typename TypeParam::Reg::node_pointer(new TestNode(55)), "obj", "key")};
    EXPECT_TRUE(this->reg.erase("obj", "key"));
}

TYPED_TEST(RegistryTypedTest, EraseNonExisting) {
    EXPECT_FALSE(this->reg.erase("missing"));
}

TYPED_TEST(RegistryTypedTest, ClearRegistry) {
    [[maybe_unused]] auto temp1{this->reg.add(typename TypeParam::Reg::node_pointer(new TestNode(1)), "a")};
    [[maybe_unused]] auto temp2{this->reg.add(typename TypeParam::Reg::node_pointer(new TestNode(2)), "b")};
    this->reg.clear();
    EXPECT_TRUE(this->reg.data().empty());
}

// -----------------------------------------------------------------------------
// Move semantics
// -----------------------------------------------------------------------------
TYPED_TEST(RegistryTypedTest, MoveConstructorTransfersData) {
    [[maybe_unused]] auto temp{this->reg.add(typename TypeParam::Reg::node_pointer(new TestNode(9)), "key")};
    using Reg = typename TypeParam::Reg;
    Reg reg2(std::move(this->reg));
    auto* n = reg2.find("key");
    ASSERT_NE(n, nullptr);
    EXPECT_EQ(n->value, 9);
}

TYPED_TEST(RegistryTypedTest, MoveAssignmentTransfersData) {
    [[maybe_unused]] auto temp{this->reg.add(typename TypeParam::Reg::node_pointer(new TestNode(11)), "key2")};
    using Reg = typename TypeParam::Reg;
    Reg reg2;
    reg2 = std::move(this->reg);
    auto* n = reg2.find("key2");
    ASSERT_NE(n, nullptr);
    EXPECT_EQ(n->value, 11);
}

// -----------------------------------------------------------------------------
// Key composition and overwriting
// -----------------------------------------------------------------------------
TYPED_TEST(RegistryTypedTest, AddWithMultipleArgsMergesCorrectly) {
    [[maybe_unused]] auto temp{this->reg.add(typename TypeParam::Reg::node_pointer(new TestNode(5)), "a", "b", "c")};
    bool found = (this->reg.find("a:b:c") != nullptr) || (this->reg.find("a;b;c") != nullptr);
    EXPECT_TRUE(found);
}

TYPED_TEST(RegistryTypedTest, AddOverwritesKey) {
    [[maybe_unused]] auto temp1{this->reg.add(typename TypeParam::Reg::node_pointer(new TestNode(1)), "dup")};
    [[maybe_unused]] auto temp2{this->reg.add(typename TypeParam::Reg::node_pointer(new TestNode(2)), "dup")};
    EXPECT_EQ(this->reg.find("dup")->value, 2);
}

// -----------------------------------------------------------------------------
// Edge cases
// -----------------------------------------------------------------------------
TYPED_TEST(RegistryTypedTest, AddEmptyKey) {
    EXPECT_NO_THROW(this->reg.add(typename TypeParam::Reg::node_pointer(new TestNode(99)), ""));
    EXPECT_NE(this->reg.find(""), nullptr);
}

TYPED_TEST(RegistryTypedTest, FindReturnsNullptrForMissing) {
    EXPECT_EQ(this->reg.find("notfound"), nullptr);
}

TYPED_TEST(RegistryTypedTest, ContainsEmptyRegistryIsFalse) {
    EXPECT_FALSE(this->reg.contains("whatever"));
}

// -----------------------------------------------------------------------------
// Property API Tests
// -----------------------------------------------------------------------------
TEST(RegistryPropertyTest, AddDataAndGetDataWork) {
    registry<std::string, node_base<void>> reg{};
    using Node = node<int, ownership::by_value>;

    auto w = reg.add_data<Node>(123, "obj", "prop");
    EXPECT_EQ(w.get(), 123);

    auto r = reg.get_data<Node>("obj", "prop");
    EXPECT_EQ(r.get(), 123);
}

TEST(RegistryPropertyTest, AddDataUpdatesExistingValue) {
    registry<std::string, node_base<void>> reg{};
    using Node = node<int, ownership::by_value>;

    auto w1 = reg.add_data<Node>(1, "obj", "x");
    auto w2 = reg.add_data<Node>(2, "obj", "x");
    EXPECT_EQ(w2.get(), 2);
}

TEST(RegistryPropertyTest, GetDataCreatesDefaultIfMissing) {
    registry<std::string, node_base<void>> reg{};
    using Node = node<double, ownership::by_value>;

    auto r = reg.get_data<Node>("car", "speed");
    EXPECT_DOUBLE_EQ(r.get(), 0.0);
}

TEST(RegistryPropertyTest, EmplacePropertyConstructsNode) {
    registry<std::string, node_base<void>> reg{};
    using Node = node<std::string, ownership::by_value>;

    auto w = reg.emplace_property<Node>(std::make_tuple(std::string{"abc"}), "obj", "name");
    EXPECT_EQ(w.get(), "abc");
}

TEST(RegistryPropertyTest, AddTypedAndGetTypedWork) {
    registry<std::string, node_base<void>> reg{};

    auto w = reg.add_typed<int>(100, "obj", "prop");
    EXPECT_EQ(w.get(), 100);

    auto r = reg.get_typed<int>("obj", "prop");
    EXPECT_EQ(r.get(), 100);
}

TEST(RegistryPropertyTest, TypeMismatchThrows) {
    registry<std::string, node_base<void>> reg{};
    using NodeInt = node<int, ownership::by_value>;
    using NodeDouble = node<double, ownership::by_value>;

    [[maybe_unused]] auto temp{reg.add_data<NodeInt>(42, "obj", "val")};
    EXPECT_THROW(reg.get_data<NodeDouble>("obj", "val"), std::bad_cast);
}

// -----------------------------------------------------------------------------
// UB Guard Tests — ensure stable key arguments
// -----------------------------------------------------------------------------
TEST(RegistryPropertyTest, AddDataDoesNotInvalidateRvalueArgs) {
    registry<std::string, node_base<void>> reg{};
    using Node = node<int, ownership::by_value>;

    // Use temporary strings
    std::string prefix = "prefix";
    std::string suffix = "suffix";

    auto view = reg.add_data<Node>(5, prefix + "_tmp", suffix + "_prop");
    EXPECT_EQ(view.get(), 5);
    // Ensure no move-from UB: prefix/suffix still usable
    EXPECT_FALSE(prefix.empty());
    EXPECT_FALSE(suffix.empty());
}

#endif // REGISTRY_TEST_H
