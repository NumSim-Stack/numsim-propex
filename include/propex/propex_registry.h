/**
 * @file registry.hpp
 * @brief Type-safe property registry mapping keys to `node` instances.
 *
 * @details
 * `numsim::propex::registry` is a generic, flat key–value container that stores
 * polymorphic property nodes (`node_base`-derived). It provides both:
 *  - Low-level map-like access (`find()`, `at()`, `erase()`)
 *  - High-level, type-safe APIs (`add_property`, `get_property`)
 *
 * Keys can be composed from fragments (e.g., `"object", "property"`)
 * using `KeyTraits::merge(...)`.
 *
 * @note
 * This registry is **not thread-safe**.
 * Concurrent modification or lookup requires external synchronization.
 *
 * ### Example
 * @code
 * using namespace numsim::propex;
 *
 * registry<std::string, node_base> reg{};
 *
 * auto speed_w = reg.add_typed<double>("carA", "speed", 123.4); // producer
 * auto speed_r = reg.get_typed<double>("carA", "speed");        // consumer
 *
 * std::cout << speed_r.get() << std::endl; // prints 123.4
 * @endcode
 */

#ifndef PROPEX_REGISTRY_H
#define PROPEX_REGISTRY_H

#include "key_traits.h"
#include "property_view.h"
#include "property_view_const.h"
#include "propex_node.h"
#include <cassert>
#include <memory>
#include <stdexcept>
#include <string>
#include <typeinfo>
#include <unordered_map>
#include <utility>

namespace numsim::propex {

/**
 * @concept PropexNode
 * @brief Ensures a type satisfies the minimal node interface for use in the
 * registry.
 */
template <class Node>
concept PropexNode =
    std::derived_from<Node, node_base<void>> &&
    requires(const Node &n, Node &m, typename Node::value_type v) {
      { n.underlying_type() } -> std::same_as<const std::type_info &>;
      m.set(v);
    };

template <typename NodePtr> struct make_node;

template <typename NodeBase> struct make_node<std::unique_ptr<NodeBase>> {
  template <typename NodeType, typename... Args>
  static constexpr inline auto make(Args &&...args) {
    return std::make_unique<NodeType>(std::forward<Args>(args)...);
  }
};

template <typename NodeBase> struct make_node<std::shared_ptr<NodeBase>> {
  template <typename NodeType, typename... Args>
  static constexpr inline auto make(Args &&...args) {
    return std::make_shared<NodeType>(std::forward<Args>(args)...);
  }
};

/**
 * @class registry
 * @brief Type-safe container mapping string-like keys to `node` instances.
 *
 * @tparam Key        Key type (e.g., `std::string`)
 * @tparam NodeType   Base node type (`node_base`)
 * @tparam NodePtr    Smart pointer template (default: `std::unique_ptr`)
 * @tparam Map        Map container template (default: `std::unordered_map`)
 * @tparam KeyTraits  Traits providing `merge()` for key fragments
 *
 * @note
 * - The registry is *not thread-safe*.
 * - Type mismatches throw `std::bad_cast`.
 */
template <class Key, class NodeType,
          template <class...> class NodePtr = std::unique_ptr,
          template <class...> class Map = std::unordered_map,
          template <class> class KeyTraits = key_traits>
class registry {
public:
  using key_type = Key;
  using node_type = NodeType;
  using node_pointer = NodePtr<NodeType>;
  using map_type = Map<key_type, node_pointer>;
  using key_traits = KeyTraits<Key>;

  /// Default constructor.
  constexpr registry() noexcept = default;

  registry(const registry &) = delete;
  registry &operator=(const registry &) = delete;
  registry(registry &&) noexcept = default;
  registry &operator=(registry &&) noexcept = default;

  // -------------------------------------------------------------------------
  // Core Map-Like Interface
  // -------------------------------------------------------------------------

