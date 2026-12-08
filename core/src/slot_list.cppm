module;
#include <algorithm>
#include <array>
#include <cassert>
#include <concepts>
#include <cstddef>
#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
export module maboroutu.slot_list;
import maboroutu.core;
import maboroutu.inode_manager;

/* NOTE:
 * eindex:
 *    enum index。 slot_mapのIndex相当。
 *    IInodex/Indexでは名称から型が分かり辛かったため、`enum
 *    index`を略して`eindex`とする。
 *
 */

namespace maboroutu {

// [[slot_list_iterator]]
// [[std::bidirectional_iterator_tag]]
template <class DependT, class EIndex, class T, bool IsConst>
class slot_list_iterator {
 public:
   using iterator_concept = std::bidirectional_iterator_tag;
   using difference_type = std::ptrdiff_t;
   using value_type = T;
   using pointer = typename std::conditional_t<IsConst, T const, T> *;
   using reference = typename std::conditional_t<IsConst, T const, T> &;
   using iterator_category = std::bidirectional_iterator_tag;

 protected:
 private:
   using alt_const_self_type = slot_list_iterator<DependT, EIndex, T, !IsConst>;
   friend alt_const_self_type;

   using self_type = slot_list_iterator;
   using depend_type =
       typename std::conditional_t<IsConst, DependT const, DependT>;

   friend DependT;

   depend_type *_data = nullptr;
   std::size_t _index = DependT::npos;

   /*--:  *IMPLIMENT_FIELD*/
   slot_list_iterator(depend_type *data, std::size_t index)
       : _data(data), _index(index) {}
   slot_list_iterator(depend_type *data, EIndex index)
       : _data(data), _index(static_cast<std::size_t>(index)) {}

 protected:
 public:
   slot_list_iterator() = default;
   slot_list_iterator(slot_list_iterator const &other) = default;
   slot_list_iterator(slot_list_iterator &&other) = default;
   slot_list_iterator(alt_const_self_type const &other)
      requires IsConst
       : _data(other._data), _index(other._index) {}
   ~slot_list_iterator() = default;

   auto operator++() noexcept -> slot_list_iterator & {
      _index =
          _data->_node_manager[_index]
              .link[depend_type::node_type::ilink_selector_type::template value<
                  DependT>()]
              .next;
      return *this;
   }
   auto operator++(int) noexcept -> slot_list_iterator {
      auto ret_value = *this;
      operator++();
      return ret_value;
   }

   auto operator--() noexcept -> slot_list_iterator & {
      if (_index == DependT::npos) [[unlikely]] {
         _index = _data->template _get_back_index<EIndex>();
      } else {
         _index = _data->_node_manager[_index]
                      .link[depend_type::node_type::ilink_selector_type::
                                template value<DependT>()]
                      .prev;
      }
      return *this;
   }
   auto operator--(int) noexcept -> slot_list_iterator {
      auto ret_value = *this;
      operator--();
      return ret_value;
   }

   auto operator*() const noexcept -> reference {
      auto &slot = _data->_node_manager[_index].value;
      assert(slot);
      return *slot;
   }

   auto operator->() const noexcept -> pointer {
      return std::addressof(operator*());
   }

   friend auto operator==(slot_list_iterator const &lhs,
                          slot_list_iterator const &rhs) noexcept -> bool {
      return (lhs._data == rhs._data) && (lhs._index == rhs._index);
   }
   auto operator=(slot_list_iterator const &other)
       -> slot_list_iterator & = default;
   auto operator=(slot_list_iterator &&other) -> slot_list_iterator & = default;
};

// [[basic_slot_list]]
export template <class T, class ContainerMaker, class NodeTypeMaker,
                 class... Args>
   requires(std::unsigned_integral<std::underlying_type_t<Args>> && ...)
class basic_slot_list {
 public: /*STRUCT_FIELD*/
   using value_type = T;
   using reference = value_type &;
   using const_reference = const value_type &;
   using size_type = std::size_t;
   using difference_type = std::ptrdiff_t;
   enum class default_eindex : size_type {};
   template <class LocEIndex = default_eindex>
   using iterator =
       slot_list_iterator<basic_slot_list, LocEIndex, value_type, false>;
   template <class LocEIndex = default_eindex>
   using const_iterator =
       slot_list_iterator<basic_slot_list, LocEIndex, value_type, true>;
   template <class LocEIndex = default_eindex>
   using reverse_iterator = std::reverse_iterator<iterator<LocEIndex>>;
   template <class LocEIndex = default_eindex>
   using const_reverse_iterator =
       std::reverse_iterator<const_iterator<LocEIndex>>;

