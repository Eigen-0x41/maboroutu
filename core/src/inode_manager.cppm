module;
#include <algorithm>
#include <cassert>
#include <concepts>
#include <limits>
#include <optional>
#include <tuple>
#include <type_traits>
export module maboroutu.inode_manager;
export import maboroutu.inode;
import maboroutu.core;

namespace maboroutu {

export template <class T>

concept enum_indexable = requires {
   requires std::is_enum_v<T>;
   requires std::unsigned_integral<std::underlying_type_t<T>>;
};

template <class T>
concept has_push_back = requires(T &container, T::value_type &value) {
   container.push_back(value);
};
template <class T>
concept has_resize =
    requires(T &container, std::size_t &value) { container.resize(value); };
template <class T>
concept has_shrink_to_fit =
    requires(T &container) { container.shrink_to_fit(); };

template <class Depend, class Ch> class inode_handler {
 public: /*STRUCT_FIELD*/
   using size_type = typename Depend::size_type;
   using ilink_type = typename Depend::ilink_type;
   using value_type = typename Depend::value_type;
   using container_type = typename Depend::container_type;

 protected:
 private:
   using depend_type = Depend;
   using self_type = inode_handler;

   static constexpr size_type ilink_ch =
       value_type::ilink_selector_type::template value<Ch>();

   /*--:  *IMPLIMENT_FIELD*/
   ilink_type *_head_link;
   size_type _index;
   value_type *_node;
   ilink_type *_link;

#ifndef NDEBUG
   [[nodiscard]] auto _is_member(container_type &container) const noexcept
       -> bool {
      if (_index == depend_type::npos) [[likely]] {
         return true;
      }
      // NOTE: Debug時のみかつconstruct度に処理されるため
      //       Test時の高速化を目的に多めに展開する。
#pragma unroll 8
      for (size_type current = _head_link->next; current != depend_type::npos;
           current = container[current].link[ilink_ch].next) {
         if (current == _index) {
            return true;
         }
      }
      return false;
   }
#endif /*!defined(NDEBUG) */

 protected:
 public:
   inode_handler() = delete;
   inode_handler(inode_handler const &) = default;
   inode_handler(inode_handler &&) = default;
   inode_handler(container_type &container, ilink_type *head_link,
                 size_type index) noexcept
       : _head_link(head_link), _index(index),
         _node((index == depend_type::npos) ? nullptr : &container[index]),
         _link((_node == nullptr) ? head_link : &_node->link[ilink_ch]) {
      assert(_head_link == nullptr || _is_member(container));
   }
   ~inode_handler() = default;

   template <class Self>
   constexpr auto next(this Self &self, container_type &container) noexcept
       -> self_type {
      assert(self.is_linked());
      return inode_handler(container, self._head_link, self._link->next);
   }
   template <class Self>
   constexpr auto prev(this Self &self, container_type &container) noexcept
       -> self_type {
      assert(self.is_linked());
      return inode_handler(container, self._head_link, self._link->prev);
   }

   [[nodiscard]] constexpr auto get_index() const noexcept -> size_type {
      return _index;
   }

   template <class Self>
   constexpr auto value(this Self &self) noexcept -> value_type & {
      assert(self._node != nullptr);
      return *self._node;
   }

   [[nodiscard]] constexpr auto is_npos() const noexcept -> bool {
      return _node == nullptr;
   }

   [[nodiscard]] constexpr auto is_linked() noexcept -> bool {
      return _head_link != nullptr;
   }

   template <class Self>
   [[nodiscard]] constexpr auto unlinking(this Self &self,
                                          container_type &container) noexcept
       -> std::optional<size_type> {
      if (!self.is_linked() || self.is_npos()) [[unlikely]] {
         return std::nullopt;
      }

      Self next_handle = self.next(container);
      Self prev_handle = self.prev(container);

      next_handle._link->prev = prev_handle.get_index();
      prev_handle._link->next = next_handle.get_index();

      self._link->next = depend_type::npos;
      self._link->prev = depend_type::npos;

      self._head_link = nullptr;
      return next_handle.get_index();
   }

   // `insert`を、このノードの直前に接続する。
   template <class Self>
   [[nodiscard]] constexpr auto linking(this Self &self,
                                        container_type &container,
                                        inode_handler &insert) noexcept
       -> bool {
      if (insert.is_linked() || insert.is_npos() ||
          insert.get_index() == self.get_index()) [[unlikely]] {
         return false;
      }

      Self prev_handle = self.prev(container);

      insert._link->next = self.get_index();
      insert._link->prev = prev_handle.get_index();

      prev_handle._link->next = insert.get_index();
      self._link->prev = insert.get_index();

      insert._head_link = self._head_link;

      return true;
   }

   auto operator=(inode_handler const &other) -> inode_handler & = default;
   auto operator=(inode_handler &&other) -> inode_handler & = default;
};

// [[inode_manager]]
export template <class MainCh, inodeable T, class Container>
class inode_manager {
 public: /*STRUCT_FIELD*/
   using value_type = T;
   using container_type = Container;

