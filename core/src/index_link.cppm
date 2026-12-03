module;
#include <concepts>
export module maboroutu.index_link;

namespace maboroutu {

export template <class T>
concept ilinkable = requires(T &link) {
   requires std::unsigned_integral<std::remove_cvref_t<decltype(link.next)>>;
   requires std::unsigned_integral<std::remove_cvref_t<decltype(link.prev)>>;
};
export struct ilink_type {
   std::size_t next;
   std::size_t prev;
};
export template <class T>
concept ilink_nodable = requires() { typename T::ilink_type; };

} // namespace maboroutu
