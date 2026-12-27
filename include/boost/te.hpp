//
// Copyright (c) 2018-2019 Kris Jusiak (kris at jusiak dot net)
//
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//
#pragma once
#if !defined(__cpp_variadic_templates) ||                                \
    !defined(__cpp_rvalue_references) || !defined(__cpp_decltype) ||     \
    !defined(__cpp_alias_templates) ||                                   \
    !defined(__cpp_generic_lambdas) || !defined(__cpp_constexpr) ||      \
    !defined(__cpp_return_type_deduction) ||                             \
    !defined(__cpp_fold_expressions) || !defined(__cpp_static_assert) || \
    !defined(__cpp_delegating_constructors)
#error "[Boost].TE requires C++17 support"
#else
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC system_header
#endif
#include <type_traits>
#include <utility>
#include <stdexcept>
#include <memory>

// te::call needs the interface to be at the same address as poly_base. This
// works because the interface is an empty base class, but the Microsoft ABI
// only places it there when it is asked to.
#if defined(_MSC_VER)
#define BOOST_TE_EMPTY_BASES __declspec(empty_bases)
#else
#define BOOST_TE_EMPTY_BASES
#endif

namespace boost {
inline namespace ext {
namespace te {
inline namespace v1 {
namespace detail {
template <class...>
struct type_list {};

template <class, std::size_t>
struct mappings final {
  friend auto get(mappings);
  template <class T>
  struct set {
    friend auto get(mappings) { return T{}; }
  };
};

template <std::size_t, class...>
constexpr std::size_t mappings_size_impl(...) {
  return {};
}

template <std::size_t N, class T, class... Ts>
constexpr auto mappings_size_impl(bool dummy)
    -> decltype(get(mappings<T, N>{}), std::size_t{}) {
  return 1 + mappings_size_impl<N + 1, T, Ts...>(dummy);
}

template <class... Ts>
constexpr auto mappings_size() {
  return mappings_size_impl<1, Ts...>(bool{});
}

// Marks that the functions of I were counted to get the size of the table. A
// te::call that is compiled later is not in the table. The mark only exists in
// the file that makes the table, so a late te::call in another file is not found.
template <class>
struct counted {};

template <class I>
constexpr std::size_t table_size() {
  void(typename mappings<counted<I>, 1>::template set<type_list<> >{});
  return mappings_size<I>();
}

template <class T, class = decltype(sizeof(T))>
std::true_type is_complete_impl(bool);
template <class>
std::false_type is_complete_impl(...);
template <class T>
struct is_complete : decltype(is_complete_impl<T>(bool{})) {};

template <class T>
constexpr auto requires__(bool)
    -> decltype(std::declval<T>().template requires__<T>());
template <class>
constexpr auto requires__(...) -> void;

template <class TExpr>
class expr_wrapper final {
  static_assert(std::is_empty<TExpr>{});

 public:
  template <class... Ts>
  decltype(auto) operator()(Ts &&... args) const {
    return reinterpret_cast<const TExpr &>(*this)(std::forward<Ts>(args)...);
  }
};

// True if a reference To can refer to a result of type From itself. A pointer
// converts only if no new object is needed, so it shows a hidden temporary.
template <class From, class To>
constexpr bool binds_directly =
    std::is_reference_v<From> &&
    std::is_convertible_v<std::remove_reference_t<From> *,
                          std::remove_reference_t<To> *>;

/*! Same as std::exchange() but is guaranteed constexpr !*/
template<class T, class U>
constexpr
inline T exchange(T& obj, U&& new_value)
  noexcept(
    std::is_nothrow_move_constructible<T>::value &&
    std::is_nothrow_assignable<T&, U>::value
  )
{
  T old_value = std::move(obj);
  obj         = std::forward<U>(new_value);
  return old_value;
}
}  // namespace detail

// The storages build the object with parentheses, because T{t} can choose a
// constructor that takes a list with t as an element
struct non_owning_storage
{
  template <
    class T,
    class T_ = std::decay_t<T>,
    std::enable_if_t<!std::is_same_v<T_,non_owning_storage>, bool> = true
  >
  constexpr explicit non_owning_storage(T &&t) noexcept
  : ptr{&t}
  {
  }

  void* ptr = nullptr;
};

struct shared_storage
{
  template <
    class T,
    class T_ = std::decay_t<T>,
    std::enable_if_t<!std::is_same_v<T_,shared_storage>, bool> = true
  >
  constexpr explicit shared_storage(T &&t) noexcept(std::is_nothrow_constructible_v<T_,T&&>)
  : ptr{std::make_shared<T_>(std::forward<T>(t))}
  {
  }

  std::shared_ptr<void> ptr;
};

struct dynamic_storage
{
  template <
    class T,
    class T_ = std::decay_t<T>,
    std::enable_if_t<!std::is_same_v<T_,dynamic_storage>, bool> = true
  >
  constexpr explicit dynamic_storage(T &&t) noexcept(std::is_nothrow_constructible_v<T_,T&&>)
  : ptr{new T_(std::forward<T>(t))},
    del{[](void *self) {
      delete reinterpret_cast<T_ *>(self);
    }},
    copy{[](const void *other) -> void * {
      if constexpr(std::is_copy_constructible_v<T_>)
        return new T_(*reinterpret_cast<const T_*>(other));
      else
        throw std::runtime_error("dynamic_storage : erased type is not copy constructible");
    }}
  {
  }

  constexpr dynamic_storage(const dynamic_storage& other)
  : ptr{other.ptr ? other.copy(other.ptr) : nullptr},
    del{other.del},
    copy{other.copy}
  {
  }

  constexpr dynamic_storage& operator=(const dynamic_storage& other)
  {
    if (other.ptr != ptr) {
      reset();
      ptr   = other.ptr ? other.copy(other.ptr) : nullptr;
      del   = other.del;
      copy  = other.copy;
    }
    return *this;
  }

  constexpr dynamic_storage(dynamic_storage&& other) noexcept
  : ptr{detail::exchange(other.ptr, nullptr)},
    del{detail::exchange(other.del, nullptr)},
    copy{detail::exchange(other.copy, nullptr)}
  {
  }

  constexpr dynamic_storage& operator=(dynamic_storage&& other) noexcept
  {
    if (other.ptr != ptr) {
      reset();
      ptr   = detail::exchange(other.ptr, nullptr);
      del   = detail::exchange(other.del, nullptr);
      copy  = detail::exchange(other.copy, nullptr);
    }
    return *this;
  }

  ~dynamic_storage()
  {
    reset();
  }

  constexpr void reset() noexcept
  {
    if (ptr)
      del(ptr);
    ptr = nullptr;
  }

  void* ptr                     = nullptr;
  void  (*del)(void*)           = nullptr;
  void* (*copy)(const void*)    = nullptr;
};

template <std::size_t Size, std::size_t Alignment = 8>
struct local_storage
{
  using mem_t = std::aligned_storage_t<Size, Alignment>;

  template <
    class T,
    class T_ = std::decay_t<T>,
    std::enable_if_t<!std::is_same_v<T_,local_storage>, bool> = true
  >
  constexpr explicit local_storage(T &&t) noexcept(std::is_nothrow_constructible_v<T_,T&&>)
  : ptr{new (&data) T_(std::forward<T>(t))},
    del{[](mem_t& self) {
      reinterpret_cast<T_ *>(&self)->~T_();
    }},
    copy{[](mem_t& self, const void* other) -> void* {
      if constexpr(std::is_copy_constructible_v<T_>)
        return new (&self) T_(*reinterpret_cast<const T_ *>(other));
      else
        throw std::runtime_error("local_storage : erased type is not copy constructible");
    }},
    move{[](mem_t& self, void* other) -> void* {
      if constexpr(std::is_move_constructible_v<T_>)
        return new (&self) T_(std::move(*reinterpret_cast<T_ *>(other)));
      else
        throw std::runtime_error("local_storage : erased type is not move constructible");
    }}
  {
    static_assert(sizeof(T_) <= Size, "insufficient size");
    static_assert(Alignment % alignof(T_) == 0, "bad alignment");
  }

  constexpr local_storage(const local_storage& other)
  : ptr{other.ptr ? other.copy(data, other.ptr) : nullptr},
    del{other.del},
    copy{other.copy},
    move{other.move}
  {
  }

  constexpr local_storage& operator=(const local_storage& other)
  {
    if (other.ptr != ptr) {
      reset();
      ptr   = other.ptr ? other.copy(data, other.ptr) : nullptr;
      del   = other.del;
      copy  = other.copy;
      move  = other.move;
    }
    return *this;
  }

  constexpr local_storage(local_storage&& other)
  : ptr{other.ptr ? other.move(data, other.ptr) : nullptr},
    del{other.del},
    copy{other.copy},
    move{other.move}
  {
  }

  constexpr local_storage& operator=(local_storage&& other)
  {
    if (other.ptr != ptr) {
      reset();
      ptr   = other.ptr ? other.move(data, other.ptr) : nullptr;
      del   = other.del;
      copy  = other.copy;
      move  = other.move;
    }
    return *this;
  }

  ~local_storage()
  {
    reset();
  }

  constexpr void reset() noexcept
  {
    if (ptr)
      del(data);
    ptr = nullptr;
  }

  mem_t data;
  void* ptr                               = nullptr;
  void  (*del)(mem_t&)                    = nullptr;
  void* (*copy)(mem_t& mem, const void*)  = nullptr;
  void* (*move)(mem_t& mem, void*)        = nullptr;
};

template <std::size_t Size, std::size_t Alignment = 8>
struct sbo_storage
{
  template<typename T_>
  struct type_fits : std::integral_constant<bool, sizeof(T_) <= Size && Alignment % alignof(T_) == 0>{};

  using mem_t = std::aligned_storage_t<Size, Alignment>;

  template <
    class T,
    class T_ = std::decay_t<T>,
    std::enable_if_t<!std::is_same_v<T_,sbo_storage>, bool> = true,
    std::enable_if_t<type_fits<T_>::value, bool> = true
  >
  constexpr explicit sbo_storage(T &&t) noexcept(std::is_nothrow_constructible_v<T_,T&&>)
  : ptr{new (&data) T_(std::forward<T>(t))},
    del{[](mem_t& self_mem, void*) {
      reinterpret_cast<T_ *>(&self_mem)->~T_();
    }},
    copy{[](mem_t& self_mem, const void* other) -> void* {
      if constexpr(std::is_copy_constructible_v<T_>)
        return new (&self_mem) T_(*reinterpret_cast<const T_ *>(other));
      else
        throw std::runtime_error("sbo_storage : erased type is not copy constructible");
    }},
    move{[](mem_t& self_mem, void*& other) -> void* {
      if constexpr(std::is_move_constructible_v<T_>)
        return new (&self_mem) T_(std::move(*reinterpret_cast<T_ *>(other)));
      else
        throw std::runtime_error("sbo_storage : erased type is not move constructible");
    }}
  {
  }

  template <
    class T,
    class T_ = std::decay_t<T>,
    std::enable_if_t<!std::is_same_v<T_,sbo_storage>, bool> = true,
    std::enable_if_t<!type_fits<T_>::value, bool> = true
  >
  constexpr explicit sbo_storage(T &&t) noexcept(std::is_nothrow_constructible_v<T_,T&&>)
  : ptr{new T_(std::forward<T>(t))},
    del{[](mem_t&, void* self_ptr) {
      delete reinterpret_cast<T_ *>(self_ptr);
    }},
    copy{[](mem_t&, const void* other) -> void* {
      if constexpr(std::is_copy_constructible_v<T_>)
        return new T_(*reinterpret_cast<const T_*>(other));
      else
        throw std::runtime_error("dynamic_storage : erased type is not copy constructible");
    }},
    move{[](mem_t&, void*& other) {
      return detail::exchange(other, nullptr);
    }}
  {
  }

  constexpr sbo_storage(const sbo_storage& other)
    : ptr{other.ptr ? other.copy(data, other.ptr) : nullptr},
      del{other.del},
      copy{other.copy},
      move{other.move}
  {
  }

  constexpr sbo_storage& operator=(const sbo_storage& other)
  {
    if (other.ptr != ptr) {
      reset();
      ptr   = other.ptr ? other.copy(data, other.ptr) : nullptr;
      del   = other.del;
      copy  = other.copy;
      move  = other.move;
    }
    return *this;
  }

  constexpr sbo_storage(sbo_storage&& other)
    : ptr{other.ptr ? other.move(data, other.ptr) : nullptr},
      del{other.del},
      copy{other.copy},
      move{other.move}
  {
  }

  constexpr sbo_storage& operator=(sbo_storage&& other)
  {
    if (other.ptr != ptr) {
      reset();
      ptr   = other.ptr ? other.move(data, other.ptr) : nullptr;
      del   = other.del;
      copy  = other.copy;
      move  = other.move;
    }
    return *this;
  }

  ~sbo_storage()
  {
    reset();
  }

  constexpr void reset() noexcept
  {
    if (ptr)
      del(data, ptr);
    ptr = nullptr;
  }

  mem_t data;
  void* ptr                           = nullptr;
  void  (*del)(mem_t&, void*)         = nullptr;
  void* (*copy)(mem_t&, const void*)  = nullptr;
  void* (*move)(mem_t&, void*&)       = nullptr;
};

namespace detail {
// The interface is part of the type, so that each interface gets its own
// static_vtable. Custom vtables can still take a std::integral_constant.
template <class I, std::size_t Size>
struct vtable_size : std::integral_constant<std::size_t, Size> {};
}  // namespace detail

class static_vtable {
  using ptr_t = void *;

 public:
  template <class T, class TSize>
  explicit static_vtable(T &&, ptr_t *&vtable, TSize) noexcept {
    static ptr_t vt[TSize::value]{};
    vtable = vt;
  }
};

namespace detail {
struct poly_base {
  void** vptr = nullptr;
  virtual ~poly_base() = default;
  virtual void* ptr() const noexcept = 0;
};

// Shows te::call for which interface a te::poly was made
template <class I>
struct poly_base_of : poly_base {};

// Has the same base classes as te::poly and no members, so it is larger than
// needed if the interface is not at the address of poly_base. The size of I
// shows a base class that I has twice. An interface that derives from its own
// te::poly is not complete here, and it is not a base class of te::poly.
template <class I, bool = is_complete<I>{}>
struct is_interface : std::true_type {};

template <class I>
struct is_interface<I, true> {
  struct BOOST_TE_EMPTY_BASES probe : poly_base, I {};
  static constexpr bool value =
      std::is_empty_v<I> && sizeof(I) == alignof(I) &&
      sizeof(probe) == (sizeof(poly_base) > alignof(I) ? sizeof(poly_base)
                                                       : alignof(I));
};
}  // namespace detail

template <
  class I,
  class TStorage = dynamic_storage,
  class TVtable = static_vtable
>
class BOOST_TE_EMPTY_BASES poly
           : detail::poly_base_of<I>,
             public std::conditional_t<detail::is_complete<I>{}, I,
                                       detail::type_list<I> > {
 public:
  template <
    class T,
    class T_ = std::decay_t<T>,
    std::enable_if_t<!std::is_same_v<T_, poly>, bool> = true
  >
  constexpr poly(T &&t) // cppcheck-suppress noExplicitConstructor
      noexcept(std::is_nothrow_constructible_v<T_,T&&>)
      : poly{std::forward<T>(t),
             detail::type_list<decltype(detail::requires__<I>(bool{}))>{}} {}

  constexpr poly(poly const &)
      noexcept(std::is_nothrow_copy_constructible_v<TStorage>) = default;
  constexpr poly &operator=(poly const &)
      noexcept(std::is_nothrow_copy_constructible_v<TStorage>) = default;
  constexpr poly(poly &&)
      noexcept(std::is_nothrow_move_constructible_v<TStorage>) = default;
  constexpr poly &operator=(poly &&)
      noexcept(std::is_nothrow_move_constructible_v<TStorage>) = default;

 private:

  template <
    class T,
    class T_ = std::decay_t<T>,
    class TRequires
  >
  constexpr explicit poly(T &&t, const TRequires) noexcept(std::is_nothrow_constructible_v<T_,T&&>)
      : poly{std::forward<T>(t),
             std::make_index_sequence<detail::table_size<I>()>{}} {}

  template <
    class T,
    class T_ = std::decay_t<T>,
    std::size_t... Ns
  >
  constexpr explicit poly(T &&t, std::index_sequence<Ns...>) noexcept(std::is_nothrow_constructible_v<T_,T&&>)
      : detail::poly_base_of<I>{},
        vtable{std::forward<T>(t),
               static_cast<detail::poly_base_of<I> &>(*this).vptr,
               detail::vtable_size<I, sizeof...(Ns)>{}},
        storage{std::forward<T>(t)} {
    static_assert(sizeof...(Ns) > 0);
    static_assert(detail::is_interface<I>::value,
                  "te::poly<I>: the interface must be an empty class: no data and no virtual functions. With the Microsoft ABI, an interface with two or more base classes also needs __declspec(empty_bases)");
    static_assert(std::is_destructible_v<T_>, "type must be desctructible");
    static_assert(std::is_copy_constructible_v<T_> ||
                  std::is_move_constructible_v<T_>,
                  "type must be either copyable or moveable");
    (init<Ns + 1, std::decay_t<T> >(
         decltype(get(detail::mappings<I, Ns + 1>{})){}),
     ...);
  }

  // The function in the table must return exactly R, because call_impl calls it
  // through a pointer to a function that returns R
  template <std::size_t N, class T, class R, class TExpr, class... TArgs>
  constexpr void init(
      detail::type_list<detail::type_list<R>, TExpr, TArgs...>) noexcept {
    using result_t = decltype(detail::expr_wrapper<TExpr>{}(
        std::declval<T &>(), std::declval<TArgs &>()...));
    // is_convertible is false for a type that can be neither copied nor moved
    static_assert(std::is_void_v<R> ||
                      std::is_same_v<std::remove_cv_t<result_t>,
                                     std::remove_cv_t<R>> ||
                      std::is_convertible_v<result_t, R>,
                  "te::call<R>: the erased function does not return a type that converts to R");
    static_assert(!std::is_reference_v<R> ||
                      detail::binds_directly<result_t, R>,
                  "te::call<R>: R is a reference, but the erased function returns a temporary");
    auto const function = +[](void *self, TArgs... args) -> R {
      if constexpr (std::is_void_v<R>) {
        static_cast<void>(
            detail::expr_wrapper<TExpr>{}(*static_cast<T *>(self), args...));
      } else {
        return detail::expr_wrapper<TExpr>{}(*static_cast<T *>(self), args...);
      }
    };
    static_cast<detail::poly_base_of<I> &>(*this).vptr[N - 1] =
        reinterpret_cast<void *>(function);
  }

  void* ptr() const noexcept
  {
    if constexpr(std::is_same_v<TStorage, shared_storage>)
      return storage.ptr.get();
    else
      return storage.ptr;
  }

  TStorage storage;
  TVtable vtable;
};

namespace detail {
template <
  class I,
  std::size_t N,
  class R,
  class TExpr,
  class... Ts
>
constexpr decltype(auto) call_impl(
  const poly_base &self,
  std::integral_constant<std::size_t, N>,
  type_list<R>,
  const TExpr,
  Ts &&... args
)
{
  // N makes the question new for each te::call. Without it the compiler repeats
  // the answer from before the functions were counted.
  static_assert(mappings_size<counted<I>, std::integral_constant<std::size_t, N> >() == 0,
                "te: this te::call is compiled after the function table of its interface got its size, so its function is missing in the table");
  void(typename mappings<I, N>::template set<type_list<type_list<R>, TExpr, Ts...> >{});
  return reinterpret_cast<R (*)(void *, Ts...)>(self.vptr[N - 1])(
      self.ptr(), std::forward<Ts>(args)...);
}

template <class I, class T, std::size_t... Ns>
constexpr auto extends_impl(std::index_sequence<Ns...>) noexcept {
  (void(typename mappings<T, Ns + 1>::template set<decltype(
            get(mappings<I, Ns + 1>{}))>{}),
   ...);
}

template <class T, class R, class TExpr, class... Ts>
constexpr auto requires_impl(type_list<type_list<R>, TExpr, Ts...>)
    -> decltype(&TExpr::template operator()<T, Ts...>);

template <class I, class T, std::size_t... Ns>
constexpr auto requires_impl(std::index_sequence<Ns...>) -> type_list<
    decltype(requires_impl<I>(decltype(get(mappings<T, Ns + 1>{})){}))...>;
}  // namespace detail

template <
  class R = void,
  std::size_t N = 0,
  class TExpr,
  class I,
  class... Ts
>
constexpr decltype(auto) call(
  const TExpr expr,
  const I &self,
  Ts &&... args)
{
  static_assert(std::is_empty<TExpr>{});
  // The functions of every class are numbered on their own. The numbers of
  // te::poly<I>, or of a class that derives from another te::poly, do not fit
  // the table.
  static_assert(!std::is_base_of_v<detail::poly_base, I> ||
                    std::is_base_of_v<detail::poly_base_of<I>, I>,
                "te::call: 'self' must be *this of the interface, not a te::poly and not a class derived from another te::poly");
  static_assert(std::is_base_of_v<detail::poly_base, I> || std::is_empty_v<I>,
                "te::call: 'self' must be *this of the interface, not the erased object, and the interface must be an empty class: no data and no virtual functions");
  return detail::call_impl<I>(
    reinterpret_cast<const detail::poly_base &>(self),
    std::integral_constant<std::size_t, detail::mappings_size<I, class call>() + 1>{},
    detail::type_list<R>{},
    expr,
    std::forward<Ts>(args)...
  );
}

template <class I, class T>
constexpr auto extends(const T &) noexcept {
  detail::extends_impl<I, T>(
      std::make_index_sequence<detail::mappings_size<I, T>()>{});
}

#if defined(__cpp_concepts)
template <class I, class T>
concept var = requires {
  detail::requires_impl<I, T>(
      std::make_index_sequence<detail::mappings_size<T, I>()>{});
};

template <class I, class T>
concept conceptify = requires {
  detail::requires_impl<I, T>(
      std::make_index_sequence<detail::mappings_size<T, I>()>{});
};
#endif

}  // namespace v1
}  // namespace te
}  // namespace ext
}  // namespace boost

#undef BOOST_TE_EMPTY_BASES

#if !defined(REQUIRES)
#define REQUIRES(R, name, ...)                                     \
  R {                                                              \
    return ::te::call<R>(                                          \
        [](auto&& self, auto&&... args) -> decltype(               \
            self.name(std::forward<decltype(args)>(args)...)) {    \
          return self.name(std::forward<decltype(args)>(args)...); \
        },                                                         \
        *this, ##__VA_ARGS__);                                     \
  }
#endif

#endif