   template <class EIndex>
   struct is_valid_index
       : public std::conditional_t<one_of<EIndex, default_eindex, Args...>,
                                   std::true_type, std::false_type> {};
   template <class EIndex>
   static constexpr bool is_valid_index_v = is_valid_index<EIndex>::value;

   static constexpr size_type npos = -1;

 protected:
 private:
   using self_type = basic_slot_list;

   template <class, class, class, bool> friend class slot_list_iterator;

   using id = local_typeid<default_eindex, Args...>;

   using node_type = NodeTypeMaker::template type<T, self_type>;
   using node_manager_type =
       inode_manager<self_type, node_type,
                     typename ContainerMaker::template type<node_type>>;
   using node_handler_type =
       node_manager_type::template node_handler_type<self_type>;

   node_manager_type _node_manager{};
   std::array<ilink, id::size()> _node_heads{};
   std::array<size_type, id::size()> _sizes{};
   size_type _size{};
   /*--:  *IMPLIMENT_FIELD*/

   template <class LocEIndex>
   [[nodiscard]] auto _get_front_index() const noexcept -> size_type {
      return _node_heads[id::template value<LocEIndex>()].next;
   }
   template <class LocEIndex>
   [[nodiscard]] auto _get_back_index() const noexcept -> size_type {
      return _node_heads[id::template value<LocEIndex>()].prev;
   }

   // eindex をスロット番号へ変換する。eindex の基底型の最大値は npos を表す。
   // (基底型が size_type の場合は npos と同じ値になり、変換は恒等になる。)
   template <class LocEIndex>
   static constexpr auto to_index(LocEIndex eindex) noexcept -> size_type {
      using underlying = std::underlying_type_t<LocEIndex>;
      auto const value = static_cast<underlying>(eindex);
      return (value == std::numeric_limits<underlying>::max())
                 ? npos
                 : static_cast<size_type>(value);
   }

   template <class LocEIndex>
   auto _get_node(size_type index) noexcept -> node_handler_type {
      return _node_manager.template get_node<self_type>(
          &_node_heads[id::template value<LocEIndex>()], index);
   }
   template <class LocEIndex>
      requires std::is_enum_v<LocEIndex>
   auto _get_node(LocEIndex index) noexcept -> node_handler_type {
      return _get_node<LocEIndex>(to_index(index));
   }

   // `position`の直前に値を構築して挿入する。確保できない場合は npos。
   template <class LocEIndex, class... LocArgs>
   auto _emplace_before(size_type position, LocArgs &&...args) -> LocEIndex {
      auto target = _node_manager.allocate();
      if (!target) [[unlikely]] {
         return static_cast<LocEIndex>(npos);
      }

      target->value().value.emplace(std::forward<LocArgs>(args)...);

      [[maybe_unused]] auto unlink_status =
          _node_manager.template unlinking<self_type>(*target);
      assert(unlink_status != std::nullopt);

      auto position_handle = _get_node<LocEIndex>(position);
      [[maybe_unused]] bool link_status =
          _node_manager.template linking<self_type>(position_handle, *target);
      assert(link_status);

      _sizes[id::template value<LocEIndex>()]++;
      _size++;

      return static_cast<LocEIndex>(target->get_index());
   }

