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
#include <tuple>
#include <type_traits>
#include <utility>
export module maboroutu.slot_list;
import maboroutu.core;
import maboroutu.index_link;

/* NOTE:
 * eindex:
 *    enum index。 slot_mapのIndex相当。
 *    IInodex/Indexでは名称から型が分かり辛かったため、`enum
 *    index`を略して`eindex`とする。
 *
 */

namespace maboroutu {

template <class T>
concept has_push_back = requires(T &container, typename T::value_type &value) {
   container.push_back(value);
};
template <class T, class... Args>
concept has_emplace_back = requires(T &container, Args &&...args) {
   container.emplace_back(std::forward<Args>(args)...);
};

template <class T>
concept slot_list_nodable = requires(T &node) {
   requires ilink_nodable<T>;
   requires ilinkable<std::remove_cvref_t<decltype(node.slot_list_link)>>;
};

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
      _index = _data->_container[_index].slot_list_link.next;
      return *this;
   }
   auto operator++(int) noexcept -> slot_list_iterator {
      auto ret_value = *this;
      operator++();
      return ret_value;
   }

   auto operator--() noexcept -> slot_list_iterator & {
      if (_index == DependT::npos) {
         // end() からの後退: リストの末尾要素へ。
         _index =
             _data->_node_heads[DependT::id::template value<EIndex>()].prev;
      } else {
         _index = _data->_container[_index].slot_list_link.prev;
      }
      return *this;
   }
   auto operator--(int) noexcept -> slot_list_iterator {
      auto ret_value = *this;
      operator--();
      return ret_value;
   }

   auto operator*() const noexcept -> reference {
      auto &slot = _data->_container[_index].value;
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
export template <class T, class ContainerMaker, class... Args>
   requires(std::unsigned_integral<std::underlying_type_t<Args>> && ...)
class basic_slot_list {
 public: /*STRUCT_FIELD*/
   using value_type = T;
   using reference = value_type &;
   using const_reference = const value_type &;
   using size_type = std::size_t;
   using difference_type = std::ptrdiff_t;
   template <class LocEIndex>
   using iterator =
       slot_list_iterator<basic_slot_list, LocEIndex, value_type, false>;
   template <class LocEIndex>
   using const_iterator =
       slot_list_iterator<basic_slot_list, LocEIndex, value_type, true>;
   template <class LocEIndex>
   using reverse_iterator = std::reverse_iterator<iterator<LocEIndex>>;
   template <class LocEIndex>
   using const_reverse_iterator =
       std::reverse_iterator<const_iterator<LocEIndex>>;
   enum class default_eindex : size_type {};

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

   enum class erased_eindex : size_type {};
   using id = local_typeid<default_eindex, Args..., erased_eindex>;

   struct node_type {
      using ilink_type = ilink_type;

      std::optional<value_type> value;
      ilink_type slot_list_link;
   };
   static_assert(slot_list_nodable<node_type>, "is slot_list node.");
   using container_type = ContainerMaker::template type<node_type>;

   // [[node_handle]]
   // NOTE: `_head_link`が`nullptr`のノードは、どのリストにも接続されていない。
   class node_handle {
    public: /*STRUCT_FIELD*/
      using index_type = size_type;

    protected:
    private:
      using self_type = node_handle;
      /*--:  *IMPLIMENT_FIELD*/
      ilink_type *_head_link;
      index_type _index;
      node_type *_node;
      ilink_type *_link;

      [[nodiscard]] auto _is_member(container_type &container) const noexcept
          -> bool {
         if (_index == npos) {
            return true;
         }
         for (index_type current = _head_link->next; current != npos;
              current = container[current].slot_list_link.next) {
            if (current == _index) {
               return true;
            }
         }
         return false;
      }

    protected:
    public:
      node_handle() = delete;
      node_handle(node_handle const &) = default;
      node_handle(node_handle &&) = default;
      node_handle(container_type &container, ilink_type *head_link,
                  index_type index) noexcept
          : _head_link(head_link), _index(index),
            _node((index == npos) ? nullptr : &container[index]),
            _link((_node == nullptr) ? head_link : &_node->slot_list_link) {
         assert(_head_link == nullptr || _is_member(container));
      }
      ~node_handle() = default;

      [[nodiscard]] auto get_index() const noexcept -> index_type {
         return _index;
      }

      auto value() noexcept -> std::optional<value_type> & {
         assert(_node != nullptr);
         return _node->value;
      }

      auto link() noexcept -> ilink_type & {
         assert(_link != nullptr);
         return *_link;
      }

      auto head_link() noexcept -> ilink_type & {
         assert(_head_link != nullptr);
         return *_head_link;
      }

      [[nodiscard]] auto is_npos() const noexcept -> bool {
         return _node == nullptr;
      }

      [[nodiscard]] auto is_linked() const noexcept -> bool {
         return _head_link != nullptr;
      }

      auto next(container_type &container) noexcept -> node_handle {
         assert(is_linked());
         return node_handle(container, _head_link, link().next);
      }
      auto prev(container_type &container) noexcept -> node_handle {
         assert(is_linked());
         return node_handle(container, _head_link, link().prev);
      }

      [[nodiscard]] auto unlinking(container_type &container) noexcept
          -> std::optional<index_type> {
         if (!is_linked() || is_npos()) [[unlikely]] {
            return std::nullopt;
         }

         node_handle next_handle = next(container);
         node_handle prev_handle = prev(container);

         next_handle.link().prev = prev_handle.get_index();
         prev_handle.link().next = next_handle.get_index();

         link().next = npos;
         link().prev = npos;

         _head_link = nullptr;
         return next_handle.get_index();
      }

      // `insert`を、このノードの直前に接続する。
      [[nodiscard]] auto linking(container_type &container,
                                 node_handle &insert) noexcept -> bool {
         if (insert.is_linked() || insert.is_npos() ||
             insert.get_index() == get_index()) [[unlikely]] {
            return false;
         }

         node_handle prev_handle = prev(container);

         insert.link().next = get_index();
         insert.link().prev = prev_handle.get_index();

         prev_handle.link().next = insert.get_index();
         link().prev = insert.get_index();

         insert._head_link = _head_link;

         return true;
      }

      auto operator=(node_handle const &other) -> node_handle & = default;
      auto operator=(node_handle &&other) -> node_handle & = default;
   };

   container_type _container{};
   std::array<ilink_type, id::size()> _node_heads{};
   std::array<size_type, id::size() - 1> _sizes{};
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
   auto _get_node(size_type index) noexcept -> node_handle {
      return node_handle(_container,
                         &_node_heads[id::template value<LocEIndex>()], index);
   }
   template <class LocEIndex>
      requires std::is_enum_v<LocEIndex>
   auto _get_node(LocEIndex index) noexcept -> node_handle {
      return _get_node<LocEIndex>(to_index(index));
   }

   // 全リストの先頭・末尾を空にし、全ノードを erased リストへ接続する。
   auto _init_links() noexcept -> void {
      for (ilink_type &head : _node_heads) {
         head.next = npos;
         head.prev = npos;
      }

      size_type const count = _container.size();
      if (count == 0) {
         return;
      }
      for (size_type index = 0; index < count; index++) {
         _container[index].slot_list_link.next =
             (index + 1 < count) ? index + 1 : npos;
         _container[index].slot_list_link.prev =
             (index == 0) ? npos : index - 1;
      }

      ilink_type &erased = _node_heads[id::template value<erased_eindex>()];
      erased.next = 0;
      erased.prev = count - 1;
   }

   // 空きノードを返す。返したノードは erased リストに接続されたままであり、
   // 呼び出し側が値の構築に成功した後で unlink する。
   // (構築が例外を送出しても、状態が変化しない)
   auto _node_allocation() noexcept(!has_push_back<container_type>)
       -> std::optional<node_handle> {
      auto target = _get_node<erased_eindex>(_get_front_index<erased_eindex>());
      if (!target.is_npos()) [[likely]] {
         return target;
      }

      if constexpr (has_push_back<container_type>) {
         _container.push_back({
             .value = std::nullopt,
             .slot_list_link{
                 .next = npos,
                 .prev = npos,
             },
         });

         auto fresh = node_handle(_container, nullptr, _container.size() - 1);
         _node_deallocation(fresh);
         return fresh;
      }
      return std::nullopt;
   }

   auto _node_deallocation(node_handle &position) noexcept -> void {
      assert(!position.value());
      auto end_handle = _get_node<erased_eindex>(npos);

      [[maybe_unused]] bool status = end_handle.linking(_container, position);
      assert(status);
   }

   // `position`の直前に値を構築して挿入する。確保できない場合は npos。
   template <class LocEIndex, class... LocArgs>
   auto _emplace_before(size_type position, LocArgs &&...args) -> LocEIndex {
      auto target = _node_allocation();
      if (!target) [[unlikely]] {
         return static_cast<LocEIndex>(npos);
      }

      target->value().emplace(std::forward<LocArgs>(args)...);

      [[maybe_unused]] auto unlink_status = target->unlinking(_container);
      assert(unlink_status != std::nullopt);

      auto position_handle = _get_node<LocEIndex>(position);
      [[maybe_unused]] bool link_status =
          position_handle.linking(_container, *target);
      assert(link_status);

      _sizes[id::template value<LocEIndex>()]++;
      _size++;

      return static_cast<LocEIndex>(target->get_index());
   }

 protected:
 public:
   basic_slot_list() { _init_links(); }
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
      if constexpr (requires { std::tuple_size<container_type>::value; }) {
         return std::min<size_type>(limit, std::tuple_size_v<container_type>);
      } else {
         return limit;
      }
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
      erase(static_cast<LocEIndex>(_get_front_index<LocEIndex>()));
   }
   template <class LocEIndex = default_eindex> auto pop_back() -> void {
      erase(static_cast<LocEIndex>(_get_back_index<LocEIndex>()));
   }
   // `position`の直前に挿入する。`position`が`npos`の場合は末尾に追加する。
   template <class LocEIndex = default_eindex>
   auto insert(LocEIndex position, value_type const &value) -> LocEIndex {
      return _emplace_before<LocEIndex>(to_index(position), value);
   }
   template <class LocEIndex = default_eindex, class... LocArgs>
   auto emplace(LocEIndex position, LocArgs &&...args) -> LocEIndex {
      return _emplace_before<LocEIndex>(to_index(position),
                                        std::forward<LocArgs>(args)...);
   }
   // 次の要素の eindex を返す。`position`は有効な要素であること(`npos`は不可)。
   template <class LocEIndex = default_eindex>
   auto erase(LocEIndex position) -> LocEIndex {
      auto target = _get_node(position);
      assert(!target.is_npos());

      target.value().reset();
      auto ret_value = target.unlinking(_container);
      assert(ret_value != std::nullopt);
      _node_deallocation(target);

      _sizes[id::template value<LocEIndex>()]--;
      _size--;

      return static_cast<LocEIndex>(*ret_value);
   }
   // NOTE: 全てのリストを空にする。
   auto clear() noexcept -> void {
      for (node_type &node : _container) {
         node.value.reset();
      }
      _init_links();

      _sizes.fill(0);
      _size = 0;
   }

   // `from_position`の要素を、`to_position`の直前へ移動する(リスト間移動可)。
   template <class ToEIndex, class FromEIndex>
   auto reorder(ToEIndex to_position, FromEIndex from_position) noexcept
       -> ToEIndex {
      node_handle to_handle = _get_node(to_position);
      node_handle from_handle = _get_node(from_position);

      auto unlink_status = from_handle.unlinking(_container);
      assert(unlink_status != std::nullopt);
      auto link_status = to_handle.linking(_container, from_handle);
      assert(link_status);

      _sizes[id::template value<ToEIndex>()]++;
      _sizes[id::template value<FromEIndex>()]--;

      return static_cast<ToEIndex>(from_handle.get_index());
   }

   // NOTE: access
   auto operator[](size_type position) -> value_type & {
      assert(position < _container.size());
      auto &slot = _container[position].value;
      assert(slot);
      return *slot;
   }
   auto operator[](size_type position) const -> value_type const & {
      assert(position < _container.size());
      auto &slot = _container[position].value;
      assert(slot);
      return *slot;
   }
   template <class LocEIndex>
      requires std::is_enum_v<LocEIndex>
   auto operator[](LocEIndex position) -> value_type & {
      return operator[](to_index(position));
   }
   template <class LocEIndex>
      requires std::is_enum_v<LocEIndex>
   auto operator[](LocEIndex position) const -> value_type const & {
      return operator[](to_index(position));
   }

   auto operator=(basic_slot_list const &other) -> basic_slot_list & = default;
   auto operator=(basic_slot_list &&other) -> basic_slot_list & = default;
};

template <std::size_t SizeV> struct make_array {
   template <class T> using type = typename std::array<T, SizeV>;
};
export template <class T, std::size_t SizeV, class... EIndexes>
using inplace_slot_list = basic_slot_list<T, make_array<SizeV>, EIndexes...>;

} // namespace maboroutu
