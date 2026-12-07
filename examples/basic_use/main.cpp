/**
 * @file example_property_registry.cpp
 * @brief End-to-end example: publishing and consuming properties via Propex.
 *
 * @details
 * This example demonstrates how two components (`fooA`, `fooB`) communicate
 * through a central property registry. Each property is stored as a
 * `node<T, ownership::by_value>` and accessed through lightweight handles:
 * - `property_view<node<T>>` for producers (mutable),
 * - `property_view_const<node<T>>` for consumers (read-only).
 *
 * The example shows:
 *   - Adding a property if missing and returning a bound view
 *   - Retrieving an existing property as read-only
 *   - Type safety via runtime checks on the stored node's underlying type
 *   - Iterating the registry to inspect stored keys and their types
 *
 * ### Expected output (illustrative)
 * @code
 * objA produced 10
 * objA consumed 123
 * objB produced 123
 * objB consumed 10
 * key = objA:A; data type = d
 * key = objB:A; data type = d
 * @endcode
 *
 * @note
 *  - This example uses `ownership::by_value` for clarity. You can switch to
 *    `ownership::by_shared` or `ownership::by_reference` with the same pattern.
 *  - Keys are composed with `key_traits<std::string>` (defaults to ':' delimiter),
 *    so `reg.add(..., "obj", "prop")` is stored under `"obj:prop"`.
 *
 * @see numsim::propex::registry
 * @see numsim::propex::node
 * @see numsim::propex::property_view
 * @see numsim::propex::property_view_const
 */

#include <iostream>
#include <memory>
#include <string>
#include <vector>
#include <cassert>

#include <propex/propex.h>

/// @brief Short alias for the library’s abstract base of all nodes.
using node_base = numsim::propex::node_base<>;

/// @brief Concrete node type used in this example: by-value storage.
/** @tparam T value type stored by the node. */
template <typename T>
using node = numsim::propex::node<T, numsim::propex::ownership::by_value>;

/// @brief Key traits used by the registry to merge/split hierarchical keys.
/** @tparam KeyType key container type (e.g., std::string). */
template <typename KeyType>
using key_traits = numsim::propex::key_traits<KeyType>;

/// @brief Property registry mapping keys to `node_base` instances.
/**
 * The registry stores unique_ptr<node_base> under flat string keys.
 * Keys can be constructed from fragments via `key_traits::merge(...)`.
 */
using prop_registry =
    numsim::propex::registry<std::string, node_base, std::unique_ptr,
                             std::unordered_map, key_traits>;

/// @brief Producer-side mutable property handle.
/** @tparam T property’s value type. */
template <typename T>
using property_view = numsim::propex::property_view<node<T>>;

/// @brief Consumer-side read-only property handle.
/** @tparam T property’s value type. */
template <typename T>
using property_view_const = numsim::propex::property_view_const<node<T>>;

/**
 * @class interface_registry
 * @brief Thin adapter that exposes typed add/get helpers atop the `prop_registry`.
 *
 * @details
 * - `add_property<T>(obj, prop, value)`:
 *     - Creates the property if missing and initializes it with @p value.
 *     - If present, asserts the stored type matches `T` and updates its value.
 *     - Returns a mutable `property_view<T>`.
 * - `get_property<T>(obj, prop)`:
 *     - Returns a `property_view_const<T>` to the property if present.
 *     - Otherwise, default-constructs and inserts a `T{}` backing node,
 *       then returns a read-only view to it.
 */
class interface_registry {
public:
  using node_type = typename prop_registry::node_type;

  /// @brief Bind this adapter to a concrete registry instance.
  explicit interface_registry(prop_registry &r) : reg_(r) {}

  /**
   * @brief Add (or update) a property and return a writable view.
   *
   * If the key already exists, its type is asserted to match `T` and
   * the stored value is updated to @p value.
   *
   * @tparam T value type
   * @param obj  object/subsystem id (first key fragment)
   * @param prop property id (second key fragment)
   * @param value initial (or replacement) value
   * @return property_view<T> bound to the stored node
   */
  template <class T>
  property_view<T> add_property(const std::string &obj, const std::string &prop,
                                const T &value = T()) {
      auto *entry{reg_.find(obj, prop)};
      if (entry) {
          assert(entry->underlying_type() == typeid(T) && "Not the same data type");
          property_view<T> pv{static_cast<node<T> *>(entry)};
          pv = value; // update existing value
          return pv;
      }

      auto n = std::make_unique<node<T>>(value);
      auto *ptr = n.get();
      reg_.add(std::move(n), obj, prop);
      return property_view<T>(ptr);
  }

  /**
   * @brief Get a read-only view to an existing property or create it lazily.
   *
   * If missing, the property is created with a default-constructed `T{}`.
   *
   * @tparam T value type
   * @param obj  object/subsystem id (first key fragment)
   * @param prop property id (second key fragment)
   * @return property_view_const<T> bound to the stored node
   */
  template <class T>
  property_view_const<T> get_property(const std::string &obj,
                                      const std::string &prop) {
    const auto *entry{reg_.find(obj, prop)};
    if (entry) {
      assert(entry->underlying_type() == typeid(T) && "Not the same data type");
      return property_view_const<T>(static_cast<const node<T> *>(entry));
    }

    // lazily create and return const view to the just-created node
    return property_view_const<T>(add_property(obj, prop, T()).data());
  }

private:
  prop_registry &reg_;
};

/**
 * @brief Example component A that produces property `objA:A` and consumes `objB:A`.
 */
struct fooA {
  explicit fooA(interface_registry &reg)
      : _reg(reg), produced(reg.add_property<double>(m_name, "A", 10)),
        consumed(reg.get_property<double>("objB", "A")) {}

  /// @brief Print produced and consumed values to `stdout`.
  void print_data(){
      assert(produced.valid());
      assert(consumed.valid());
      std::cout << m_name << " produced " << produced.get() << "\n";
      std::cout << m_name << " consumed " << consumed.get() << "\n";
  }

  const std::string m_name{"objA"};
  property_view<double>        produced; ///< writable handle to `objA:A`
  property_view_const<double>  consumed; ///< read-only handle to `objB:A`
  interface_registry &_reg;
};

/**
 * @brief Example component B that produces property `objB:A` and consumes `objA:A`.
 */
struct fooB {
  explicit fooB(interface_registry &reg)
      : _reg(reg), produced(reg.add_property<double>(m_name, "A", 123)),
        consumed(reg.get_property<double>("objA", "A")) {}

  /// @brief Print produced and consumed values to `stdout`.
  void print_data(){
      assert(produced.valid());
      assert(consumed.valid());
      std::cout << m_name << " produced " << produced.get() << "\n";
      std::cout << m_name << " consumed " << consumed.get() << "\n";
  }

  const std::string m_name{"objB"};
  property_view<double>        produced; ///< writable handle to `objB:A`
  property_view_const<double>  consumed; ///< read-only handle to `objA:A`
  interface_registry &_reg;
};

/**
 * @brief Program entry point: wires components to the registry and prints values.
 */
int main() {
  prop_registry       prop_reg;
  interface_registry  interface_reg(prop_reg);

  fooA A(interface_reg);
  fooB B(interface_reg);

  A.print_data();
  B.print_data();

  // Inspect registry content: print key and RTTI name of stored node’s value type.
  for ([[maybe_unused]] const auto& [key, data] : prop_reg.data()) {
      std::cout << "key = " << key
                << "; data type = " << data->underlying_type().name()
                << std::endl;
  }

  return 0;
}