   template <class LocEIndex = default_eindex>
   auto _erase(node_handler_type target) -> LocEIndex {
      assert(!target.is_npos());

      target.value().value.reset();
      auto ret_value = _node_manager.template unlinking<self_type>(target);
      assert(ret_value != std::nullopt);
      _node_manager.deallocate(target);

      _sizes[id::template value<LocEIndex>()]--;
      _size--;

      return static_cast<LocEIndex>(*ret_value);
   }

   template <class ToEIndex, class FromEIndex>
   auto _reorder(node_handler_type &&to_handle,
                 node_handler_type &&from_handle) noexcept -> ToEIndex {
      auto unlink_status =
          _node_manager.template unlinking<self_type>(from_handle);
      assert(unlink_status != std::nullopt);
      auto link_status =
          _node_manager.template linking<self_type>(to_handle, from_handle);
      assert(link_status);

      _sizes[id::template value<ToEIndex>()]++;
      _sizes[id::template value<FromEIndex>()]--;

      return static_cast<ToEIndex>(from_handle.get_index());
   }

 protected:
 public:
   basic_slot_list() {
      _node_heads.fill(ilink{
          .next = npos,
          .prev = npos,
      });
   }
   basic_slot_list(basic_slot_list const &) = default;
   basic_slot_list(basic_slot_list &&) = default;
   ~basic_slot_list() = default;

   // NOTE: iterator
   template <class LocEIndex = default_eindex>
   auto begin() noexcept -> iterator<LocEIndex> {
      return iterator<LocEIndex>(this, _get_front_index<LocEIndex>());
   }
   template <class LocEIndex = default_eindex>
   auto cbegin() const noexcept -> const_iterator<LocEIndex> {
      return const_iterator<LocEIndex>(this, _get_front_index<LocEIndex>());
   }
   template <class LocEIndex = default_eindex>
   auto begin() const noexcept -> const_iterator<LocEIndex> {
      return cbegin<LocEIndex>();
   }

   template <class LocEIndex = default_eindex>
   auto end() noexcept -> iterator<LocEIndex> {
      return iterator<LocEIndex>(this, npos);
   }
   template <class LocEIndex = default_eindex>
   auto cend() const noexcept -> const_iterator<LocEIndex> {
      return const_iterator<LocEIndex>(this, npos);
   }
   template <class LocEIndex = default_eindex>
   auto end() const noexcept -> const_iterator<LocEIndex> {
      return cend<LocEIndex>();
   }

   template <class LocEIndex = default_eindex>
   auto rbegin() noexcept -> reverse_iterator<LocEIndex> {
      return reverse_iterator<LocEIndex>(end<LocEIndex>());
   }
   template <class LocEIndex = default_eindex>
   auto crbegin() const noexcept -> const_reverse_iterator<LocEIndex> {
      return const_reverse_iterator<LocEIndex>(cend<LocEIndex>());
   }
   template <class LocEIndex = default_eindex>
   auto rbegin() const noexcept -> const_reverse_iterator<LocEIndex> {
      return crbegin<LocEIndex>();
   }

   template <class LocEIndex = default_eindex>
   auto rend() noexcept -> reverse_iterator<LocEIndex> {
      return reverse_iterator<LocEIndex>(begin<LocEIndex>());
   }
   template <class LocEIndex = default_eindex>
   auto crend() const noexcept -> const_reverse_iterator<LocEIndex> {
      return const_reverse_iterator<LocEIndex>(cbegin<LocEIndex>());
   }
   template <class LocEIndex = default_eindex>
   auto rend() const noexcept -> const_reverse_iterator<LocEIndex> {
      return crend<LocEIndex>();
   }

   // NOTE: size
   [[nodiscard]] constexpr auto all_size() const noexcept -> size_type {
      return _size;
   }
   template <class LocEIndex = default_eindex>
   [[nodiscard]] constexpr auto size() const noexcept -> size_type {
      return _sizes[id::template value<LocEIndex>()];
   }
   template <class LocEIndex = default_eindex>
   [[nodiscard]] constexpr auto empty() const noexcept -> bool {
      return size<LocEIndex>() == 0;
   }
   // NOTE: ノードは全リストで共有されるため、上限はコンテナ容量と
   //       eindexの表現範囲(npos を除く)の小さい方。
   template <class LocEIndex = default_eindex>
   [[nodiscard]] constexpr auto max_size() const noexcept -> size_type {
      constexpr size_type limit =
          std::numeric_limits<std::underlying_type_t<LocEIndex>>::max() - 1;
      return std::min(limit, _node_manager.max_size());
   }