   using ilink_type = T::ilink_type;
   using size_type = std::size_t;
   template <class Ch = MainCh>
   using node_handler_type = inode_handler<inode_manager, Ch>;

   static constexpr size_type npos = -1;

 protected:
 private:
   using self_type = inode_manager;

   container_type _container{};
   ilink_type _free_node_head;

   /*--:  *IMPLIMENT_FIELD*/
 protected:
 public:
   inode_manager() { all_deallocate(); }
   inode_manager(inode_manager const &) = default;
   inode_manager(inode_manager &&) = default;
   ~inode_manager() = default;

   [[nodiscard]] constexpr auto max_size() const noexcept -> size_type {
      constexpr size_type limit = std::numeric_limits<size_type>::max() - 1;
      if constexpr (requires(std::tuple_size<container_type> value) {
                       value.value;
                    }) {
         return std::min(limit, std::tuple_size_v<container_type>);
      } else {
         return limit;
      }
   }

   template <class Ch = MainCh>
   constexpr auto get_node(ilink_type *link, size_type index) noexcept
       -> node_handler_type<Ch> {
      return node_handler_type<Ch>(_container, link, index);
   }
   template <class Ch = MainCh>
   constexpr auto next(node_handler_type<Ch> &value) noexcept
       -> node_handler_type<Ch> {
      return value.next(_container);
   }
   template <class Ch = MainCh>
   constexpr auto prev(node_handler_type<Ch> &value) noexcept
       -> node_handler_type<Ch> {
      return value.prev(_container);
   }
   template <class Ch = MainCh>
   constexpr auto linking(node_handler_type<Ch> &position,
                          node_handler_type<Ch> &value) noexcept -> bool {
      return position.linking(_container, value);
   }
   template <class Ch = MainCh>
   constexpr auto unlinking(node_handler_type<Ch> &value) noexcept
       -> std::optional<size_type> {
      return value.unlinking(_container);
   }

   auto all_deallocate() noexcept -> void {
      size_type const count = _container.size();
      if (count == 0) [[unlikely]] {
         _free_node_head.next = npos;
         _free_node_head.prev = npos;
         return;
      }
      for (size_type index = 0; index < count; index++) {
         // TODO: c++26/template for
         _container[index].link.fill(ilink_type{
             .next = npos,
             .prev = npos,
         });
         _container[index].link[0].next =
             (index + 1 < count) ? index + 1 : npos;
         _container[index].link[0].prev = (index == 0) ? npos : index - 1;
         _container[index].value.reset();
      }

      _free_node_head.next = 0;
      _free_node_head.prev = count - 1;
   }

   auto allocate() noexcept(!has_push_back<container_type>)
       -> std::optional<node_handler_type<MainCh>> {
      auto target = get_node<MainCh>(&_free_node_head, _free_node_head.next);
      if (!target.is_npos()) [[likely]] {
         return target;
      }

      if constexpr (has_push_back<container_type>) {
         _container.push_back({
             .value = std::nullopt,
             .link =
                 []() consteval {
                    typename value_type::ilink_array_type ret_value{};
                    ret_value.fill(ilink_type{
                        .next = npos,
                        .prev = npos,
                    });
                    return ret_value;
                 }(),
         });

         auto fresh = get_node<MainCh>(nullptr, _container.size() - 1);
         deallocate(fresh);
         return fresh;
      }
      return std::nullopt;
   }

   auto deallocate(node_handler_type<MainCh> &position) noexcept -> void {
      assert(!position.value().value);
      auto end_handle = get_node<MainCh>(&_free_node_head, npos);

      [[maybe_unused]] bool status = linking<MainCh>(end_handle, position);
      assert(status);
   }

   constexpr void shrink_to_fit()
      requires has_resize<container_type>
   {
      size_type target_count = 0;
#pragma unroll 2
      for (size_type index = _container.size(); index > 0; index--) {
         if (_container[index].value) [[unlikely]] {
            break;
         }
         auto node = get_node<MainCh>(&_free_node_head, index - 1);
         [[maybe_unused]] bool status = node.unlinking(_container);
         assert(status);
         target_count++;
      }

      if (target_count == 0) [[unlikely]] {
         return;
      }

      // NOTE: 例外はここでのみ送出される。
      _container.resize(_container.size() - target_count);
      if constexpr (has_shrink_to_fit<container_type>) {
         _container.shrink_to_fit();
      }
   }

   template <class Self>
   auto constexpr operator[](this Self &self, size_type position) noexcept
       -> copy_const_t<Self, value_type> & {
      assert(position < self._container.size());
      return self._container[position];
   }

   auto operator=(inode_manager const &other) -> inode_manager & = default;
   auto operator=(inode_manager &&other) -> inode_manager & = default;
};

} // namespace maboroutu
