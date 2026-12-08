module;
#include <array>
#include <concepts>
#include <optional>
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
   typename T::ilink_array_type;

   requires is_specialization_of_v<typename T::ilink_selector_type,
                                   local_typeid>;
   requires std::same_as<
       typename T::ilink_array_type,
       std::array<typename T::ilink_type, T::ilink_selector_type::size()>>;
   { value.link } -> std::same_as<typename T::ilink_array_type &>;
};

export template <class T, class... Containers> struct inode {
   using ilink_type = ilink;
   using ilink_selector_type = local_typeid<Containers...>;
   using ilink_array_type = std::array<ilink, ilink_selector_type::size()>;

   std::optional<T> value;
   ilink_array_type link;
};

export template <class... AddChs> struct make_inode {
   template <class T, class Ch> using type = inode<T, Ch, AddChs...>;
   template <class Ch> using chain = make_inode<AddChs..., Ch>;
};

} // namespace maboroutu