   // NOTE: control
   // 確保できない場合(固定長コンテナの容量超過)は、`npos`を返し何も変更しない。
   template <class LocEIndex = default_eindex>
   auto push_front(value_type const &value) -> LocEIndex {
      return _emplace_before<LocEIndex>(_get_front_index<LocEIndex>(), value);
   }
   template <class LocEIndex = default_eindex, class... LocArgs>
   auto emplace_front(LocArgs &&...value) -> LocEIndex {
      return _emplace_before<LocEIndex>(_get_front_index<LocEIndex>(),
                                        std::forward<LocArgs>(value)...);
   }
   template <class LocEIndex = default_eindex>
   auto push_back(value_type const &value) -> LocEIndex {
      return _emplace_before<LocEIndex>(npos, value);
   }
   template <class LocEIndex = default_eindex, class... LocArgs>
   auto emplace_back(LocArgs &&...value) -> LocEIndex {
      return _emplace_before<LocEIndex>(npos, std::forward<LocArgs>(value)...);
   }
   // NOTE: 空のリストに対する呼び出しは未定義動作(デバッグビルドでは assert)。
   template <class LocEIndex = default_eindex> auto pop_front() -> void {
      _erase(_get_node<LocEIndex>(_get_front_index<LocEIndex>()));
   }
   template <class LocEIndex = default_eindex> auto pop_back() -> void {
      _erase(_get_node<LocEIndex>(_get_back_index<LocEIndex>()));
   }
   // `position`の直前に挿入する。`position`が`npos`の場合は末尾に追加する。
   template <class LocEIndex = default_eindex>
   constexpr auto insert(const_iterator<LocEIndex> position,
                         value_type const &value) -> iterator<LocEIndex> {
      return iterator<LocEIndex>(
          this, _emplace_before<LocEIndex>(position._index, value));
   }
   template <class LocEIndex = default_eindex>
   constexpr auto insert(LocEIndex position, value_type const &value)
       -> LocEIndex {
      return _emplace_before<LocEIndex>(to_index(position), value);
   }
   template <class LocEIndex = default_eindex, class... LocArgs>
   constexpr auto emplace(const_iterator<LocEIndex> position, LocArgs &&...args)
       -> iterator<LocEIndex> {
      return iterator<LocEIndex>(
          this, _emplace_before<LocEIndex>(position._index,
                                           std::forward<LocArgs>(args)...));
   }
   template <class LocEIndex = default_eindex, class... LocArgs>
   constexpr auto emplace(LocEIndex position, LocArgs &&...args) -> LocEIndex {
      return _emplace_before<LocEIndex>(to_index(position),
                                        std::forward<LocArgs>(args)...);
   }

   // 次の要素の eindex を返す。`position`は有効な要素であること(`npos`は不可)。
   template <class LocEIndex = default_eindex>
   constexpr auto erase(const_iterator<LocEIndex> position)
       -> iterator<LocEIndex> {
      return iterator<LocEIndex>(
          this, _erase<LocEIndex>(_get_node<LocEIndex>(position._index)));
   }
   // 次の要素の eindex を返す。`position`は有効な要素であること(`npos`は不可)。
   template <class LocEIndex = default_eindex>
   constexpr auto erase(LocEIndex position) -> LocEIndex {
      return _erase<LocEIndex>(_get_node<LocEIndex>(position));
   }

   // NOTE: 全てのリストを空にする。
   auto clear() noexcept -> void {
      _node_manager.all_deallocate();
      _node_heads.fill(ilink{
          .next = npos,
          .prev = npos,
      });

      _sizes.fill(0);
      _size = 0;
   }

