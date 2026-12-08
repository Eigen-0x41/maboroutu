module;
#include <deque>
export module maboroutu.slot_list_dynamic;
export import maboroutu.slot_list;
import maboroutu.inode;

namespace maboroutu {

struct make_deque {
   template <class T> using type = typename std::deque<T>;
};
export template <class T, class... EIndexes>
using slot_list = basic_slot_list<T, make_deque, make_inode<T>, EIndexes...>;

} // namespace maboroutu
