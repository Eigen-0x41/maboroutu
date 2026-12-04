module;
#include <array>
#include <concepts>
#include <optional>
#include <utility>
export module maboroutu.inode;
import maboroutu.core;

namespace maboroutu {

export template <class T>
concept ilinkable = requires(T &link) {
   requires std::unsigned_integral<std::remove_cvref_t<decltype(link.next)>>;
   requires std::unsigned_integral<std::remove_cvref_t<decltype(link.prev)>>;
};
export struct ilink {
   std::size_t next;
   std::size_t prev;
};

export template <class T>
concept inodeable = requires(T &value) {
   typename T::ilink_type;
   typename T::ilink_selector_type;

   requires is_specialization_of_v<typename T::ilink_selector_type,
                                   local_typeid>;
   {
      value.link
   } -> std::same_as<
       std::array<typename T::ilink_type, T::ilink_selector::size()> &>;
};

export template <class T, class... Containers> struct inode {
   using ilink_type = ilink;
   using ilink_selector_type = local_typeid<Containers...>;

   std::optional<T> value;
   std::array<ilink, ilink_selector_type::size()> link;
};

} // namespace maboroutu