   // `from_position`の要素を、`to_position`の直前へ移動する(リスト間移動可)。
   template <class ToEIndex, class FromEIndex>
   auto reorder(ToEIndex to_position, FromEIndex from_position) noexcept
       -> ToEIndex {
      return _reorder<ToEIndex, FromEIndex>(
          _get_node<ToEIndex>(to_position),
          _get_node<FromEIndex>(from_position));
   }
   // `from_position`の要素を、`to_position`の直前へ移動する(リスト間移動可)。
   template <class ToEIndex, class FromEIndex>
   auto reorder(const_iterator<ToEIndex> to_position,
                const_iterator<FromEIndex> from_position) noexcept
       -> iterator<ToEIndex> {
      return iterator<ToEIndex>(
          this, _reorder<ToEIndex, FromEIndex>(
                    _get_node<ToEIndex>(to_position._index),
                    _get_node<FromEIndex>(from_position._index)));
   }

   // NOTE: access
   template <class Self>
   auto operator[](this Self &self, size_type position) noexcept
       -> copy_const_t<Self, value_type> & {
      auto &slot = self._node_manager[position].value;
      assert(slot);
      return *slot;
   }

   template <class Self, class LocEIndex>
      requires std::is_enum_v<LocEIndex>
   auto operator[](this Self &self, LocEIndex position) noexcept
       -> copy_const_t<Self, value_type> & {
      return self[to_index(position)];
   }

   template <class Self, class LocEIndex>
      requires std::is_enum_v<LocEIndex>
   auto to_iterator(this Self &self, LocEIndex position) noexcept
       -> std::optional<
           std::conditional_t<std::is_const_v<Self>, const_iterator<LocEIndex>,
                              iterator<LocEIndex>>> {
      auto const index = to_index(position);
      if (self[index].value) [[unlikely]] {
         return std::nullopt;
      }
      return std::conditional_t<std::is_const_v<Self>,
                                const_iterator<LocEIndex>, iterator<LocEIndex>>(
          index);
   }
   template <class Self, class LocEIndex>
      requires std::is_enum_v<LocEIndex>
   auto to_reverse_iterator(this Self &self, LocEIndex position) noexcept
       -> std::optional<std::conditional_t<std::is_const_v<Self>,
                                           const_reverse_iterator<LocEIndex>,
                                           reverse_iterator<LocEIndex>>> {
      auto const index = to_index(position);
      if (self[index].value) [[unlikely]] {
         return std::nullopt;
      }
      return std::conditional_t<std::is_const_v<Self>,
                                const_reverse_iterator<LocEIndex>,
                                reverse_iterator<LocEIndex>>(index);
   }

   auto operator=(basic_slot_list const &other) -> basic_slot_list & = default;
   auto operator=(basic_slot_list &&other) -> basic_slot_list & = default;
};

template <std::size_t SizeV> struct make_array {
   template <class T> using type = typename std::array<T, SizeV>;
};
export template <class T, std::size_t SizeV, class... EIndexes>
using inplace_slot_list =
    basic_slot_list<T, make_array<SizeV>, make_inode<T>, EIndexes...>;

#ifndef NDEBUG
namespace {
using inplace_slot_list_iterator_check = inplace_slot_list<int, 10>;

// // NOTE: 実体化させることで型のテストを行いやすくしています。
// static_assert(std::is_invocable_v<decltype([]() {
//                  inplace_slot_list_iterator_check value;
//               })>,
//               "");

static_assert(
    std::bidirectional_iterator<inplace_slot_list_iterator_check::iterator<>>,
    "");
static_assert(std::bidirectional_iterator<
                  inplace_slot_list_iterator_check::const_iterator<>>,
              "");
static_assert(std::bidirectional_iterator<
                  inplace_slot_list_iterator_check::reverse_iterator<>>,
              "");
static_assert(std::bidirectional_iterator<
                  inplace_slot_list_iterator_check::const_reverse_iterator<>>,
              "");
} // namespace
#endif /*!defined(NDEBUG) */

} // namespace maboroutu