  /**
   * @brief Inserts or replaces a node under a composed key.
   *
   * @tparam Args Key fragments (≥1)
   * @param node  Smart pointer owning the node (moved into map)
   * @param args  Key fragments merged by `KeyTraits::merge()`
   * @return Raw pointer to the stored node
   */
  template <typename... Args>
  [[nodiscard]] constexpr inline NodeType *add(node_pointer &&node,
                                               Args &&...args) {
    static_assert(sizeof...(Args) >= 1,
                  "registry::add(): need at least one key fragment");
    const auto key{make_key(std::forward<Args>(args)...)};
    NodeType *ptr{node.get()};
    data_[key] = std::move(node);
    return ptr;
  }

  /// @brief Unchecked lookup by key.
  [[nodiscard]] constexpr inline NodeType *
  find(const key_type &key) const noexcept {
    const auto it{data_.find(key)};
    return (it != data_.end()) ? it->second.get() : nullptr;
  }

  /// @brief Unchecked lookup by key fragments.
  template <typename... Args>
  [[nodiscard]] constexpr inline NodeType *find(Args &&...args) const noexcept {
    const auto key{make_key(std::forward<Args>(args)...)};
    const auto it{data_.find(key)};
    return (it != data_.end()) ? it->second.get() : nullptr;
  }

  /// @brief Checked access by key (throws if missing).
  [[nodiscard]] constexpr inline NodeType &at(const key_type &key) const {
    const auto it{data_.find(key)};
    if (it == data_.end()) {
      throw std::out_of_range{"registry::at(): key not found -> " + key};
    }
    return *it->second;
  }

  /// @brief Checked access by key fragments (throws if missing).
  template <typename... Args>
  [[nodiscard]] constexpr inline NodeType &at(Args &&...args) const {
    const auto key{make_key(std::forward<Args>(args)...)};
    return at(key);
  }

  /// @brief Erase by key.
  [[nodiscard]] constexpr inline bool erase(const key_type &key) noexcept {
    return data_.erase(key) > 0U;
  }

  /// @brief Erase by key fragments.
  template <typename... Args>
  [[nodiscard]] constexpr inline bool erase(Args &&...args) noexcept {
    const auto key{make_key(std::forward<Args>(args)...)};
    return data_.erase(key) > 0U;
  }

  /// @brief Checks if a key exists.
  [[nodiscard]] constexpr inline bool
  contains(const key_type &key) const noexcept {
    return data_.find(key) != data_.end();
  }

  /// @brief Checks if a key by fragments exists.
  template <typename... Args>
  [[nodiscard]] constexpr inline bool contains(Args &&...args) const noexcept {
    const auto key{make_key(std::forward<Args>(args)...)};
    return data_.find(key) != data_.end();
  }

  /// @brief Remove all entries.
  constexpr inline void clear() noexcept { data_.clear(); }

  /// @brief Access the underlying map (const).
  [[nodiscard]] constexpr inline const map_type &data() const noexcept {
    return data_;
  }

  /// @brief Access the underlying map (mutable).
  [[nodiscard]] constexpr inline map_type &data() noexcept { return data_; }

  // -------------------------------------------------------------------------
  // Typed Property Interface
  // -------------------------------------------------------------------------

  /**
   * @brief Add or update a typed property node.
   *
   * If the key exists, the node’s type is checked and updated.
   * If not, a new node is created.
   *
   * @tparam Node  Concrete node type (e.g. `node<T, Ownership>`)
   * @tparam T     Deduced value type
   * @tparam Args  Key fragments (e.g., object, property)
   * @param value  Initial or replacement value
   * @return Writable `property_view<Node>` bound to the node
   * @throws std::bad_cast on type mismatch
   */
  template <PropexNode Node, typename T = typename Node::value_type,
            typename... Args>
  [[nodiscard]] property_view<Node> add_data(const T &value = T{},
                                             Args &&...args) {
    const auto key{make_key(std::forward<Args>(args)...)};
    if (auto *entry{find(key)}; entry != nullptr) {
      check_type(entry->underlying_type(), typeid(T));
      property_view<Node> v{static_cast<Node *>(entry)};
      v = value;
      return v;
    }
    return property_view<Node>{static_cast<Node *>(
        add(make_node<node_pointer>::template make<Node>(value), key))};
  }

