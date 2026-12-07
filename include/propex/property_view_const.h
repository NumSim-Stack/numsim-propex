/**
 * @file property_view_const.h
 * @brief Read-only property view for accessing immutable values in the Propex property system.
 *
 * @details
 * `property_view_const<T, Node, Ownership>` is the const-qualified counterpart to
 * `property_view<T, Node, Ownership>`. It provides **read-only** access to a `node<T, Ownership>`
 * instance, ensuring that consumers or dependent systems can observe values but cannot mutate them.
 *
 * ### Design Goals
 * - Maintain *const-correctness* between producers and consumers.
 * - Support all ownership policies (`by_value`, `by_reference`, `by_shared`, `by_atomic`).
 * - Lightweight, non-owning, zero-overhead abstraction.
 *
 * ### Example
 * @code
 * #include "propex/property_view_const.h"
 * #include "propex/propex_node.h"
 * #include "propex/ownership_policies.h"
 *
 * using namespace numsim::propex;
 * using namespace ownership;
 *
 * int main() {
 *     auto sp = std::make_shared<double>(42.0);
 *     node<double, by_shared> node_producer(sp);
 *     node<double, by_shared> node_consumer(sp);
 *
 *     property_view<double, node, by_shared> producer(&node_producer);
 *     property_view_const<double, node, by_shared> consumer(&node_consumer);
 *
 *     producer = 55.0;
 *     std::cout << "Consumer sees: " << consumer.get() << std::endl;
 * }
 * @endcode
 *
 * @note Unlike `property_view`, mutation functions (`set`, assignment operator) are deleted.
 * Attempting to call them will result in a compile-time error.
 *
 * @see property_view, node, ownership::by_value, ownership::by_shared
 */

#ifndef PROPERTY_VIEW_CONST_H
#define PROPERTY_VIEW_CONST_H

#include "ownership_policies.h"

namespace numsim::propex {

/**
 * @class property_view_const
 * @brief Immutable handle to a property node.
 *
 * @tparam T          Value type stored in the node.
 * @tparam Node       Node template class (e.g., `propex::node`).
 * @tparam Ownership  Ownership policy (`ownership::by_value`, `ownership::by_shared`, etc.).
 */
template <class Node>
class property_view_const {
public:    
    using make_storage = typename Node::make_storage;
    using ownership_t = typename Node::ownership_t;
    using value_type = typename Node::value_type;
    static constexpr inline bool returns_reference_v =
        ownership::returns_reference_v<ownership_t>;

    /// Default constructor — creates an unbound, invalid view.
    property_view_const() = default;

    /**
     * @brief Constructs a view bound to a node.
     * @param n Pointer to a valid node instance. The view does not own this pointer.
     */
    explicit property_view_const(const Node* n) noexcept : node_(n) {}

    /// Move constructor.
    property_view_const(property_view_const&&) noexcept = default;

    /// Move assignment.
    property_view_const& operator=(property_view_const&&) noexcept = default;

    /// Copy construction/assignment are disabled to avoid accidental aliasing.
    property_view_const(const property_view_const&) = delete;
    property_view_const& operator=(const property_view_const&) = delete;

    /// @return True if the view points to a valid node.
    [[nodiscard]] constexpr bool valid() const noexcept { return node_ != nullptr; }

    // -------------------------------------------------------------------------
    // READ ACCESS
    // -------------------------------------------------------------------------

    /**
     * @brief Checked read access — throws if unbound.
     * @return `const T&` (for reference policies) or `T` (for atomic policies).
     * @throws std::runtime_error if the view is unbound.
     */
    [[nodiscard]] constexpr inline auto get_checked() const {
        if (!node_) throw std::runtime_error("null property_view_const");
        return node_->get();
    }

    /**
     * @brief Unchecked read access — asserts if unbound (debug builds).
     * @return `const T&` (for reference policies) or `T` (for atomic policies).
     *
     * @warning Behavior is undefined if unbound and assertions are disabled.
     */
    [[nodiscard]] constexpr inline auto get() const noexcept {
        PROPERTYVIEW_ASSERT(node_);
        return node_->get();
    }

    // -------------------------------------------------------------------------
    // MUTATION — Deleted
    // -------------------------------------------------------------------------
    template<typename U>
    void set(U&&) = delete;
    template<typename U>
    property_view_const& operator=(U&&) = delete;

private:
    const Node* node_{nullptr};
};

} // namespace numsim::propex

#endif // PROPERTY_VIEW_CONST_H