  /**
   * @brief Emplace a node with custom constructor arguments.
   *
   * Allows construction for non-value policies (e.g., shared/reference).
   *
   * @tparam Node  Concrete node type (e.g., `node<T, Ownership>`)
   * @tparam CtorArgs Constructor arguments for the node
   * @tparam Args  Key fragments
   * @param ctor_args Tuple of constructor arguments
   * @param args Key fragments
   * @return Writable `property_view<Node>` bound to the node
   * @throws std::bad_cast on type mismatch
   */
  template <PropexNode Node, class... CtorArgs, typename... Args>
  [[nodiscard]] property_view<Node>
  emplace_property(std::tuple<CtorArgs...> ctor_args, Args &&...args) {
    const auto key{make_key(std::forward<Args>(args)...)};
    if (auto *entry{find(key)}; entry != nullptr) {
      check_type(entry->underlying_type(), typeid(typename Node::value_type));
      return property_view<Node>{static_cast<Node *>(entry)};
    }

    return property_view<Node>{static_cast<Node *>(
        add(std::apply(
                [](auto &&...c) {
                  return make_node<node_pointer>::template make<Node>(
                      std::forward<decltype(c)>(c)...);
                },
                std::move(ctor_args)),
            key))};
  }

  /**
   * @brief Retrieve a read-only property view; lazily creates a default if
   * missing.
   *
   * @tparam Node  Concrete node type
   * @tparam T     Deduced value type
   * @tparam Args  Key fragments
   * @return Read-only `property_view_const<Node>` bound to the node
   * @throws std::bad_cast on type mismatch
   */
  template <PropexNode Node, typename T = typename Node::value_type,
            typename... Args>
  [[nodiscard]] property_view_const<Node> get_data(Args &&...args) {
    const auto key{make_key(std::forward<Args>(args)...)};
    if (const auto *entry{find(key)}; entry != nullptr) {
      check_type(entry->underlying_type(), typeid(T));
      return property_view_const<Node>{static_cast<const Node *>(entry)};
    }

    return property_view_const<Node>{static_cast<Node *>(
        add(make_node<node_pointer>::template make<Node>(T{}), key))};
  }

  // -------------------------------------------------------------------------
  // Sugar: deduce Node type from T + Ownership
  // -------------------------------------------------------------------------

  /**
   * @brief Convenience wrapper: adds property by deducing `Node` from `T` and
   * `Ownership`.
   */
  template <class T, template <class> class Ownership = ownership::by_value,
            typename... Args>
  [[nodiscard]] auto add_typed(const T &value, Args &&...args) {
    using Node = node<T, Ownership>;
    return add_data<Node>(value, std::forward<Args>(args)...);
  }

  /**
   * @brief Convenience wrapper: retrieves property by deducing `Node` from `T`
   * and `Ownership`.
   */
  template <class T, template <class> class Ownership = ownership::by_value,
            typename... Args>
  [[nodiscard]] auto get_typed(Args &&...args) {
    using Node = node<T, Ownership>;
    return get_data<Node>(std::forward<Args>(args)...);
  }

private:
  // -------------------------------------------------------------------------
  // Utilities
  // -------------------------------------------------------------------------

  /// @brief Merges key fragments using `KeyTraits`.
  template <typename... Args>
  [[nodiscard]] static constexpr key_type make_key(Args &&...args) {
    if constexpr (sizeof...(Args) == 1U) {
      return key_type{std::forward<Args>(args)...};
    } else {
      return key_traits::merge(std::forward<Args>(args)...);
    }
  }

  /// @brief Throws if stored and expected types differ.
  static inline void check_type(const std::type_info &stored,
                                const std::type_info &expected) {
    if (stored != expected) {
      throw std::bad_cast{};
    }
  }

  map_type data_{}; ///< Internal storage container.
};

} // namespace numsim::propex

#endif // PROPEX_REGISTRY_H
