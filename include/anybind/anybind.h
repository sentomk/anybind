/*
 * anybind: modern C++ bindings for every Node-API runtime.
 * SPDX-License-Identifier: MIT
 */
#pragma once

#ifndef NAPI_VERSION
#define NAPI_VERSION 8
#endif
#include <node_api.h>
#if NAPI_VERSION < 8
#error "anybind requires NAPI_VERSION >= 8"
#endif
#include <stddef.h>
#include <stdint.h>

#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <exception>
#include <functional>
#include <future>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#define ANYBIND_VERSION_MAJOR 0
#define ANYBIND_VERSION_MINOR 0
#define ANYBIND_VERSION_PATCH 1

/*
 * ANYBIND_CHECK_THREADS: abort with a clear message when a `ref<T>` is created,
 * moved or destroyed on a thread other than its environment's JS thread.
 * On by default in builds without NDEBUG; define it to 0 or 1 to override.
 */
#ifndef ANYBIND_CHECK_THREADS
#ifdef NDEBUG
#define ANYBIND_CHECK_THREADS 0
#else
#define ANYBIND_CHECK_THREADS 1
#endif
#endif

/*
 * ANYBIND_NO_RUNTIME_DTS: omit TypeScript declaration generation and the
 * hidden `__anybind_dts__` export from the compiled `.node` addon to reduce
 * compile time and binary size. Use together with build-time stub generation
 * (`anybind_generate_dts`), which compiles a separate stubgen target with
 * runtime DTS enabled. Off (0) by default.
 */
#if defined(ANYBIND_STUBGEN) && ANYBIND_STUBGEN
#undef ANYBIND_NO_RUNTIME_DTS
#define ANYBIND_NO_RUNTIME_DTS 0
#elif !defined(ANYBIND_NO_RUNTIME_DTS)
#define ANYBIND_NO_RUNTIME_DTS 0
#endif

#if defined(__GNUC__) || defined(__clang__)
#define ANYBIND_COLD __attribute__((noinline, cold))
#elif defined(_MSC_VER)
#define ANYBIND_COLD __declspec(noinline)
#else
#define ANYBIND_COLD
#endif

namespace anybind {

/**
 * Thrown when a JavaScript exception is already pending.
 * Unwinds back to the JS boundary without raising a second error.
 */
class error_already_set : public std::exception {
 public:
  const char* what() const noexcept override { return "a JavaScript exception is pending"; }
};

/** Throw this from bound code to raise a JavaScript TypeError. */
class type_error : public std::runtime_error {
 public:
  explicit type_error(const std::string& message) : std::runtime_error(message) {}
  explicit type_error(const char* message) : std::runtime_error(message) {}
};

/**
 * An exception thrown by a JavaScript callback, carried as C++ data so it can cross
 * threads. A `threadsafe_function` raises it when its callback throws.
 *
 * When it reaches JavaScript again (thrown from bound code, or rejecting the
 * `Promise` of `anybind::async`), it becomes an error of the same kind:
 * `TypeError` and `RangeError` keep their class, other errors keep their `name`,
 * and the original `stack` is kept. Other properties of the original are not.
 */
class js_error : public std::runtime_error {
  struct state {
    std::string name;
    std::string message;
    std::string stack;
  };

 public:
  js_error(std::string name, std::string message, std::string stack = {})
      : std::runtime_error(message),
        state_(std::make_shared<const state>(
            state{std::move(name), std::move(message), std::move(stack)})) {}

  js_error(const js_error&) noexcept = default;
  js_error& operator=(const js_error&) noexcept = default;

  const char* what() const noexcept override { return state_->message.c_str(); }
  /** The error's `name`, such as `"TypeError"`; empty if a non-error value was thrown. */
  const std::string& name() const noexcept { return state_->name; }
  /** The error's `message`, or the thrown value as a string. */
  const std::string& message() const noexcept { return state_->message; }
  /** The error's `stack`, or empty if it had none. */
  const std::string& stack() const noexcept { return state_->stack; }

 private:
  std::shared_ptr<const state> state_;
};

/**
 * Documentation for a binding, emitted as a JSDoc comment in the generated `.d.ts`.
 * Pass it directly after the bound callable (`m.def("f", f, anybind::doc("..."))`),
 * constructor signature, property accessors, or class name.
 */
struct doc {
  const char* text;

  constexpr explicit doc(const char* text) : text(text) {}
};

/** Named argument paired with a default value (created via `arg("x") = value`). */
template <typename T>
struct arg_v {
  const char* name;
  T value;
  const char* description = nullptr;
};

/** Names a function parameter in `module_::def`, optionally with a default value. */
struct arg {
  const char* name;
  /* Text of the parameter's `@param` tag, set with `doc()`. */
  const char* description = nullptr;

  constexpr explicit arg(const char* name) : name(name) {}

  /** Documents the parameter with a JSDoc `@param` tag: `"x"_a.doc("...") = 1`. */
  constexpr arg doc(const char* text) const {
    arg documented = *this;
    documented.description = text;
    return documented;
  }

  template <typename T>
  arg_v<std::decay_t<T>> operator=(T&& value) const {
    return arg_v<std::decay_t<T>>{name, std::forward<T>(value), description};
  }
};

namespace literals {
inline arg operator""_a(const char* name, size_t) { return arg(name); }
}  // namespace literals

/* === TypeScript type descriptors (internal) === */

namespace detail {
namespace ts {

struct void_ {};
struct boolean {};
struct number {};
struct bigint {};
struct string {};
struct null {};
struct undefined {};
struct unknown {};
struct never {};
/* The built-in `Date` class. */
struct date {};
/* The built-in `Int8Array` class. */
struct int8_array {};
/* The built-in `Uint8Array` class, which Node.js `Buffer` extends. */
struct uint8_array {};
/* The built-in `Uint8ClampedArray` class. */
struct uint8_clamped_array {};
/* The built-in `Int16Array` class. */
struct int16_array {};
/* The built-in `Uint16Array` class. */
struct uint16_array {};
/* The built-in `Int32Array` class. */
struct int32_array {};
/* The built-in `Uint32Array` class. */
struct uint32_array {};
/* The built-in `Float32Array` class. */
struct float32_array {};
/* The built-in `Float64Array` class. */
struct float64_array {};
/* The built-in `BigInt64Array` class. */
struct bigint64_array {};
/* The built-in `BigUint64Array` class. */
struct biguint64_array {};
/* Any typed array or `DataView` (the built-in `ArrayBufferView` interface). */
struct array_buffer_view {};
/* The built-in `ArrayBuffer` class. */
struct array_buffer {};

/*
 * Literal type: supports `bool`, integral types, and `const char*` pointing to
 * a namespace-scope `constexpr char[]` (C++17 NTTP).
 */
template <auto V>
struct literal {
  static constexpr auto value = V;
};

template <typename T>
struct array {};

/* The built-in `Promise<T>` class. */
template <typename T>
struct promise {};

template <typename... Ts>
struct tuple {};

template <typename... Ts>
struct union_ {};

template <typename K, typename V>
struct record {};

template <const char* Name, typename Type, bool Optional = false>
struct field {
  static constexpr const char* name = Name;
  using type = Type;
  static constexpr bool optional = Optional;
};

template <typename... Fields>
struct object {};

/* Rest parameter inside `ts::function`, rendered as `...args: T[]`. */
template <typename T>
struct rest {};

template <typename Sig>
struct function;

template <typename R, typename... Args>
struct function<R(Args...)> {};

/* Placeholder for a bound C++ class `T`; resolved via the runtime registry. */
template <typename T>
struct bound {};

/* Type whose TypeScript representation differs in parameter vs return position. */
template <typename In, typename Out>
struct io {};

}  // namespace ts
}  // namespace detail

/**
 * A 64-bit integer that converts to and from a JavaScript `bigint`, keeping
 * full precision. Plain 64-bit integers convert to `number` instead.
 *
 *  m.def("hash", [](const std::string& s) { return anybind::bigint<uint64_t>(xxh64(s)); });
 */
template <typename T>
struct bigint {
  static_assert(std::is_integral_v<T> && !std::is_same_v<T, bool> && sizeof(T) == 8,
                "anybind::bigint<T>: T must be a 64-bit integer type such as int64_t or uint64_t");

  T value{};

  constexpr bigint() noexcept = default;
  constexpr bigint(T v) noexcept : value(v) {}
  constexpr operator T() const noexcept { return value; }
};

template <typename Byte>
class basic_bytes_view;
using bytes_view = basic_bytes_view<const uint8_t>;
using mutable_bytes_view = basic_bytes_view<uint8_t>;

/**
 * Binary data, copied from any typed array, `DataView` or `ArrayBuffer` (including a
 * Node.js `Buffer`) and returned as a new `Uint8Array`. A `std::string` is always text
 * and a `std::vector<uint8_t>` is an array of numbers, so use this for raw bytes.
 *
 *  m.def("compress", [](const anybind::bytes& in) { return anybind::bytes(zip(in.view())); });
 */
class bytes {
 public:
  using value_type = uint8_t;

  bytes() = default;
  explicit bytes(std::vector<uint8_t> data) noexcept : data_(std::move(data)) {}
  bytes(const void* data, size_t size) : data_(size) {
    if (size > 0) std::memcpy(data_.data(), data, size);
  }
  explicit bytes(std::string_view data) : bytes(data.data(), data.size()) {}
  explicit bytes(bytes_view data);

  uint8_t* data() noexcept { return data_.data(); }
  const uint8_t* data() const noexcept { return data_.data(); }
  size_t size() const noexcept { return data_.size(); }
  size_t byte_length() const noexcept { return data_.size(); }
  bool empty() const noexcept { return data_.empty(); }
  uint8_t* begin() noexcept { return data_.data(); }
  uint8_t* end() noexcept { return data_.data() + data_.size(); }
  const uint8_t* begin() const noexcept { return data_.data(); }
  const uint8_t* end() const noexcept { return data_.data() + data_.size(); }
  uint8_t& operator[](size_t index) noexcept { return data_[index]; }
  const uint8_t& operator[](size_t index) const noexcept { return data_[index]; }

  /** The bytes as characters, for C++ APIs that take binary data as a string view. */
  std::string_view view() const noexcept {
    return {reinterpret_cast<const char*>(data_.data()), data_.size()};
  }
  std::vector<uint8_t>& vector() noexcept { return data_; }
  const std::vector<uint8_t>& vector() const noexcept { return data_; }

  friend bool operator==(const bytes& a, const bytes& b) { return a.data_ == b.data_; }
  friend bool operator!=(const bytes& a, const bytes& b) { return a.data_ != b.data_; }

 private:
  std::vector<uint8_t> data_;
};

/**
 * Non-owning, zero-copy view of raw bytes backed by any typed array, `DataView`,
 * `ArrayBuffer`, or Node.js `Buffer`. Valid only while the JS call is active and
 * the underlying `ArrayBuffer` is not detached.
 *
 * Use `anybind::bytes_view` for read-only access and `anybind::mutable_bytes_view`
 * for in-place writes. Returning a view allocates a new `Uint8Array` copy.
 */
template <typename Byte>
class basic_bytes_view {
  static_assert(std::is_same_v<Byte, uint8_t> || std::is_same_v<Byte, const uint8_t>,
                "anybind::basic_bytes_view<Byte>: Byte must be uint8_t or const uint8_t");

 public:
  using value_type = Byte;
  static constexpr size_t npos = static_cast<size_t>(-1);

  basic_bytes_view() noexcept = default;
  basic_bytes_view(Byte* data, size_t size) noexcept : data_(data), size_(size) {}

  template <typename Other,
            std::enable_if_t<std::is_const_v<Byte> && std::is_same_v<Other, uint8_t>, int> = 0>
  basic_bytes_view(basic_bytes_view<Other> other) noexcept
      : data_(other.data()), size_(other.size()) {}

  template <typename B = Byte, std::enable_if_t<std::is_const_v<B>, int> = 0>
  basic_bytes_view(const bytes& other) noexcept : data_(other.data()), size_(other.size()) {}

  template <typename B = Byte, std::enable_if_t<!std::is_const_v<B>, int> = 0>
  basic_bytes_view(bytes& other) noexcept : data_(other.data()), size_(other.size()) {}

  template <typename B = Byte, std::enable_if_t<std::is_const_v<B>, int> = 0>
  explicit basic_bytes_view(std::string_view data) noexcept
      : data_(reinterpret_cast<const uint8_t*>(data.data())), size_(data.size()) {}

  Byte* data() const noexcept { return data_; }
  size_t size() const noexcept { return size_; }
  size_t byte_length() const noexcept { return size_; }
  bool empty() const noexcept { return size_ == 0; }
  Byte* begin() const noexcept { return data_; }
  Byte* end() const noexcept { return data_ ? data_ + size_ : nullptr; }
  Byte& operator[](size_t index) const noexcept { return data_[index]; }

  /** The bytes as characters, for C++ APIs that take binary data as a string view. */
  std::string_view view() const noexcept { return {reinterpret_cast<const char*>(data_), size_}; }

  basic_bytes_view subspan(size_t offset, size_t count = npos) const {
    if (offset > size_)
      throw std::out_of_range("anybind::bytes_view::subspan: offset out of range");
    const size_t remaining = size_ - offset;
    const size_t len = count < remaining ? count : remaining;
    return basic_bytes_view(data_ ? data_ + offset : nullptr, len);
  }

 private:
  Byte* data_ = nullptr;
  size_t size_ = 0;
};

inline bytes::bytes(bytes_view data) : bytes(data.data(), data.size()) {}

/**
 * Non-owning, zero-copy view of a JavaScript `ArrayBuffer`. Rejects typed arrays
 * and `DataView` (use `bytes_view` or `typed_array<T>` for those) as well as
 * detached `ArrayBuffer` instances. Returning a view copies into a new `ArrayBuffer`.
 */
template <typename Byte>
class basic_array_buffer {
  static_assert(std::is_same_v<Byte, uint8_t> || std::is_same_v<Byte, const uint8_t>,
                "anybind::basic_array_buffer<Byte>: Byte must be uint8_t or const uint8_t");

 public:
  using value_type = Byte;
  static constexpr size_t npos = static_cast<size_t>(-1);
  basic_array_buffer() noexcept = default;
  basic_array_buffer(Byte* data, size_t size) noexcept : data_(data), size_(size) {}
  template <typename Other,
            std::enable_if_t<std::is_const_v<Byte> && std::is_same_v<Other, uint8_t>, int> = 0>
  basic_array_buffer(basic_array_buffer<Other> other) noexcept
      : data_(other.data()), size_(other.size()) {}
  Byte* data() const noexcept { return data_; }
  size_t size() const noexcept { return size_; }
  size_t byte_length() const noexcept { return size_; }
  bool empty() const noexcept { return size_ == 0; }
  Byte* begin() const noexcept { return data_; }
  Byte* end() const noexcept { return data_ ? data_ + size_ : nullptr; }
  Byte& operator[](size_t index) const noexcept { return data_[index]; }
  bytes_view as_bytes() const noexcept { return {data_, size_}; }
  template <typename B = Byte, std::enable_if_t<!std::is_const_v<B>, int> = 0>
  mutable_bytes_view as_writable_bytes() const noexcept {
    return {data_, size_};
  }
  basic_array_buffer subspan(size_t offset, size_t count = npos) const {
    if (offset > size_) {
      throw std::out_of_range("anybind::array_buffer::subspan: offset out of range");
    }
    const size_t remaining = size_ - offset;
    const size_t len = count < remaining ? count : remaining;
    return basic_array_buffer(data_ ? data_ + offset : nullptr, len);
  }

 private:
  Byte* data_ = nullptr;
  size_t size_ = 0;
};

using array_buffer = basic_array_buffer<uint8_t>;
using const_array_buffer = basic_array_buffer<const uint8_t>;
namespace detail {
/*
 * Element traits for `typed_array<T>`. Integers map by size and signedness, so
 * `long`, `long long` and `size_t` work wherever they match a typed array,
 * whichever of them `int64_t` and `uint64_t` alias on a platform. Character
 * types and `bool` are excluded: they are text or flags, not numbers.
 */
template <typename T>
inline constexpr bool is_character_type_v =
    std::is_same_v<T, char> || std::is_same_v<T, wchar_t> || std::is_same_v<T, char16_t> ||
    std::is_same_v<T, char32_t>
#if defined(__cpp_char8_t)
    || std::is_same_v<T, char8_t>
#endif
    ;

template <typename T>
inline constexpr bool typed_array_integer_v =
    std::is_integral_v<T> && !std::is_same_v<T, bool> && !is_character_type_v<T>;

template <napi_typedarray_type Kind, typename Ts>
struct typed_array_kind {
  static constexpr bool supported = true;
  static constexpr napi_typedarray_type napi_type = Kind;
  using ts = Ts;
};

/*
 * Traits of an unsupported element type. They are complete, so code that names
 * `ts` or `napi_type` before `typed_array<T>`'s static_assert runs (MSVC does in
 * the type caster) still reaches that assertion instead of a lookup error.
 */
struct typed_array_unsupported {
  static constexpr bool supported = false;
  static constexpr napi_typedarray_type napi_type = napi_uint8_array;
  using ts = anybind::detail::ts::never;
  static constexpr const char* ts_name = "";
};

template <size_t Size, bool Signed>
struct typed_array_int : typed_array_unsupported {};
template <>
struct typed_array_int<1, true>
    : typed_array_kind<napi_int8_array, anybind::detail::ts::int8_array> {
  static constexpr const char* ts_name = "Int8Array";
};
template <>
struct typed_array_int<1, false>
    : typed_array_kind<napi_uint8_array, anybind::detail::ts::uint8_array> {
  static constexpr const char* ts_name = "Uint8Array";
};
template <>
struct typed_array_int<2, true>
    : typed_array_kind<napi_int16_array, anybind::detail::ts::int16_array> {
  static constexpr const char* ts_name = "Int16Array";
};
template <>
struct typed_array_int<2, false>
    : typed_array_kind<napi_uint16_array, anybind::detail::ts::uint16_array> {
  static constexpr const char* ts_name = "Uint16Array";
};
template <>
struct typed_array_int<4, true>
    : typed_array_kind<napi_int32_array, anybind::detail::ts::int32_array> {
  static constexpr const char* ts_name = "Int32Array";
};
template <>
struct typed_array_int<4, false>
    : typed_array_kind<napi_uint32_array, anybind::detail::ts::uint32_array> {
  static constexpr const char* ts_name = "Uint32Array";
};
template <>
struct typed_array_int<8, true>
    : typed_array_kind<napi_bigint64_array, anybind::detail::ts::bigint64_array> {
  static constexpr const char* ts_name = "BigInt64Array";
};
template <>
struct typed_array_int<8, false>
    : typed_array_kind<napi_biguint64_array, anybind::detail::ts::biguint64_array> {
  static constexpr const char* ts_name = "BigUint64Array";
};

template <typename T, typename = void>
struct typed_array_traits : typed_array_unsupported {};
template <typename T>
struct typed_array_traits<T, std::enable_if_t<typed_array_integer_v<T>>>
    : typed_array_int<sizeof(T), std::is_signed_v<T>> {};
template <>
struct typed_array_traits<float>
    : typed_array_kind<napi_float32_array, anybind::detail::ts::float32_array> {
  static constexpr const char* ts_name = "Float32Array";
};
template <>
struct typed_array_traits<double>
    : typed_array_kind<napi_float64_array, anybind::detail::ts::float64_array> {
  static constexpr const char* ts_name = "Float64Array";
};
}  // namespace detail

/**
 * Non-owning, zero-copy view of a JavaScript TypedArray whose element type is `T`
 * (optionally `const`). `typed_array<uint8_t>` and `typed_array<const uint8_t>`
 * also accept a Node.js `Buffer`. Valid only while the JS call is active and the
 * underlying `ArrayBuffer` is not detached.
 *
 *  m.def("scale", [](anybind::typed_array<float> xs, float k) {
 *    for (float& x : xs) x *= k;
 *  });
 */
#define ANYBIND_DETAIL_TYPED_ARRAY_ELEMENT_ERROR                                   \
  "anybind::typed_array<T>: T must be a supported TypedArray element type (an 8, " \
  "16, 32 or 64-bit integer, float or double, optionally const; not bool or a "    \
  "character type)"

template <typename T>
class typed_array {
  static_assert(detail::typed_array_traits<std::remove_const_t<T>>::supported &&
                    !std::is_volatile_v<T>,
                ANYBIND_DETAIL_TYPED_ARRAY_ELEMENT_ERROR);

 public:
  using element_type = T;
  using value_type = std::remove_const_t<T>;
  static constexpr size_t npos = static_cast<size_t>(-1);
  typed_array() noexcept = default;
  typed_array(T* data, size_t size) noexcept : data_(data), size_(size) {}
  template <typename Other,
            std::enable_if_t<std::is_const_v<T> && std::is_same_v<Other, value_type>, int> = 0>
  typed_array(typed_array<Other> other) noexcept : data_(other.data()), size_(other.size()) {}
  T* data() const noexcept { return data_; }
  size_t size() const noexcept { return size_; }
  size_t byte_length() const noexcept { return size_ * sizeof(value_type); }
  bool empty() const noexcept { return size_ == 0; }
  T* begin() const noexcept { return data_; }
  T* end() const noexcept { return data_ ? data_ + size_ : nullptr; }
  T& operator[](size_t index) const noexcept { return data_[index]; }
  bytes_view as_bytes() const noexcept {
    return {reinterpret_cast<const uint8_t*>(data_), byte_length()};
  }
  template <typename U = T, std::enable_if_t<!std::is_const_v<U>, int> = 0>
  mutable_bytes_view as_writable_bytes() const noexcept {
    return {reinterpret_cast<uint8_t*>(data_), byte_length()};
  }
  typed_array subspan(size_t offset, size_t count = npos) const {
    if (offset > size_) {
      throw std::out_of_range("anybind::typed_array::subspan: offset out of range");
    }
    const size_t remaining = size_ - offset;
    const size_t len = count < remaining ? count : remaining;
    return typed_array(data_ ? data_ + offset : nullptr, len);
  }

 private:
  T* data_ = nullptr;
  size_t size_ = 0;
};

/** Selects the C++ constructor taking Args... for a class binding. */
template <typename... Args>
struct init {};

/**
 * Marks a `class_<T>` as not constructible from JavaScript (for abstract base
 * classes or factory-created handles). Calling `new Class()` (or `super()` from
 * a JavaScript subclass) throws a `TypeError`; instances can only be created by
 * C++ factories or bound C++ derived classes using `.base<T>()`. The generated
 * `.d.ts` emits `protected constructor();` so bound derived classes can extend
 * the base type while direct construction is rejected.
 *
 *  anybind::class_<Shape>(m, "Shape", anybind::no_init).def("area", &Shape::area);
 */
struct no_init_t {
  explicit constexpr no_init_t() = default;
};
inline constexpr no_init_t no_init{};

/**
 * Marks an `enum_<E>` as a set of bit flags: any integer combination of its
 * values converts in both directions, and its TypeScript type is `number`.
 *
 *  anybind::enum_<Perm>(m, "Perm", anybind::flags).value("Read", Perm::Read);
 */
struct flags_t {
  explicit constexpr flags_t() = default;
};
inline constexpr flags_t flags{};

/** Selects how a returned bound-class object is owned by JavaScript. */
struct return_value_policy {
  struct tag {};
  struct automatic_t : tag {};
  struct take_ownership_t : tag {};
  struct reference_t : tag {};
  struct reference_internal_t : tag {};
  struct copy_t : tag {};
  struct move_t : tag {};
  static constexpr automatic_t automatic{};
  static constexpr take_ownership_t take_ownership{};
  static constexpr reference_t reference{};
  static constexpr reference_internal_t reference_internal{};
  static constexpr copy_t copy{};
  static constexpr move_t move{};
};

class module_;

namespace detail {

template <typename T>
constexpr T min_val(T a, T b) noexcept {
  return b < a ? b : a;
}

template <typename T>
constexpr T max_val(T a, T b) noexcept {
  return a < b ? b : a;
}

template <typename T>
using intrinsic_t = std::remove_cv_t<std::remove_reference_t<T>>;

template <typename... T>
struct type_list {};

template <typename T>
struct type_tag {
  using type = T;
};

template <typename T>
struct is_std_optional : std::false_type {};

template <typename T>
struct is_std_optional<std::optional<T>> : std::true_type {};

/*
 * Unique address per type. The tag must stay mutable: identical read-only
 * objects may be folded into one by MSVC `/OPT:ICF` or lld `--icf=all`
 * (Release defaults), which would give every type the same ID.
 */
template <typename T>
inline const void* type_id() noexcept {
  static char tag;
  return &tag;
}

/*
 * JS value kinds, as a bit set. Used to skip overloads whose parameters cannot
 * accept an argument before converting anything (see `overload_set`).
 */
namespace js_kind {
constexpr uint32_t undefined = 1u << 0;
constexpr uint32_t null = 1u << 1;
constexpr uint32_t boolean = 1u << 2;
constexpr uint32_t number = 1u << 3;
constexpr uint32_t string = 1u << 4;
constexpr uint32_t bigint = 1u << 5;
constexpr uint32_t symbol = 1u << 6;
constexpr uint32_t object = 1u << 7;  // any object that is not an array or a function
constexpr uint32_t array = 1u << 8;
constexpr uint32_t function = 1u << 9;
constexpr uint32_t external = 1u << 10;
constexpr uint32_t any = ~0u;
}  // namespace js_kind

ANYBIND_COLD inline void throw_napi_error(napi_env env) {
  // Must be read before any other Node-API call overwrites it.
  const napi_extended_error_info* info = nullptr;
  napi_get_last_error_info(env, &info);
  std::string message = info && info->error_message ? info->error_message : "Node-API call failed";
  bool pending = false;
  napi_is_exception_pending(env, &pending);
  if (pending) throw error_already_set();
  throw std::runtime_error(message);
}

inline void check(napi_env env, napi_status status) {
  if (status != napi_ok) throw_napi_error(env);
}

/*
 * Describes a JS value for the "got ..." part of an error message, without
 * running JS code: numbers, bigints, booleans, `undefined` and `null` by value,
 * everything else by its type (`string`, `array`, `Date`, `Uint8Array`, or the
 * name of a bound class). Defined after the type registry.
 */
inline std::string describe_value(napi_env env, napi_value value);

/* The `expected <what>, got <value>` error for a JS value that does not convert. */
ANYBIND_COLD inline type_error expected_error(napi_env env, napi_value value,
                                              std::string_view what) {
  return type_error("expected " + std::string(what) + ", got " + describe_value(env, value));
}

/* A `T&` parameter or non-const method received an instance C++ returned as const. */
inline constexpr const char* read_only_message =
    "expected a mutable instance, got a read-only one (returned from C++ as const)";

/* Formats a double exactly as JS `String(d)` does, for error messages. */
inline std::string format_number(napi_env env, double d);

/* Resolves a registered class/enum type ID to its JS export name for error messages. */
inline std::string resolve_env_bound_name(napi_env env, const void* id);

/* Clears any pending JS exception left by a failed diagnostic helper call. */
inline void clear_pending_exception(napi_env env) noexcept {
  bool pending = false;
  if (napi_is_exception_pending(env, &pending) == napi_ok && pending) {
    napi_value ignored = nullptr;
    napi_get_and_clear_last_exception(env, &ignored);
  }
}

inline void expect_type(napi_env env, napi_value value, napi_valuetype expected,
                        std::string_view ts_name) {
  napi_valuetype actual;
  check(env, napi_typeof(env, value, &actual));
  if (actual != expected) throw expected_error(env, value, ts_name);
}

/* === Type casters: C++ <-> JS conversion plus TypeScript descriptors === */

/* Converts instances of a class bound with `class_<T>`; defined further below. */
template <typename T>
struct class_caster;

/*
 * Types without a more specific caster: a class type converts as an instance of
 * `class_<T>` (checked at run time, since registration happens then); any other
 * type has no conversion.
 */
template <typename T, typename SFINAE = void>
struct type_caster : class_caster<T> {};

/* Whether `type_caster<T>` converts instances of a bound class. */
template <typename T, typename = void>
struct is_bound_class : std::false_type {};

template <typename T>
struct is_bound_class<T, std::void_t<decltype(type_caster<T>::bound_class)>>
    : std::bool_constant<type_caster<T>::bound_class> {};

template <typename T>
inline constexpr bool is_bound_class_v = is_bound_class<T>::value;

/*
 * Argument storage for a bound class: points at the instance a JS object wraps,
 * so `T&` and `const T&` parameters bind to it without a copy. A native default
 * value (from `arg("x") = T{...}`) is owned here and shared by the calls that
 * use it.
 */
template <typename T>
struct instance_ref {
  const T* ptr = nullptr;
  std::shared_ptr<T> owned;
  bool read_only = false;

  operator const T&() const noexcept { return *ptr; }

  T& mutable_value() const {
    if (read_only) throw type_error(read_only_message);
    return *const_cast<T*>(ptr);
  }
};

template <typename T, typename = void>
struct ts_of_impl {
  using type = typename type_caster<intrinsic_t<T>>::ts;
};

template <typename T>
struct ts_of_impl<T, std::enable_if_t<std::is_void_v<T>>> {
  using type = anybind::detail::ts::void_;
};

template <typename T>
using ts_of = typename ts_of_impl<T>::type;

template <>
struct type_caster<bool> {
  using ts = anybind::detail::ts::boolean;
  static bool from_js(napi_env env, napi_value value) {
    bool result = false;
    const napi_status status = napi_get_value_bool(env, value, &result);
    if (status != napi_ok) {
      if (status == napi_boolean_expected) throw expected_error(env, value, "boolean");
      check(env, status);
    }
    return result;
  }
  static napi_value to_js(napi_env env, bool value) {
    napi_value result;
    check(env, napi_get_boolean(env, value, &result));
    return result;
  }
};

template <typename T>
struct type_caster<T, std::enable_if_t<is_character_type_v<T>>> {
  static_assert(sizeof(T) == 0,
                "anybind: character types (char, wchar_t, char16_t, char32_t, char8_t) do not "
                "convert as JS numbers because char signedness varies across platforms; use "
                "int8_t/uint8_t for integers or std::string/std::u16string for text");
};

template <typename T>
struct type_caster<
    T, std::enable_if_t<std::is_arithmetic_v<T> && !std::is_same_v<T, bool> &&
                        !is_character_type_v<T> && (!std::is_integral_v<T> || sizeof(T) <= 4)>> {
  using ts = anybind::detail::ts::number;
  static T from_js(napi_env env, napi_value value) {
    double d = 0.0;
    const napi_status status = napi_get_value_double(env, value, &d);
    if (status != napi_ok) {
      if (status == napi_number_expected) throw expected_error(env, value, "number");
      check(env, status);
    }
    if constexpr (std::is_integral_v<T>) {
      // Valid range is [lo, hi); NaN fails every comparison.
      constexpr int digits = std::numeric_limits<T>::digits;
      const double hi = std::ldexp(1.0, digits);
      const double lo = std::is_signed_v<T> ? -hi : 0.0;
      if (!(d >= lo && d < hi) || std::trunc(d) != d) {
        throw expected_error(env, value,
                             "an integer from " + std::to_string(+std::numeric_limits<T>::min()) +
                                 " to " + std::to_string(+std::numeric_limits<T>::max()));
      }
    } else if constexpr (static_cast<long double>(std::numeric_limits<T>::max()) <
                         static_cast<long double>(std::numeric_limits<double>::max())) {
      // Narrowing a finite double outside T's range is undefined behavior.
      // Rounding within range is fine; inf and NaN convert as-is.
      const double max = static_cast<double>(std::numeric_limits<T>::max());
      if (std::isfinite(d) && std::fabs(d) > max) {
        throw expected_error(
            env, value,
            "a number from " + format_number(env, -max) + " to " + format_number(env, max));
      }
    }
    return static_cast<T>(d);
  }
  static napi_value to_js(napi_env env, T value) {
    napi_value result;
    if constexpr (std::is_integral_v<T> && std::is_signed_v<T>) {
      check(env, napi_create_int32(env, static_cast<int32_t>(value), &result));
    } else if constexpr (std::is_integral_v<T> && std::is_unsigned_v<T>) {
      check(env, napi_create_uint32(env, static_cast<uint32_t>(value), &result));
    } else {
      if constexpr (static_cast<long double>(std::numeric_limits<T>::max()) >
                    static_cast<long double>(std::numeric_limits<double>::max())) {
        if (std::isfinite(value) &&
            std::fabs(value) > static_cast<T>(std::numeric_limits<double>::max())) {
          throw std::range_error("anybind: floating-point value is outside the range of JS number");
        }
      }
      check(env, napi_create_double(env, static_cast<double>(value), &result));
    }
    return result;
  }
};

/*
 * Reads a JS number or bigint into a 64-bit integer. Numbers must be safe
 * integers so that no precision is lost on the way in.
 */
template <typename T>
T int64_from_js(napi_env env, napi_value value) {
  double d = 0.0;
  napi_status status = napi_get_value_double(env, value, &d);
  if (status == napi_ok) {
    // Only JS safe integers [-(2^53 - 1), 2^53 - 1] convert losslessly from number.
    constexpr double max_safe = 9007199254740991.0;
    const double lo = std::is_signed_v<T> ? -max_safe : 0.0;
    if (!(d >= lo && d <= max_safe) || std::trunc(d) != d) {
      throw expected_error(env, value,
                           std::is_signed_v<T>
                               ? "an integer from -9007199254740991 to 9007199254740991 (pass a "
                                 "bigint for larger values)"
                               : "an integer from 0 to 9007199254740991 (pass a bigint for "
                                 "larger values)");
    }
    return static_cast<T>(d);
  }
  if (status != napi_number_expected) check(env, status);
  bool lossless = false;
  if constexpr (std::is_signed_v<T>) {
    int64_t result = 0;
    status = napi_get_value_bigint_int64(env, value, &result, &lossless);
    if (status == napi_ok) {
      if (!lossless) {
        throw expected_error(env, value,
                             "a bigint from -9223372036854775808n to 9223372036854775807n");
      }
      return static_cast<T>(result);
    }
  } else {
    uint64_t result = 0;
    status = napi_get_value_bigint_uint64(env, value, &result, &lossless);
    if (status == napi_ok) {
      if (!lossless) {
        throw expected_error(env, value, "a bigint from 0n to 18446744073709551615n");
      }
      return static_cast<T>(result);
    }
  }
  if (status == napi_bigint_expected) throw expected_error(env, value, "number or bigint");
  check(env, status);
  return T{};
}

/*
 * Plain 64-bit integers (`int64_t`, `uint64_t`, `size_t`, `ptrdiff_t`, and
 * `long` where it is 64-bit) map to `number`, so the generated `.d.ts` is the
 * same on every platform. Parameters also accept a bigint at run time.
 * Returning a value outside the safe integer range throws instead of losing
 * precision; `anybind::bigint<T>` returns a JS bigint instead.
 */
template <typename T>
struct type_caster<
    T, std::enable_if_t<std::is_integral_v<T> && !std::is_same_v<T, bool> && sizeof(T) == 8>> {
  using ts = anybind::detail::ts::number;
  // The .d.ts says `number`, but a bigint argument is accepted too.
  static constexpr uint32_t js_kinds = js_kind::number | js_kind::bigint;
  static T from_js(napi_env env, napi_value value) { return int64_from_js<T>(env, value); }
  static napi_value to_js(napi_env env, T value) {
    constexpr T max_safe = static_cast<T>(9007199254740991LL);
    bool safe = value <= max_safe;
    if constexpr (std::is_signed_v<T>) safe = safe && value >= -max_safe;
    if (!safe) {
      throw std::range_error(
          "64-bit integer is outside the safe JavaScript number range; return "
          "anybind::bigint<T> to get a bigint");
    }
    napi_value result = nullptr;
    check(env, napi_create_double(env, static_cast<double>(value), &result));
    return result;
  }
};

template <typename T>
struct type_caster<anybind::bigint<T>> {
  using ts = anybind::detail::ts::io<
      anybind::detail::ts::union_<anybind::detail::ts::number, anybind::detail::ts::bigint>,
      anybind::detail::ts::bigint>;
  static anybind::bigint<T> from_js(napi_env env, napi_value value) {
    return anybind::bigint<T>(int64_from_js<T>(env, value));
  }
  static napi_value to_js(napi_env env, anybind::bigint<T> value) {
    napi_value result = nullptr;
    if constexpr (std::is_signed_v<T>) {
      check(env, napi_create_bigint_int64(env, static_cast<int64_t>(value.value), &result));
    } else {
      check(env, napi_create_bigint_uint64(env, static_cast<uint64_t>(value.value), &result));
    }
    return result;
  }
};

template <>
struct type_caster<std::string> {
  using ts = anybind::detail::ts::string;
  static std::string from_js(napi_env env, napi_value value) {
    // Fast path: read short strings in one Node-API call without a length probe.
    // Leaving at least 4 bytes before the NUL terminator guarantees no UTF-8 code
    // point was truncated.
    char buf[256];
    size_t copied = 0;
    const napi_status status = napi_get_value_string_utf8(env, value, buf, sizeof(buf), &copied);
    if (status != napi_ok) {
      if (status == napi_string_expected) throw expected_error(env, value, "string");
      check(env, status);
    }
    if (copied <= sizeof(buf) - 5) return std::string(buf, copied);
    size_t length = 0;
    check(env, napi_get_value_string_utf8(env, value, nullptr, 0, &length));
    std::string result(length, '\0');
    check(env, napi_get_value_string_utf8(env, value, result.data(), length + 1, &length));
    return result;
  }
  static napi_value to_js(napi_env env, const std::string& value) {
    napi_value result;
    check(env, napi_create_string_utf8(env, value.data(), value.size(), &result));
    return result;
  }
};

/*
 * Maps a parameter's intrinsic C++ type to the owning type stored in `arg_slot`
 * and `call`'s argument tuple. Non-owning views such as `std::string_view`
 * store an owning `std::string` for the duration of the call.
 */
template <typename T, typename = void>
struct caster_storage {
  using type = T;
  static T store(T v) { return v; }
  static T& unwrap(T& v) noexcept { return v; }
};

/*
 * std::optional's caster names its own storage type, so it is excluded before
 * `is_bound_class` would instantiate that caster recursively.
 */
template <typename T>
struct caster_storage<
    T, std::enable_if_t<std::conjunction_v<std::negation<is_std_optional<T>>, is_bound_class<T>>>> {
  using type = instance_ref<T>;
  template <typename U = T>
  static type store(U v) {
    type r;
    r.owned = std::make_shared<T>(std::move(v));
    r.ptr = r.owned.get();
    r.read_only = true;
    return r;
  }
  static const T& unwrap(const type& v) noexcept { return *v.ptr; }
};

template <>
struct caster_storage<std::string_view> {
  using type = std::string;
  static std::string store(std::string_view v) { return std::string(v); }
  static std::string_view unwrap(const std::string& v) noexcept { return v; }
};

template <>
struct caster_storage<std::u16string_view> {
  using type = std::u16string;
  static std::u16string store(std::u16string_view v) { return std::u16string(v); }
  static std::u16string_view unwrap(const std::u16string& v) noexcept { return v; }
};

template <typename T>
struct caster_storage<std::optional<T>,
                      std::enable_if_t<!std::is_same_v<
                          typename caster_storage<intrinsic_t<T>>::type, intrinsic_t<T>>>> {
  using inner = caster_storage<intrinsic_t<T>>;
  using type = std::optional<typename inner::type>;
  static type store(std::optional<T> v) {
    if (!v.has_value()) return std::nullopt;
    return type(inner::store(std::move(*v)));
  }
  static std::optional<T> unwrap(type& v) {
    if (!v.has_value()) return std::nullopt;
    return std::optional<T>(inner::unwrap(*v));
  }
};

template <typename T>
using storage_t = typename caster_storage<intrinsic_t<T>>::type;

/*
 * Whether `T` holds a non-owning view (`std::string_view`) anywhere inside it.
 * `caster_storage` only keeps the viewed data alive for a top-level parameter,
 * so converting JS into a view nested in a container, or returning one from
 * `value::as<T>()`, would leave it pointing at a destroyed temporary.
 */
template <typename T>
struct contains_view : std::false_type {};

template <>
struct contains_view<std::string_view> : std::true_type {};

template <>
struct contains_view<std::u16string_view> : std::true_type {};

template <typename T>
struct contains_view<std::optional<T>> : contains_view<intrinsic_t<T>> {};

template <typename T, typename Alloc>
struct contains_view<std::vector<T, Alloc>> : contains_view<intrinsic_t<T>> {};

template <typename T, size_t N>
struct contains_view<std::array<T, N>> : contains_view<intrinsic_t<T>> {};

template <typename K, typename V, typename Compare, typename Alloc>
struct contains_view<std::map<K, V, Compare, Alloc>>
    : std::disjunction<contains_view<intrinsic_t<K>>, contains_view<intrinsic_t<V>>> {};

template <typename K, typename V, typename Hash, typename KeyEqual, typename Alloc>
struct contains_view<std::unordered_map<K, V, Hash, KeyEqual, Alloc>>
    : std::disjunction<contains_view<intrinsic_t<K>>, contains_view<intrinsic_t<V>>> {};

template <typename... Ts>
struct contains_view<std::variant<Ts...>> : std::disjunction<contains_view<intrinsic_t<Ts>>...> {};

template <typename T>
inline constexpr bool contains_view_v = contains_view<intrinsic_t<T>>::value;

#define ANYBIND_DETAIL_NO_NESTED_VIEW(Elem)                                                 \
  static_assert(!::anybind::detail::contains_view_v<Elem>,                                  \
                "anybind: cannot convert a JS value into a std::string_view nested inside " \
                "a container, variant, or struct field; the view would dangle. Use "        \
                "std::string (or std::u16string for std::u16string_view) instead.")

/* Native defaults bypass from_js. A caster may still need to check the stored value
 * against the current environment, for example when an enum was registered later. */
template <typename T, typename = void>
struct has_default_validator : std::false_type {};

template <typename T>
struct has_default_validator<T,
                             std::void_t<decltype(type_caster<T>::validate_default(
                                 std::declval<napi_env>(), std::declval<const storage_t<T>&>()))>>
    : std::true_type {};

template <typename T, typename Value>
void validate_native_default(napi_env env, const Value& value) {
  if constexpr (has_default_validator<T>::value) type_caster<T>::validate_default(env, value);
}

template <typename T, typename Range>
void validate_sequence_default(napi_env env, const Range& values) {
  if constexpr (has_default_validator<T>::value) {
    for (const auto& value : values) validate_native_default<T>(env, value);
  }
}

template <>
struct type_caster<std::string_view> {
  using ts = anybind::detail::ts::string;
  static std::string from_js(napi_env env, napi_value value) {
    return type_caster<std::string>::from_js(env, value);
  }
  static napi_value to_js(napi_env env, std::string_view value) {
    napi_value result = nullptr;
    const char* ptr = value.empty() ? "" : value.data();
    check(env, napi_create_string_utf8(env, ptr, value.size(), &result));
    return result;
  }
};

/*
 * UTF-16 strings keep JS strings exactly, code unit for code unit: indices and lengths match
 * JavaScript's, and lone surrogates survive, unlike a round trip through UTF-8.
 */
template <>
struct type_caster<std::u16string> {
  using ts = anybind::detail::ts::string;
  static std::u16string from_js(napi_env env, napi_value value) {
    // Fast path: read short UTF-16 strings in one call. Leaving at least 2 code
    // units before the NUL terminator guarantees no surrogate pair was truncated.
    constexpr size_t buf_units = 128;
    char16_t buf[buf_units];
    size_t copied = 0;
    const napi_status status = napi_get_value_string_utf16(env, value, buf, buf_units, &copied);
    if (status != napi_ok) {
      if (status == napi_string_expected) throw expected_error(env, value, "string");
      check(env, status);
    }
    if (copied <= buf_units - 3) return std::u16string(buf, copied);
    size_t length = 0;
    check(env, napi_get_value_string_utf16(env, value, nullptr, 0, &length));
    std::u16string result(length, u'\0');
    check(env, napi_get_value_string_utf16(env, value, result.data(), length + 1, &length));
    return result;
  }
  static napi_value to_js(napi_env env, std::u16string_view value) {
    napi_value result = nullptr;
    const char16_t* ptr = value.empty() ? u"" : value.data();
    check(env, napi_create_string_utf16(env, ptr, value.size(), &result));
    return result;
  }
};

template <>
struct type_caster<std::u16string_view> {
  using ts = anybind::detail::ts::string;
  static std::u16string from_js(napi_env env, napi_value value) {
    return type_caster<std::u16string>::from_js(env, value);
  }
  static napi_value to_js(napi_env env, std::u16string_view value) {
    return type_caster<std::u16string>::to_js(env, value);
  }
};

inline size_t typedarray_element_size(napi_typedarray_type type) {
  switch (type) {
    case napi_int8_array:
    case napi_uint8_array:
    case napi_uint8_clamped_array:
      return 1;
    case napi_int16_array:
    case napi_uint16_array:
#ifdef NODE_API_HAS_FLOAT16_ARRAY
    case napi_float16_array:
#endif
      return 2;
    case napi_int32_array:
    case napi_uint32_array:
    case napi_float32_array:
      return 4;
    case napi_float64_array:
    case napi_bigint64_array:
    case napi_biguint64_array:
      return 8;
    default:
      throw type_error("unsupported TypedArray type");
  }
}

inline void check_not_detached(napi_env env, napi_value ab) {
  if (!ab) return;
  bool is_ab = false;
  check(env, napi_is_arraybuffer(env, ab, &is_ab));
  if (!is_ab) return;  // SharedArrayBuffer cannot be detached.
  bool detached = false;
  check(env, napi_is_detached_arraybuffer(env, ab, &detached));
  if (detached) throw type_error("ArrayBuffer is detached");
}

struct binary_bytes_info {
  uint8_t* data = nullptr;
  size_t length = 0;
};

inline binary_bytes_info extract_binary_bytes(napi_env env, napi_value value) {
  void* data = nullptr;
  size_t length = 0;
  bool is = false;
  check(env, napi_is_typedarray(env, value, &is));
  if (is) {
    napi_typedarray_type type;
    size_t count = 0;
    napi_value ab = nullptr;
    check(env, napi_get_typedarray_info(env, value, &type, &count, &data, &ab, nullptr));
    check_not_detached(env, ab);
    length = count * typedarray_element_size(type);
    return {static_cast<uint8_t*>(data), length};
  }
  check(env, napi_is_dataview(env, value, &is));
  if (is) {
    napi_value ab = nullptr;
    check(env, napi_get_dataview_info(env, value, &length, &data, &ab, nullptr));
    check_not_detached(env, ab);
    return {static_cast<uint8_t*>(data), length};
  }
  check(env, napi_is_arraybuffer(env, value, &is));
  if (is) {
    check_not_detached(env, value);
    check(env, napi_get_arraybuffer_info(env, value, &data, &length));
    return {static_cast<uint8_t*>(data), length};
  }
  throw expected_error(env, value, "a typed array, DataView or ArrayBuffer");
}

inline napi_value create_uint8_array(napi_env env, const void* src, size_t size) {
  void* data = nullptr;
  napi_value buffer = nullptr;
  check(env, napi_create_arraybuffer(env, size, &data, &buffer));
  if (size > 0) std::memcpy(data, src, size);
  napi_value result = nullptr;
  check(env, napi_create_typedarray(env, napi_uint8_array, size, buffer, 0, &result));
  return result;
}

template <>
struct type_caster<anybind::bytes> {
  using ts =
      anybind::detail::ts::io<anybind::detail::ts::union_<anybind::detail::ts::array_buffer_view,
                                                          anybind::detail::ts::array_buffer>,
                              anybind::detail::ts::uint8_array>;

  static anybind::bytes from_js(napi_env env, napi_value value) {
    const auto info = extract_binary_bytes(env, value);
    return anybind::bytes(info.data, info.length);
  }

  static napi_value to_js(napi_env env, const anybind::bytes& value) {
    return create_uint8_array(env, value.data(), value.size());
  }
};

template <typename Byte>
struct type_caster<anybind::basic_bytes_view<Byte>> {
  using ts =
      anybind::detail::ts::io<anybind::detail::ts::union_<anybind::detail::ts::array_buffer_view,
                                                          anybind::detail::ts::array_buffer>,
                              anybind::detail::ts::uint8_array>;

  static anybind::basic_bytes_view<Byte> from_js(napi_env env, napi_value value) {
    const auto info = extract_binary_bytes(env, value);
    return anybind::basic_bytes_view<Byte>(info.data, info.length);
  }

  static napi_value to_js(napi_env env, anybind::basic_bytes_view<Byte> value) {
    return create_uint8_array(env, value.data(), value.size());
  }
};

template <typename Byte>
struct type_caster<anybind::basic_array_buffer<Byte>> {
  using ts = anybind::detail::ts::array_buffer;

  static anybind::basic_array_buffer<Byte> from_js(napi_env env, napi_value value) {
    bool is = false;
    check(env, napi_is_arraybuffer(env, value, &is));
    if (!is) throw expected_error(env, value, "ArrayBuffer");
    check_not_detached(env, value);
    void* data = nullptr;
    size_t length = 0;
    check(env, napi_get_arraybuffer_info(env, value, &data, &length));
    return anybind::basic_array_buffer<Byte>(static_cast<Byte*>(data), length);
  }

  static napi_value to_js(napi_env env, anybind::basic_array_buffer<Byte> value) {
    void* data = nullptr;
    napi_value buffer = nullptr;
    check(env, napi_create_arraybuffer(env, value.size(), &data, &buffer));
    if (!value.empty()) std::memcpy(data, value.data(), value.size());
    return buffer;
  }
};

template <typename T>
struct type_caster<anybind::typed_array<T>> {
  using elem_t = std::remove_const_t<T>;
  using traits = typed_array_traits<elem_t>;
  static_assert(traits::supported && !std::is_volatile_v<T>,
                ANYBIND_DETAIL_TYPED_ARRAY_ELEMENT_ERROR);
  using ts = typename traits::ts;

  static anybind::typed_array<T> from_js(napi_env env, napi_value value) {
    bool is = false;
    check(env, napi_is_typedarray(env, value, &is));
    if (!is) throw expected_error(env, value, traits::ts_name);
    napi_typedarray_type type;
    size_t count = 0;
    void* data = nullptr;
    napi_value ab = nullptr;
    check(env, napi_get_typedarray_info(env, value, &type, &count, &data, &ab, nullptr));
    if (type != traits::napi_type) throw expected_error(env, value, traits::ts_name);
    check_not_detached(env, ab);
    return anybind::typed_array<T>(static_cast<T*>(data), count);
  }

  static napi_value to_js(napi_env env, anybind::typed_array<T> value) {
    if (value.size() > std::numeric_limits<size_t>::max() / sizeof(elem_t)) {
      throw std::length_error("anybind: typed array byte length exceeds size_t");
    }
    const size_t byte_len = value.byte_length();
    void* data = nullptr;
    napi_value buffer = nullptr;
    check(env, napi_create_arraybuffer(env, byte_len, &data, &buffer));
    if (byte_len > 0) std::memcpy(data, value.data(), byte_len);
    napi_value result = nullptr;
    check(env, napi_create_typedarray(env, traits::napi_type, value.size(), buffer, 0, &result));
    return result;
  }
};
#undef ANYBIND_DETAIL_TYPED_ARRAY_ELEMENT_ERROR

/* The unit of a `std::chrono` period, for error messages. */
template <typename Period>
std::string period_name() {
  using Reduced = typename Period::type;
  if constexpr (std::is_same_v<Reduced, std::nano>) {
    return "nanoseconds";
  } else if constexpr (std::is_same_v<Reduced, std::micro>) {
    return "microseconds";
  } else if constexpr (std::is_same_v<Reduced, std::milli>) {
    return "milliseconds";
  } else if constexpr (std::is_same_v<Reduced, std::ratio<1>>) {
    return "seconds";
  } else if constexpr (std::is_same_v<Reduced, std::ratio<60>>) {
    return "minutes";
  } else if constexpr (std::is_same_v<Reduced, std::ratio<3600>>) {
    return "hours";
  } else if constexpr (std::is_same_v<Reduced, std::ratio<86400>>) {
    return "days";
  } else {
    return "units of " + std::to_string(Reduced::num) + "/" + std::to_string(Reduced::den) +
           " seconds";
  }
}

/*
 * A JS number of milliseconds as a count of `Period` units. Integer counts must be exact up
 * to floating-point rounding and in range, so 1500 ms is not silently truncated to 1 second.
 * Errors show `ms` as received; for a `Date` that is its time value.
 */
template <typename Rep, typename Period>
Rep chrono_count_from_ms(napi_env env, double ms) {
  auto fail = [&](const std::string& what) {
    return type_error("expected " + what + ", got " + format_number(env, ms));
  };
  if (!std::isfinite(ms)) throw fail("a finite number of milliseconds");
  const double count = std::chrono::duration_cast<std::chrono::duration<double, Period>>(
                           std::chrono::duration<double, std::milli>(ms))
                           .count();
  if constexpr (std::is_floating_point_v<Rep>) {
    if (!std::isfinite(count)) throw fail("milliseconds in range of " + period_name<Period>());
    if constexpr (static_cast<long double>(std::numeric_limits<Rep>::max()) <
                  static_cast<long double>(std::numeric_limits<double>::max())) {
      const double max = static_cast<double>(std::numeric_limits<Rep>::max());
      if (std::fabs(count) > max) {
        const double max_ms = std::chrono::duration_cast<std::chrono::duration<double, std::milli>>(
                                  std::chrono::duration<double, Period>(max))
                                  .count();
        throw fail("milliseconds between " + format_number(env, -max_ms) + " and " +
                   format_number(env, max_ms));
      }
    }
    return static_cast<Rep>(count);
  } else {
    // 2^63 and 2^64 are exact doubles; every whole double below them fits.
    constexpr double limit = std::is_signed_v<Rep>
                                 ? -static_cast<double>(std::numeric_limits<Rep>::min())
                                 : static_cast<double>(std::numeric_limits<Rep>::max()) + 1.0;
    const double whole = std::round(count);
    const bool fits =
        std::isfinite(count) &&
        (std::is_signed_v<Rep> ? whole >= -limit && whole < limit : whole >= 0 && whole < limit);
    if (!fits) {
      const double min_ms =
          std::is_signed_v<Rep>
              ? std::chrono::duration_cast<std::chrono::duration<double, std::milli>>(
                    std::chrono::duration<double, Period>(
                        static_cast<double>(std::numeric_limits<Rep>::min())))
                    .count()
              : 0.0;
      const double max_ms = std::chrono::duration_cast<std::chrono::duration<double, std::milli>>(
                                std::chrono::duration<double, Period>(
                                    static_cast<double>(std::numeric_limits<Rep>::max())))
                                .count();
      throw fail("milliseconds between " + format_number(env, min_ms) + " and " +
                 format_number(env, max_ms));
    }
    const double tol = min_val(std::abs(count) * 4 * std::numeric_limits<double>::epsilon(), 1e-6);
    const bool exact = std::abs(count - whole) <= tol;
    if (!exact) throw fail("milliseconds that are a whole number of " + period_name<Period>());
    return static_cast<Rep>(whole);
  }
}

template <typename Rep, typename Period>
double chrono_ms(std::chrono::duration<Rep, Period> value) {
  return std::chrono::duration_cast<std::chrono::duration<double, std::milli>>(value).count();
}

/* Durations convert to and from a JS number of milliseconds, the unit of JS timers. */
template <typename Rep, typename Period>
struct type_caster<std::chrono::duration<Rep, Period>> {
  using ts = anybind::detail::ts::number;
  static std::chrono::duration<Rep, Period> from_js(napi_env env, napi_value value) {
    expect_type(env, value, napi_number, "number");
    double ms = 0;
    check(env, napi_get_value_double(env, value, &ms));
    return std::chrono::duration<Rep, Period>(chrono_count_from_ms<Rep, Period>(env, ms));
  }
  static napi_value to_js(napi_env env, std::chrono::duration<Rep, Period> value) {
    napi_value result = nullptr;
    check(env, napi_create_double(env, chrono_ms(value), &result));
    return result;
  }
};

/* Wall-clock times convert to and from a JS `Date`, which has millisecond precision. */
template <typename Duration>
struct type_caster<std::chrono::time_point<std::chrono::system_clock, Duration>> {
  using ts = anybind::detail::ts::date;
  using time_point = std::chrono::time_point<std::chrono::system_clock, Duration>;
  static constexpr double max_ms = 8.64e15;  // The range of a valid Date.

  static time_point from_js(napi_env env, napi_value value) {
    bool is_date = false;
    check(env, napi_is_date(env, value, &is_date));
    if (!is_date) throw expected_error(env, value, "Date");
    double ms = 0;
    check(env, napi_get_date_value(env, value, &ms));
    if (std::isnan(ms)) throw expected_error(env, value, "a valid Date");
    using rep = typename Duration::rep;
    using period = typename Duration::period;
    return time_point(Duration(chrono_count_from_ms<rep, period>(env, ms)));
  }
  static napi_value to_js(napi_env env, time_point value) {
    const double ms = chrono_ms(value.time_since_epoch());
    if (!(std::abs(ms) <= max_ms)) throw std::range_error("time is outside the range of a JS Date");
    napi_value result = nullptr;
    check(env, napi_create_date(env, ms, &result));
    return result;
  }
};

/* A temporary container may transfer its elements, including move-only holders. */
template <typename Container, typename Elem>
decltype(auto) forward_element(Elem& elem) {
  if constexpr (std::is_lvalue_reference_v<Container>)
    return std::as_const(elem);
  else
    return std::move(elem);
}

template <typename T>
struct type_caster<std::optional<T>> {
  using ts = anybind::detail::ts::union_<ts_of<T>, anybind::detail::ts::undefined>;
  using result_t = storage_t<std::optional<T>>;
  template <typename Stored>
  static void validate_default(napi_env env, const std::optional<Stored>& value) {
    if (value) validate_native_default<intrinsic_t<T>>(env, *value);
  }
  static result_t from_js(napi_env env, napi_value value) {
    napi_valuetype actual;
    check(env, napi_typeof(env, value, &actual));
    if (actual == napi_undefined) return std::nullopt;
    return result_t(type_caster<intrinsic_t<T>>::from_js(env, value));
  }
  template <typename Container>
  static napi_value to_js(napi_env env, Container&& value) {
    if (!value.has_value()) {
      napi_value u = nullptr;
      check(env, napi_get_undefined(env, &u));
      return u;
    }
    return type_caster<intrinsic_t<T>>::to_js(env, *std::forward<Container>(value));
  }
};

template <typename T>
struct type_caster<std::vector<T>> {
  using elem_t = intrinsic_t<T>;
  using ts = anybind::detail::ts::array<ts_of<elem_t>>;
  static void validate_default(napi_env env, const std::vector<T>& value) {
    validate_sequence_default<elem_t>(env, value);
  }
  static std::vector<T> from_js(napi_env env, napi_value value) {
    ANYBIND_DETAIL_NO_NESTED_VIEW(elem_t);
    bool is_arr = false;
    check(env, napi_is_array(env, value, &is_arr));
    if (!is_arr) throw expected_error(env, value, "array");
    uint32_t len = 0;
    check(env, napi_get_array_length(env, value, &len));
    std::vector<T> result;
    result.reserve(min_val<uint32_t>(len, 4096));
    for (uint32_t i = 0; i < len; ++i) {
      napi_value elem = nullptr;
      check(env, napi_get_element(env, value, i, &elem));
      try {
        result.push_back(type_caster<elem_t>::from_js(env, elem));
      } catch (const type_error& e) {
        throw type_error("element " + std::to_string(i) + ": " + e.what());
      }
    }
    return result;
  }
  template <typename Container>
  static napi_value to_js(napi_env env, Container&& value) {
    if (value.size() > std::numeric_limits<uint32_t>::max()) {
      throw std::length_error("anybind: vector exceeds JavaScript array length limit");
    }
    napi_value arr = nullptr;
    check(env, napi_create_array_with_length(env, value.size(), &arr));
    uint32_t i = 0;
    // Use forwarding reference so `std::vector<bool>` proxies do not warn.
    for (auto&& elem : value) {
      napi_value js_elem = type_caster<elem_t>::to_js(env, forward_element<Container>(elem));
      check(env, napi_set_element(env, arr, i++, js_elem));
    }
    return arr;
  }
};

template <typename Node, typename Seq>
struct ts_repeat_tuple;

template <typename Node, size_t... I>
struct ts_repeat_tuple<Node, std::index_sequence<I...>> {
  template <size_t>
  using always = Node;
  using type = anybind::detail::ts::tuple<always<I>...>;
};

template <typename Node, size_t N, bool AsTuple = (N <= 16)>
struct ts_fixed_array {
  using type = anybind::detail::ts::array<Node>;
};

template <typename Node, size_t N>
struct ts_fixed_array<Node, N, true> {
  using type = typename ts_repeat_tuple<Node, std::make_index_sequence<N>>::type;
};

template <typename T, size_t N>
struct type_caster<std::array<T, N>> {
  using elem_t = intrinsic_t<T>;
  using ts = typename ts_fixed_array<ts_of<elem_t>, N>::type;
  static void validate_default(napi_env env, const std::array<T, N>& value) {
    validate_sequence_default<elem_t>(env, value);
  }
  template <size_t... I>
  static std::array<T, N> from_js_impl(napi_env env, napi_value value, std::index_sequence<I...>) {
    auto read_elem = [&](size_t i) -> T {
      napi_value elem = nullptr;
      check(env, napi_get_element(env, value, static_cast<uint32_t>(i), &elem));
      try {
        return type_caster<elem_t>::from_js(env, elem);
      } catch (const type_error& e) {
        throw type_error("element " + std::to_string(i) + ": " + e.what());
      }
    };
    return std::array<T, N>{read_elem(I)...};
  }
  static std::array<T, N> from_js(napi_env env, napi_value value) {
    ANYBIND_DETAIL_NO_NESTED_VIEW(elem_t);
    bool is_arr = false;
    check(env, napi_is_array(env, value, &is_arr));
    if (!is_arr) throw expected_error(env, value, "array");
    uint32_t len = 0;
    check(env, napi_get_array_length(env, value, &len));
    if (len != N) {
      throw type_error("expected array of length " + std::to_string(N) + ", got array of length " +
                       std::to_string(len));
    }
    if constexpr (N == 0) {
      return {};
    } else {
      return from_js_impl(env, value, std::make_index_sequence<N>{});
    }
  }
  template <typename Container>
  static napi_value to_js(napi_env env, Container&& value) {
    napi_value arr = nullptr;
    check(env, napi_create_array_with_length(env, N, &arr));
    if constexpr (N > 0) {
      for (size_t i = 0; i < N; ++i) {
        napi_value js_elem = type_caster<elem_t>::to_js(env, forward_element<Container>(value[i]));
        check(env, napi_set_element(env, arr, static_cast<uint32_t>(i), js_elem));
      }
    }
    return arr;
  }
};

/* === TypeScript runtime serializer === */

enum class ts_dir { in, out };

constexpr ts_dir flip_dir(ts_dir d) noexcept { return d == ts_dir::in ? ts_dir::out : ts_dir::in; }

struct ts_context {
  std::string (*resolve_bound)(void* user_data, const void* id) = nullptr;
  void* user_data = nullptr;
  /*
   * Write a placeholder for each bound class instead of its name, so that a
   * signature rendered before the class is registered still gets the right
   * name later (see `resolve_bound_placeholders`).
   */
  bool defer_bound = false;
};

/* Placeholder for bound class `id`: '\x01', the ID in hex, '\x02'. */
inline void append_bound_placeholder(std::string& out, const void* id) {
  constexpr char digits[] = "0123456789abcdef";
  auto bits = reinterpret_cast<uintptr_t>(id);
  char hex[sizeof(uintptr_t) * 2];
  size_t n = 0;
  do {
    hex[n++] = digits[bits & 0xf];
    bits >>= 4;
  } while (bits != 0);
  out += '\x01';
  while (n > 0) out += hex[--n];
  out += '\x02';
}

template <typename Node, ts_dir Dir>
struct ts_resolve {
  using type = Node;
};

template <typename In, typename Out>
struct ts_resolve<anybind::detail::ts::io<In, Out>, ts_dir::in> : ts_resolve<In, ts_dir::in> {};

template <typename In, typename Out>
struct ts_resolve<anybind::detail::ts::io<In, Out>, ts_dir::out> : ts_resolve<Out, ts_dir::out> {};

template <typename T, ts_dir Dir>
struct ts_resolve<anybind::detail::ts::union_<T>, Dir> : ts_resolve<T, Dir> {};

template <typename Node, ts_dir Dir>
using ts_resolve_t = typename ts_resolve<Node, Dir>::type;

/*
 * Whether TS type `Node` explicitly includes `undefined` (directly or as a
 * union member), as `std::optional<T>` does. Such a parameter may be omitted
 * when it and every parameter after it do. `unknown` (e.g. `anybind::value`)
 * does not count: declaring the parameter still asks the caller for a value.
 */
template <typename Node>
struct ts_accepts_undefined_impl : std::is_same<Node, anybind::detail::ts::undefined> {};

template <typename... Ts>
struct ts_accepts_undefined_impl<anybind::detail::ts::union_<Ts...>>
    : std::disjunction<ts_accepts_undefined_impl<ts_resolve_t<Ts, ts_dir::in>>...> {};

template <typename Node>
inline constexpr bool ts_accepts_undefined_v =
    ts_accepts_undefined_impl<ts_resolve_t<Node, ts_dir::in>>::value;

/*
 * JS value kinds a parameter of TS type `Node` accepts. Errs on the side of
 * accepting more: kinds only decide which overloads are tried first.
 */
template <typename Node>
struct ts_kinds : std::integral_constant<uint32_t, js_kind::any> {};

template <typename Node>
inline constexpr uint32_t ts_kinds_v = ts_kinds<ts_resolve_t<Node, ts_dir::in>>::value;

#define ANYBIND_DETAIL_TS_KINDS(node_type, kinds) \
  template <>                                     \
  struct ts_kinds<anybind::detail::ts::node_type> : std::integral_constant<uint32_t, (kinds)> {}

ANYBIND_DETAIL_TS_KINDS(boolean, js_kind::boolean);
ANYBIND_DETAIL_TS_KINDS(number, js_kind::number);
ANYBIND_DETAIL_TS_KINDS(bigint, js_kind::bigint);
ANYBIND_DETAIL_TS_KINDS(string, js_kind::string);
ANYBIND_DETAIL_TS_KINDS(null, js_kind::null);
ANYBIND_DETAIL_TS_KINDS(undefined, js_kind::undefined);
ANYBIND_DETAIL_TS_KINDS(never, 0u);
ANYBIND_DETAIL_TS_KINDS(date, js_kind::object);
ANYBIND_DETAIL_TS_KINDS(int8_array, js_kind::object);
ANYBIND_DETAIL_TS_KINDS(uint8_array, js_kind::object);
ANYBIND_DETAIL_TS_KINDS(uint8_clamped_array, js_kind::object);
ANYBIND_DETAIL_TS_KINDS(int16_array, js_kind::object);
ANYBIND_DETAIL_TS_KINDS(uint16_array, js_kind::object);
ANYBIND_DETAIL_TS_KINDS(int32_array, js_kind::object);
ANYBIND_DETAIL_TS_KINDS(uint32_array, js_kind::object);
ANYBIND_DETAIL_TS_KINDS(float32_array, js_kind::object);
ANYBIND_DETAIL_TS_KINDS(float64_array, js_kind::object);
ANYBIND_DETAIL_TS_KINDS(bigint64_array, js_kind::object);
ANYBIND_DETAIL_TS_KINDS(biguint64_array, js_kind::object);
ANYBIND_DETAIL_TS_KINDS(array_buffer_view, js_kind::object);
ANYBIND_DETAIL_TS_KINDS(array_buffer, js_kind::object);

#undef ANYBIND_DETAIL_TS_KINDS

template <auto V>
struct ts_kinds<anybind::detail::ts::literal<V>>
    : std::integral_constant<uint32_t,
                             std::is_same_v<std::decay_t<decltype(V)>, bool> ? js_kind::boolean
                             : std::is_integral_v<std::decay_t<decltype(V)>> ? js_kind::number
                                                                             : js_kind::string> {};

template <typename T>
struct ts_kinds<anybind::detail::ts::array<T>> : std::integral_constant<uint32_t, js_kind::array> {
};

template <typename T>
struct ts_kinds<anybind::detail::ts::promise<T>>
    : std::integral_constant<uint32_t, js_kind::object> {};

template <typename... Ts>
struct ts_kinds<anybind::detail::ts::tuple<Ts...>>
    : std::integral_constant<uint32_t, js_kind::array> {};

// Objects and records: arrays are objects too (`anybind::object` accepts them).
template <typename K, typename V>
struct ts_kinds<anybind::detail::ts::record<K, V>>
    : std::integral_constant<uint32_t, js_kind::object | js_kind::array> {};

template <typename... Fields>
struct ts_kinds<anybind::detail::ts::object<Fields...>>
    : std::integral_constant<uint32_t, js_kind::object | js_kind::array> {};

template <typename R, typename... Args>
struct ts_kinds<anybind::detail::ts::function<R(Args...)>>
    : std::integral_constant<uint32_t, js_kind::function> {};

template <typename... Ts>
struct ts_kinds<anybind::detail::ts::union_<Ts...>>
    : std::integral_constant<uint32_t, (0u | ... | ts_kinds_v<Ts>)> {};

/*
 * TypeScript type operator precedence (higher binds tighter):
 *   0: function  `(...) => R`
 *   1: union     `A | B`
 *   2: primary   primitives, literals, arrays, tuples, records, objects, bound classes
 */
template <typename Node>
struct ts_prec : std::integral_constant<int, 2> {};

template <typename R, typename... Args>
struct ts_prec<anybind::detail::ts::function<R(Args...)>> : std::integral_constant<int, 0> {};

template <typename... Ts>
struct ts_prec<anybind::detail::ts::union_<Ts...>>
    : std::integral_constant<int, (sizeof...(Ts) > 1 ? 1 : 2)> {};

/*
 * Appends documentation text to a JSDoc comment body, whose lines are separated by '\n'.
 * Line endings are normalized and `*\/` is escaped so the text cannot close the comment.
 */
inline void jsdoc_append(std::string& body, std::string_view text) {
  for (size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (c == '\r') {
      if (i + 1 < text.size() && text[i + 1] == '\n') continue;
      body += '\n';
      continue;
    }
    body += c;
    if (c == '*' && i + 1 < text.size() && text[i + 1] == '/') body += '\\';
  }
  while (!body.empty() && (body.back() == '\n' || body.back() == ' ' || body.back() == '\t'))
    body.pop_back();
}

/* Puts a summary in front of the `@param` tags already in a JSDoc comment body. */
inline void jsdoc_prepend_summary(std::string& body, const char* summary) {
  std::string text;
  if (summary) jsdoc_append(text, summary);
  if (text.empty()) return;
  if (!body.empty()) text += "\n\n" + body;
  body = std::move(text);
}

/* Writes a JSDoc comment with the given body, or nothing for an empty body. */
inline void append_jsdoc(std::string& out, std::string_view indent, std::string_view body) {
  if (body.empty()) return;
  out += indent;
  out += "/**\n";
  for (size_t start = 0;;) {
    const size_t end = body.find('\n', start);
    auto line = body.substr(start, end == std::string_view::npos ? end : end - start);
    while (!line.empty() && (line.back() == ' ' || line.back() == '\t')) line.remove_suffix(1);
    out += indent;
    out += line.empty() ? " *" : " * ";
    out += line;
    out += '\n';
    if (end == std::string_view::npos) break;
    start = end + 1;
  }
  out += indent;
  out += " */\n";
}

inline void ts_append_quoted(std::string& out, std::string_view s) {
  out += '"';
  for (char c : s) {
    switch (c) {
      case '\\':
        out += "\\\\";
        break;
      case '"':
        out += "\\\"";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (static_cast<unsigned char>(c) < 0x20) {
          constexpr char hex[] = "0123456789abcdef";
          out += "\\u00";
          out += hex[static_cast<unsigned char>(c) >> 4];
          out += hex[c & 15];
        } else {
          out += c;
        }
        break;
    }
  }
  out += '"';
}

inline bool ts_is_ident(std::string_view s) {
  if (s.empty()) return false;
  for (size_t i = 0; i < s.size(); ++i) {
    const char c = s[i];
    const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$';
    const bool digit = c >= '0' && c <= '9';
    if (i == 0 ? !letter : !(letter || digit)) return false;
  }
  return true;
}

inline void ts_append_property_name(std::string& out, std::string_view name) {
  if (ts_is_ident(name))
    out += name;
  else
    ts_append_quoted(out, name);
}

/*
 * ECMAScript reserved words, which TypeScript rejects as function and parameter
 * names. `this` is included because TS would treat a parameter named `this` as
 * a `this` parameter and drop it from the arity.
 */
inline bool ts_is_reserved_word(std::string_view s) {
  static constexpr std::string_view reserved[] = {
      "arguments", "await",      "break",   "case",    "catch",      "class",     "const",
      "continue",  "debugger",   "default", "delete",  "do",         "else",      "enum",
      "eval",      "export",     "extends", "false",   "finally",    "for",       "function",
      "if",        "implements", "import",  "in",      "instanceof", "interface", "let",
      "new",       "null",       "package", "private", "protected",  "public",    "return",
      "static",    "super",      "switch",  "this",    "throw",      "true",      "try",
      "typeof",    "var",        "void",    "while",   "with",       "yield"};
  for (std::string_view word : reserved) {
    if (s == word) return true;
  }
  return false;
}

template <typename Node>
struct ts_serializer {
  static_assert(sizeof(Node) == 0, "anybind: unsupported TypeScript type descriptor");
};

template <typename Node, ts_dir Dir, int MinPrec>
void ts_write_wrapped(std::string& out, const ts_context& ctx) {
  using resolved = ts_resolve_t<Node, Dir>;
  constexpr bool parens = ts_prec<resolved>::value < MinPrec;
  if constexpr (parens) out += '(';
  ts_serializer<resolved>::template write<Dir>(out, ctx);
  if constexpr (parens) out += ')';
}

#define ANYBIND_TS_PRIMITIVE(node_type, text)                \
  template <>                                                \
  struct ts_serializer<anybind::detail::ts::node_type> {     \
    template <ts_dir>                                        \
    static void write(std::string& out, const ts_context&) { \
      out += text;                                           \
    }                                                        \
  }

ANYBIND_TS_PRIMITIVE(void_, "void");
ANYBIND_TS_PRIMITIVE(boolean, "boolean");
ANYBIND_TS_PRIMITIVE(number, "number");
ANYBIND_TS_PRIMITIVE(bigint, "bigint");
ANYBIND_TS_PRIMITIVE(string, "string");
ANYBIND_TS_PRIMITIVE(null, "null");
ANYBIND_TS_PRIMITIVE(undefined, "undefined");
ANYBIND_TS_PRIMITIVE(unknown, "unknown");
ANYBIND_TS_PRIMITIVE(never, "never");
ANYBIND_TS_PRIMITIVE(date, "Date");
ANYBIND_TS_PRIMITIVE(int8_array, "Int8Array");
ANYBIND_TS_PRIMITIVE(uint8_array, "Uint8Array");
ANYBIND_TS_PRIMITIVE(uint8_clamped_array, "Uint8ClampedArray");
ANYBIND_TS_PRIMITIVE(int16_array, "Int16Array");
ANYBIND_TS_PRIMITIVE(uint16_array, "Uint16Array");
ANYBIND_TS_PRIMITIVE(int32_array, "Int32Array");
ANYBIND_TS_PRIMITIVE(uint32_array, "Uint32Array");
ANYBIND_TS_PRIMITIVE(float32_array, "Float32Array");
ANYBIND_TS_PRIMITIVE(float64_array, "Float64Array");
ANYBIND_TS_PRIMITIVE(bigint64_array, "BigInt64Array");
ANYBIND_TS_PRIMITIVE(biguint64_array, "BigUint64Array");
ANYBIND_TS_PRIMITIVE(array_buffer_view, "ArrayBufferView");
ANYBIND_TS_PRIMITIVE(array_buffer, "ArrayBuffer");

#undef ANYBIND_TS_PRIMITIVE

template <auto V>
struct ts_serializer<anybind::detail::ts::literal<V>> {
  template <ts_dir>
  static void write(std::string& out, const ts_context&) {
    using T = std::decay_t<decltype(V)>;
    if constexpr (std::is_same_v<T, bool>) {
      out += V ? "true" : "false";
    } else if constexpr (std::is_integral_v<T>) {
      out += std::to_string(V);
    } else if constexpr (std::is_same_v<T, const char*>) {
      // Copy into a local pointer to avoid GCC -Waddress on static arrays.
      const char* s = V;
      ts_append_quoted(out, s ? std::string_view(s) : std::string_view{});
    } else {
      static_assert(sizeof(T) == 0, "anybind::detail::ts::literal: unsupported literal type");
    }
  }
};

template <typename T>
struct ts_serializer<anybind::detail::ts::array<T>> {
  template <ts_dir Dir>
  static void write(std::string& out, const ts_context& ctx) {
    ts_write_wrapped<T, Dir, 2>(out, ctx);
    out += "[]";
  }
};

template <typename T>
struct ts_serializer<anybind::detail::ts::promise<T>> {
  template <ts_dir Dir>
  static void write(std::string& out, const ts_context& ctx) {
    out += "Promise<";
    ts_write_wrapped<T, Dir, 0>(out, ctx);
    out += '>';
  }
};

template <typename... Ts>
struct ts_serializer<anybind::detail::ts::tuple<Ts...>> {
  template <ts_dir Dir>
  static void write(std::string& out, [[maybe_unused]] const ts_context& ctx) {
    out += '[';
    if constexpr (sizeof...(Ts) > 0) {
      size_t i = 0;
      auto append_elem = [&](auto tag) {
        using Elem = typename decltype(tag)::type;
        if (i++ > 0) out += ", ";
        ts_write_wrapped<Elem, Dir, 0>(out, ctx);
      };
      (append_elem(type_tag<Ts>{}), ...);
    }
    out += ']';
  }
};

template <typename Node, ts_dir Dir>
struct ts_union_collector {
  static void collect(std::vector<std::string>& parts, const ts_context& ctx) {
    std::string part;
    ts_write_wrapped<Node, Dir, 1>(part, ctx);
    for (const auto& existing : parts) {
      if (existing == part) return;
    }
    parts.push_back(std::move(part));
  }
};

template <ts_dir Dir, typename... Ts>
struct ts_union_collector<anybind::detail::ts::union_<Ts...>, Dir> {
  static void collect(std::vector<std::string>& parts, [[maybe_unused]] const ts_context& ctx) {
    (ts_union_collector<ts_resolve_t<Ts, Dir>, Dir>::collect(parts, ctx), ...);
  }
};

template <typename... Ts>
struct ts_serializer<anybind::detail::ts::union_<Ts...>> {
  template <ts_dir Dir>
  static void write(std::string& out, [[maybe_unused]] const ts_context& ctx) {
    if constexpr (sizeof...(Ts) == 0) {
      out += "never";
    } else {
      std::vector<std::string> parts;
      parts.reserve(sizeof...(Ts));
      (ts_union_collector<ts_resolve_t<Ts, Dir>, Dir>::collect(parts, ctx), ...);
      if (parts.empty()) {
        out += "never";
        return;
      }
      for (size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) out += " | ";
        out += parts[i];
      }
    }
  }
};

template <typename K, typename V>
struct ts_serializer<anybind::detail::ts::record<K, V>> {
  template <ts_dir Dir>
  static void write(std::string& out, const ts_context& ctx) {
    out += "Record<";
    ts_write_wrapped<K, Dir, 0>(out, ctx);
    out += ", ";
    ts_write_wrapped<V, Dir, 0>(out, ctx);
    out += '>';
  }
};

template <typename... Fields>
struct ts_serializer<anybind::detail::ts::object<Fields...>> {
  template <ts_dir Dir>
  static void write(std::string& out, [[maybe_unused]] const ts_context& ctx) {
    if constexpr (sizeof...(Fields) == 0) {
      out += "{}";
    } else {
      out += "{ ";
      size_t i = 0;
      auto append_field = [&](auto tag) {
        using F = typename decltype(tag)::type;
        if (i++ > 0) out += "; ";
        const char* raw_name = F::name;
        const std::string_view name = raw_name ? std::string_view(raw_name) : std::string_view{};
        ts_append_property_name(out, name);
        out += F::optional ? "?: " : ": ";
        ts_write_wrapped<typename F::type, Dir, 0>(out, ctx);
      };
      (append_field(type_tag<Fields>{}), ...);
      out += " }";
    }
  }
};

template <typename T>
struct is_ts_rest : std::false_type {};

template <typename T>
struct is_ts_rest<anybind::detail::ts::rest<T>> : std::true_type {};

template <typename T>
struct ts_rest_elem {
  using type = T;
};

template <typename T>
struct ts_rest_elem<anybind::detail::ts::rest<T>> {
  using type = T;
};

template <typename R, typename... Args>
struct ts_serializer<anybind::detail::ts::function<R(Args...)>> {
  /* Index of the first parameter from which every parameter accepts `undefined`. */
  static constexpr size_t first_omissible() {
    constexpr bool accepts[] = {ts_accepts_undefined_v<Args>..., false};
    size_t first = sizeof...(Args);
    while (first > 0 && accepts[first - 1]) --first;
    return first;
  }

  template <ts_dir Dir>
  static void write(std::string& out, const ts_context& ctx) {
    out += '(';
    if constexpr (sizeof...(Args) > 0) {
      // A function handed to JS (`out`) may be called without its trailing
      // optional parameters. A callback passed in (`in`) is always called by
      // C++ with every argument, so nothing is optional there.
      [[maybe_unused]] constexpr size_t omissible =
          Dir == ts_dir::out ? first_omissible() : sizeof...(Args);
      size_t i = 0;
      auto append_arg = [&](auto tag) {
        using ArgNode = typename decltype(tag)::type;
        if (i > 0) out += ", ";
        if constexpr (is_ts_rest<ArgNode>::value) {
          out += "...args: ";
          ts_write_wrapped<typename ts_rest_elem<ArgNode>::type, flip_dir(Dir), 2>(out, ctx);
          out += "[]";
          ++i;
        } else {
          out += "arg";
          out += std::to_string(i);
          out += i >= omissible ? "?: " : ": ";
          ++i;
          ts_write_wrapped<ArgNode, flip_dir(Dir), 0>(out, ctx);
        }
      };
      (append_arg(type_tag<Args>{}), ...);
    }
    out += ") => ";
    ts_write_wrapped<R, Dir, 0>(out, ctx);
  }
};

template <typename T>
struct ts_serializer<anybind::detail::ts::bound<T>> {
  template <ts_dir>
  static void write(std::string& out, const ts_context& ctx) {
    if (ctx.defer_bound) {
      append_bound_placeholder(out, type_id<intrinsic_t<T>>());
    } else if (ctx.resolve_bound) {
      out += ctx.resolve_bound(ctx.user_data, type_id<intrinsic_t<T>>());
    } else {
      out += "unknown";
    }
  }
};

template <typename Node>
std::string ts_format(ts_dir dir = ts_dir::out, const ts_context& ctx = {}) {
  std::string out;
  if (dir == ts_dir::in) {
    ts_write_wrapped<Node, ts_dir::in, 0>(out, ctx);
  } else {
    ts_write_wrapped<Node, ts_dir::out, 0>(out, ctx);
  }
  return out;
}

/* === Map and variant casters === */

/*
 * Whether `key`, looked up through the prototype chain of `obj`, belongs to the
 * intrinsic `Object.prototype` (built-ins such as `constructor`, `toString` or
 * the `__proto__` accessor) rather than to `obj` or one of its own prototypes.
 */
inline bool inherited_from_object_prototype(napi_env env, napi_value obj, napi_value key) {
  // The prototype of a fresh object is the intrinsic `Object.prototype`, even if
  // the global `Object` has been replaced.
  napi_value probe = nullptr;
  check(env, napi_create_object(env, &probe));
  napi_value object_proto = nullptr;
  check(env, napi_get_prototype(env, probe, &object_proto));
  napi_value current = nullptr;
  check(env, napi_get_prototype(env, obj, &current));
  // Bounded so a Proxy whose `getPrototypeOf` keeps returning new objects cannot loop forever.
  for (int depth = 0; depth < 1024; ++depth) {
    napi_valuetype type = napi_undefined;
    check(env, napi_typeof(env, current, &type));
    if (type != napi_object && type != napi_function) return false;
    bool own = false;
    check(env, napi_has_own_property(env, current, key, &own));
    if (own) {
      bool same = false;
      check(env, napi_strict_equals(env, current, object_proto, &same));
      return same;
    }
    check(env, napi_get_prototype(env, current, &current));
  }
  return false;
}

inline void expect_plain_object(napi_env env, napi_value value) {
  expect_type(env, value, napi_object, "object");
  bool is_arr = false;
  check(env, napi_is_array(env, value, &is_arr));
  if (is_arr) throw expected_error(env, value, "object");
}

/*
 * Defines `obj[key] = value` as an own, writable, enumerable, configurable
 * data property. Unlike assignment (`napi_set_property`), a `__proto__` key
 * creates a property instead of replacing the prototype, and inherited
 * setters are never invoked.
 */
inline void define_own_property(napi_env env, napi_value obj, napi_value key, napi_value value) {
  napi_property_descriptor desc{};
  desc.name = key;
  desc.value = value;
  desc.attributes =
      static_cast<napi_property_attributes>(napi_writable | napi_enumerable | napi_configurable);
  check(env, napi_define_properties(env, obj, 1, &desc));
}

inline void define_own_property(napi_env env, napi_value obj, const char* key, napi_value value) {
  napi_property_descriptor desc{};
  desc.utf8name = key;
  desc.value = value;
  desc.attributes =
      static_cast<napi_property_attributes>(napi_writable | napi_enumerable | napi_configurable);
  check(env, napi_define_properties(env, obj, 1, &desc));
}

template <typename K>
inline constexpr bool integer_key_v =
    std::is_integral_v<K> && !std::is_same_v<K, bool> && !std::is_same_v<K, char> &&
    !std::is_same_v<K, wchar_t> && !std::is_same_v<K, char16_t> && !std::is_same_v<K, char32_t>
#if defined(__cpp_char8_t)
    && !std::is_same_v<K, char8_t>
#endif
    ;

/* Converts map keys to and from the string property names of a JS object. */
template <typename K, typename = void>
struct map_key {
  static_assert(sizeof(K) == 0,
                "anybind: map keys must be std::string or an integer type other than bool and "
                "character types");
};

template <>
struct map_key<std::string> {
  using ts = anybind::detail::ts::string;
  static std::string from_name(std::string name) { return name; }
  static napi_value to_js(napi_env env, const std::string& key) {
    napi_value out = nullptr;
    check(env, napi_create_string_utf8(env, key.data(), key.size(), &out));
    return out;
  }
};

/*
 * An integer key is the canonical decimal name JS gives it (`"7"`, `"-3"`; not `"07"` or
 * `"-0"`), within the safe integer range like every number anybind converts.
 */
template <typename K>
struct map_key<K, std::enable_if_t<integer_key_v<K>>> {
  using ts = anybind::detail::ts::number;

  static K from_name(const std::string& name) {
    constexpr uint64_t max_safe = 9007199254740991ULL;
    const bool negative = !name.empty() && name[0] == '-';
    const size_t first = negative ? 1 : 0;
    const size_t digits = name.size() - first;
    bool ok = digits > 0 && digits <= 16 && (digits == 1 || name[first] != '0');
    uint64_t magnitude = 0;
    for (size_t i = first; ok && i < name.size(); ++i) {
      if (name[i] < '0' || name[i] > '9') {
        ok = false;
        break;
      }
      magnitude = magnitude * 10 + static_cast<uint64_t>(name[i] - '0');
    }
    ok = ok && magnitude <= max_safe && !(negative && magnitude == 0);
    if (ok) {
      if constexpr (std::is_signed_v<K>) {
        const int64_t number =
            negative ? -static_cast<int64_t>(magnitude) : static_cast<int64_t>(magnitude);
        if (number >= static_cast<int64_t>(std::numeric_limits<K>::min()) &&
            number <= static_cast<int64_t>(std::numeric_limits<K>::max()))
          return static_cast<K>(number);
      } else {
        if (!negative && magnitude <= static_cast<uint64_t>(std::numeric_limits<K>::max()))
          return static_cast<K>(magnitude);
      }
    }
    // The property name, already in the message, shows what was received.
    const int64_t safe = static_cast<int64_t>(max_safe);
    int64_t lo = 0;
    if constexpr (std::is_signed_v<K>) {
      lo = max_val(-safe, static_cast<int64_t>(std::numeric_limits<K>::min()));
    }
    const uint64_t hi = min_val(max_safe, static_cast<uint64_t>(std::numeric_limits<K>::max()));
    throw type_error("expected an integer key from " + std::to_string(lo) + " to " +
                     std::to_string(hi));
  }

  static napi_value to_js(napi_env env, K key) {
    if constexpr (sizeof(K) >= 8) {
      constexpr K max_safe = static_cast<K>(9007199254740991LL);
      bool safe = key <= max_safe;
      if constexpr (std::is_signed_v<K>) safe = safe && key >= -max_safe;
      if (!safe)
        throw std::range_error("64-bit map key is outside the safe JavaScript number range");
    }
    const std::string name = std::to_string(key);
    napi_value out = nullptr;
    check(env, napi_create_string_utf8(env, name.data(), name.size(), &out));
    return out;
  }
};

template <typename Map, typename V>
Map map_from_js(napi_env env, napi_value value) {
  using key_type = typename Map::key_type;
  using elem_t = intrinsic_t<V>;
  ANYBIND_DETAIL_NO_NESTED_VIEW(elem_t);
  expect_plain_object(env, value);
  napi_value keys = nullptr;
  check(env, napi_get_all_property_names(
                 env, value, napi_key_own_only,
                 static_cast<napi_key_filter>(napi_key_enumerable | napi_key_skip_symbols),
                 napi_key_numbers_to_strings, &keys));
  uint32_t len = 0;
  check(env, napi_get_array_length(env, keys, &len));
  Map result;
  for (uint32_t i = 0; i < len; ++i) {
    napi_value js_key = nullptr;
    check(env, napi_get_element(env, keys, i, &js_key));
    std::string name = type_caster<std::string>::from_js(env, js_key);
    napi_value js_val = nullptr;
    check(env, napi_get_property(env, value, js_key, &js_val));
    // Convert first so `name` is still intact for the error message.
    auto [key, elem] = [&]() -> std::pair<key_type, elem_t> {
      try {
        key_type converted_key = map_key<key_type>::from_name(name);
        return {std::move(converted_key), type_caster<elem_t>::from_js(env, js_val)};
      } catch (const type_error& e) {
        throw type_error("property '" + name + "': " + e.what());
      }
    }();
    result.emplace(std::move(key), std::move(elem));
  }
  return result;
}

template <typename Map>
napi_value map_to_js(napi_env env, Map&& value) {
  using elem_t = intrinsic_t<typename intrinsic_t<Map>::mapped_type>;
  napi_value obj = nullptr;
  check(env, napi_create_object(env, &obj));
  for (auto& [k, v] : value) {
    napi_value js_key = map_key<typename intrinsic_t<Map>::key_type>::to_js(env, k);
    napi_value js_val = type_caster<elem_t>::to_js(env, forward_element<Map>(v));
    define_own_property(env, obj, js_key, js_val);
  }
  return obj;
}

template <typename Map>
struct map_caster {
  using map_t = Map;
  using V = typename Map::mapped_type;
  using ts = anybind::detail::ts::record<typename map_key<typename Map::key_type>::ts, ts_of<V>>;

  static void validate_default(napi_env env, const Map& values) {
    if constexpr (has_default_validator<V>::value) {
      for (const auto& entry : values) validate_native_default<V>(env, entry.second);
    }
  }
  static Map from_js(napi_env env, napi_value value) { return map_from_js<Map, V>(env, value); }
  template <typename Container>
  static napi_value to_js(napi_env env, Container&& value) {
    return map_to_js(env, std::forward<Container>(value));
  }
};

template <typename K>
inline constexpr bool map_key_v = std::is_same_v<K, std::string> || integer_key_v<K>;

/* Maps with string or integer keys convert to and from plain JS objects. */
template <typename K, typename V, typename Compare, typename Alloc>
struct type_caster<std::map<K, V, Compare, Alloc>, std::enable_if_t<map_key_v<K>>>
    : map_caster<std::map<K, V, Compare, Alloc>> {};

template <typename K, typename V, typename Hash, typename KeyEqual, typename Alloc>
struct type_caster<std::unordered_map<K, V, Hash, KeyEqual, Alloc>, std::enable_if_t<map_key_v<K>>>
    : map_caster<std::unordered_map<K, V, Hash, KeyEqual, Alloc>> {};

template <>
struct type_caster<std::monostate> {
  using ts = anybind::detail::ts::null;
  static std::monostate from_js(napi_env env, napi_value value) {
    expect_type(env, value, napi_null, "null");
    return std::monostate{};
  }
  static napi_value to_js(napi_env env, std::monostate) {
    napi_value n = nullptr;
    check(env, napi_get_null(env, &n));
    return n;
  }
};

template <typename... Ts>
struct type_caster<std::variant<Ts...>> {
  using variant_t = std::variant<Ts...>;
  using ts = anybind::detail::ts::union_<ts_of<Ts>...>;

  static void validate_default(napi_env env, const variant_t& value) {
    if constexpr ((has_default_validator<Ts>::value || ...)) {
      std::visit(
          [env](const auto& item) {
            validate_native_default<intrinsic_t<decltype(item)>>(env, item);
          },
          value);
    }
  }

  template <size_t I>
  static bool try_alternative(napi_env env, napi_value value, std::optional<variant_t>& out) {
    if (out.has_value()) return true;
    using Alt = std::variant_alternative_t<I, variant_t>;
    try {
      out.emplace(std::in_place_index<I>, type_caster<intrinsic_t<Alt>>::from_js(env, value));
      return true;
    } catch (const type_error&) {
      return false;
    }
  }

  template <size_t... I>
  static variant_t from_js_impl(napi_env env, napi_value value, std::index_sequence<I...>) {
    std::optional<variant_t> out;
    (void)(try_alternative<I>(env, value, out) || ...);
    if (!out.has_value()) {
      ts_context ctx{};
      ctx.resolve_bound = [](void* data, const void* id) {
        return resolve_env_bound_name(static_cast<napi_env>(data), id);
      };
      ctx.user_data = env;
      throw expected_error(env, value, ts_format<ts>(ts_dir::in, ctx));
    }
    return std::move(*out);
  }

  static variant_t from_js(napi_env env, napi_value value) {
    // Unlike a top-level parameter, a view alternative has no owning storage.
    ANYBIND_DETAIL_NO_NESTED_VIEW(variant_t);
    return from_js_impl(env, value, std::index_sequence_for<Ts...>{});
  }

  template <typename Container>
  static napi_value to_js(napi_env env, Container&& value) {
    if (value.valueless_by_exception()) {
      throw std::runtime_error("anybind: variant is valueless by exception");
    }
    return std::visit(
        [env](auto&& alt) -> napi_value {
          return type_caster<intrinsic_t<decltype(alt)>>::to_js(env,
                                                                std::forward<decltype(alt)>(alt));
        },
        std::forward<Container>(value));
  }
};

/* === Per-environment type registry === */

/* Views of one native object can share a holder without sharing write access. */
struct instance_holder {
  virtual ~instance_holder() = default;
  virtual std::shared_ptr<const void> shared_owner() const { return {}; }
};

template <typename Holder>
struct typed_holder final : instance_holder {
  explicit typed_holder(Holder value) : holder(std::move(value)) {}
  std::shared_ptr<const void> shared_owner() const override {
    if constexpr (std::is_same_v<Holder, std::shared_ptr<typename Holder::element_type>>) {
      return holder;
    } else {
      return {};
    }
  }
  Holder holder;
};

class instance_cache;
struct type_info;
struct wrapped_instance;
using instance_key = std::pair<uintptr_t, uintptr_t>;
using instance_table = std::multimap<instance_key, wrapped_instance*>;

struct wrapped_instance {
  template <typename T>
  explicit wrapped_instance(T* p) : pointer(p), read_only(std::is_const_v<T>) {}

  const void* pointer;
  bool read_only;
  std::shared_ptr<instance_holder> holder;
  const type_info* type = nullptr;
  instance_cache* cache = nullptr;
  instance_table::iterator position;
  napi_ref weak = nullptr;
  std::vector<const wrapped_instance*> parents;
};

/* A view of the requested base subobject, retaining access to the original holder. */
struct instance_view {
  const wrapped_instance* owner = nullptr;
  const void* pointer = nullptr;

  template <typename T>
  T* get() const {
    if (!std::is_const_v<T> && owner->read_only) throw type_error(read_only_message);
    return static_cast<T*>(const_cast<void*>(pointer));
  }
};

template <typename Holder>
std::unique_ptr<wrapped_instance> hold_instance(Holder value) {
  auto view = std::make_unique<wrapped_instance>(value.get());
  view->holder = std::make_shared<typed_holder<Holder>>(std::move(value));
  return view;
}

template <typename T, typename D>
std::unique_ptr<wrapped_instance> own_instance(std::unique_ptr<T, D> value, bool shared) {
  if (shared) return hold_instance(std::shared_ptr<T>(std::move(value)));
  return hold_instance(std::move(value));
}

struct type_info {
  const type_info* base = nullptr;
  const void* (*to_base)(const void*) = nullptr;
  std::vector<const type_info*> derived;
  const void* id = nullptr;
  std::string name;
  std::string ts_alias;
  bool shared_holder = false;
  napi_type_tag tag{0, 0};
  napi_ref export_ref = nullptr;
  // Every registered enum value is exactly representable as a JavaScript number.
  std::unordered_set<double> enum_values;
  // Bound with anybind::flags: any integer in range converts, not only registered values.
  bool enum_flags = false;
  // JS can retain an accessor function after its property is deleted.
  std::vector<std::shared_ptr<void>> accessors;

  bool derives_from(const type_info& ancestor) const noexcept {
    for (auto* current = this; current; current = current->base) {
      if (current == &ancestor) return true;
    }
    return false;
  }

  const void* as_base(const void* pointer, const type_info& target) const noexcept {
    auto* current = this;
    while (current != &target) {
      if (!current->base) return nullptr;
      pointer = current->to_base(pointer);
      current = current->base;
    }
    return pointer;
  }
};

/* Index by root type and adjusted base address. Unrelated subobjects can share an address. */
class instance_cache {
  instance_table views_;

  static instance_key root(const type_info& type, const void* pointer) noexcept {
    auto* current = &type;
    while (current->base) {
      pointer = current->to_base(pointer);
      current = current->base;
    }
    return {reinterpret_cast<uintptr_t>(current), reinterpret_cast<uintptr_t>(pointer)};
  }

 public:
  void add(const type_info& type, wrapped_instance& view) {
    view.position = views_.emplace(root(type, view.pointer), &view);
    view.cache = this;
    view.type = &type;
  }

  void remove(wrapped_instance& view) noexcept {
    views_.erase(view.position);
    view.cache = nullptr;
  }

  void forget(const type_info& type) noexcept {
    for (auto it = views_.begin(); it != views_.end();) {
      auto& view = *(it++)->second;
      if (view.type == &type) remove(view);
    }
  }

  ~instance_cache() {
    for (const auto& entry : views_) entry.second->cache = nullptr;
  }

  /* A base can be declared after instances already exist. Rekey without allocating. */
  void reindex(napi_env env, const type_info& branch) noexcept {
    bool pending = false;
    napi_value saved_exc = nullptr;
    if (napi_is_exception_pending(env, &pending) == napi_ok && pending) {
      if (napi_get_and_clear_last_exception(env, &saved_exc) != napi_ok) saved_exc = nullptr;
    }
    for (auto it = views_.begin(); it != views_.end();) {
      auto pos = it++;
      auto& view = *pos->second;
      if (!view.type->derives_from(branch)) continue;
      // A dead borrowed view can await finalization after its parent has been collected.
      // Adjusting a virtual base pointer would then read freed native memory.
      if (!view.holder) {
        napi_value live = nullptr;
        if (napi_get_reference_value(env, view.weak, &live) != napi_ok || !live) {
          remove(view);
          continue;
        }
      }
      auto key = root(*view.type, view.pointer);
      if (key == pos->first) continue;
      auto node = views_.extract(pos);
      node.key() = key;
      view.position = views_.insert(std::move(node));
    }
    if (saved_exc != nullptr) napi_throw(env, saved_exc);
  }

  std::shared_ptr<instance_holder> owner(const type_info& type, const void* pointer) const {
    // A cleared weak JS reference can still own the pointee until its finalizer runs.
    const auto range = views_.equal_range(root(type, pointer));
    for (auto it = range.first; it != range.second; ++it) {
      auto& view = *it->second;
      if (view.holder && (view.type->as_base(view.pointer, type) == pointer ||
                          type.as_base(pointer, *view.type) == view.pointer))
        return view.holder;
    }
    return {};
  }

  /* Fresh storage proves that borrowed views at the same address have dangled. */
  void evict_borrowed(const type_info& type, const void* pointer) noexcept {
    const auto range = views_.equal_range(root(type, pointer));
    for (auto it = range.first; it != range.second;) {
      auto& view = *(it++)->second;
      if (!view.holder) remove(view);
    }
  }

  napi_value reuse(napi_env env, const type_info& type, wrapped_instance& incoming) {
    const auto range = views_.equal_range(root(type, incoming.pointer));
    if (!incoming.holder) incoming.holder = owner(type, incoming.pointer);
    const auto shared = incoming.holder ? incoming.holder->shared_owner() : nullptr;
    napi_value result = nullptr;
    for (auto it = range.first; it != range.second; ++it) {
      auto& view = *it->second;
      napi_value wrapper = nullptr;
      check(env, napi_get_reference_value(env, view.weak, &wrapper));
      if (!wrapper) continue;
      // A borrowed view cannot prove its object is still alive, so it is trusted only as
      // the requested type or one of its bases, and its pointer is never adjusted.
      const bool owned = static_cast<bool>(view.holder);
      if (!owned && !type.derives_from(*view.type)) continue;
      // Two subobjects of the same class can share a virtual root.
      const bool matches =
          view.type == &type ? view.pointer == incoming.pointer
                             : owned && view.type->as_base(view.pointer, type) == incoming.pointer;
      if (!matches && type.as_base(incoming.pointer, *view.type) != view.pointer) continue;
      // A later ownership transfer also keeps pre-existing borrowed views alive.
      if (!view.holder) view.holder = incoming.holder;
      if (view.holder != incoming.holder) {
        const auto other = view.holder->shared_owner();
        if (!shared || !other || shared.owner_before(other) || other.owner_before(shared)) continue;
      }
      if (!result && matches && view.read_only == incoming.read_only) result = wrapper;
    }
    return result;
  }
};

inline void link_class_prototypes(napi_env env, napi_ref child_ref, napi_ref base_ref) {
  napi_value child, base, child_proto, base_proto, previous;
  check(env, napi_get_reference_value(env, child_ref, &child));
  check(env, napi_get_reference_value(env, base_ref, &base));
  check(env, napi_get_named_property(env, child, "prototype", &child_proto));
  check(env, napi_get_named_property(env, base, "prototype", &base_proto));
  check(env, napi_get_prototype(env, child, &previous));

  // Node-API has no prototype setter. A bound member can shadow __proto__.
  napi_value global, reflect, setter;
  check(env, napi_get_global(env, &global));
  check(env, napi_get_named_property(env, global, "Reflect", &reflect));
  check(env, napi_get_named_property(env, reflect, "setPrototypeOf", &setter));
  auto set_prototype = [&](napi_value target, napi_value proto) {
    napi_value args[] = {target, proto}, result;
    check(env, napi_call_function(env, reflect, setter, 2, args, &result));
    bool changed;
    check(env, napi_get_value_bool(env, result, &changed));
    if (!changed) throw type_error("anybind: cannot set the prototype of the derived class");
  };
  set_prototype(child, base);
  try {
    set_prototype(child_proto, base_proto);
  } catch (...) {
    // A frozen prototype or a throwing proxy must not leave static members inherited.
    bool pending = false;
    check(env, napi_is_exception_pending(env, &pending));
    napi_value exception = nullptr;
    if (pending) check(env, napi_get_and_clear_last_exception(env, &exception));
    set_prototype(child, previous);
    if (pending) check(env, napi_throw(env, exception));
    throw;
  }
}

/*
 * Per-napi_env registry stored via `napi_set_instance_data`, so loading the
 * same addon across worker threads or multiple contexts stays isolated and
 * thread-safe, and every `napi_ref` is released when its environment exits.
 *
 * The addon's instance data is reserved for this registry. Its pointer is only
 * trusted if it matches the registry this module created for the environment,
 * so instance data replaced by user code is reported instead of misused.
 * Per-environment user state goes through `anybind::env_data<T>()`.
 */
class type_registry {
 public:
  type_registry() : env_salt_(next_env_salt()) {}

  type_registry(const type_registry&) = delete;
  type_registry& operator=(const type_registry&) = delete;

  static type_registry& get(napi_env env) {
    void* raw = nullptr;
    check(env, napi_get_instance_data(env, &raw));
    auto& table = owned_registries();
    if (raw != nullptr) {
      std::lock_guard<std::mutex> lock(table.mutex);
      auto it = table.owned.find(env);
      if (it != table.owned.end() && it->second == raw) return *it->second;
      throw std::runtime_error(
          "anybind: this addon's Node-API instance data was replaced by "
          "napi_set_instance_data(), which anybind reserves; store per-environment "
          "state with anybind::env_data<T>() instead");
    }

    auto reg = std::make_unique<type_registry>();
    {
      std::lock_guard<std::mutex> lock(table.mutex);
      table.owned[env] = reg.get();
    }
    napi_status status = napi_set_instance_data(env, reg.get(), &type_registry::finalize, nullptr);
    if (status != napi_ok) {
      {
        std::lock_guard<std::mutex> lock(table.mutex);
        auto it = table.owned.find(env);
        if (it != table.owned.end() && it->second == reg.get()) table.owned.erase(it);
      }
      check(env, status);
    }
    return *reg.release();
  }

  static type_registry* try_get(napi_env env) noexcept {
    void* raw = nullptr;
    if (napi_get_instance_data(env, &raw) != napi_ok || raw == nullptr) return nullptr;
    try {
      auto& table = owned_registries();
      std::lock_guard<std::mutex> lock(table.mutex);
      auto it = table.owned.find(env);
      return it != table.owned.end() && it->second == raw ? it->second : nullptr;
    } catch (...) {
      return nullptr;
    }
  }

  /* Per-environment user state backing `anybind::env_data<T>()`. */
  template <typename T>
  T& user_data() {
    const void* id = type_id<T>();
    for (auto& [key, ptr] : user_data_) {
      if (key == id) return *static_cast<T*>(ptr.get());
    }
    user_data_.reserve(user_data_.size() + 1);
    std::unique_ptr<void, void (*)(void*)> ptr(new T(), [](void* p) { delete static_cast<T*>(p); });
    T& data = *static_cast<T*>(ptr.get());
    user_data_.emplace_back(id, std::move(ptr));
    return data;
  }

  /* Takes ownership of `export_ref` (if non-null), including on error paths. */
  type_info& register_type(napi_env env, const void* id, std::string_view name,
                           napi_ref export_ref = nullptr, std::string_view ts_alias = {}) {
    if (types_.find(id) != types_.end()) {
      if (export_ref != nullptr) napi_delete_reference(env, export_ref);
      throw std::runtime_error("anybind: type '" + std::string(name) +
                               "' is already registered in this environment");
    }
    try {
      auto info = std::make_unique<type_info>();
      info->id = id;
      info->name = name;
      info->ts_alias = ts_alias;
      info->tag = napi_type_tag{env_salt_, ++next_tag_id_};
      auto [it, inserted] = types_.emplace(id, std::move(info));
      (void)inserted;
      // Transfer `export_ref` only after map insertion can no longer throw.
      it->second->export_ref = export_ref;
      return *it->second;
    } catch (...) {
      if (export_ref != nullptr) napi_delete_reference(env, export_ref);
      throw;
    }
  }

  /* Roll back a type whose export could not be published. */
  void unregister_type(napi_env env, const type_info& info) noexcept {
    instances.forget(info);
    if (info.export_ref) napi_delete_reference(env, info.export_ref);
    const auto id = info.id;
    types_.erase(id);
  }

  template <typename T>
  type_info& register_type(napi_env env, std::string name, napi_ref export_ref = nullptr) {
    return register_type(env, type_id<intrinsic_t<T>>(), name, export_ref);
  }

  const type_info* find(const void* id) const noexcept {
    auto it = types_.find(id);
    return it == types_.end() ? nullptr : it->second.get();
  }

  template <typename T>
  const type_info* find() const noexcept {
    return find(type_id<intrinsic_t<T>>());
  }

  type_info& registered_base(const void* id) {
    auto it = types_.find(id);
    if (it == types_.end() || !it->second->export_ref)
      throw std::invalid_argument("anybind: register the base class before declaring inheritance");
    return *it->second;
  }

  size_t size() const noexcept { return types_.size(); }

  /* The bound class whose type tag `object` carries, if any. Only used for error messages. */
  const type_info* tagged_type(napi_env env, napi_value object) const noexcept {
    for (const auto& [id, info] : types_) {
      bool matches = false;
      if (napi_check_object_type_tag(env, object, &info->tag, &matches) == napi_ok && matches)
        return info.get();
    }
    return nullptr;
  }

  instance_cache instances;

  napi_value parent_key(napi_env env) {
    napi_value key;
    if (parent_key_) {
      check(env, napi_get_reference_value(env, parent_key_, &key));
    } else {
      check(env, napi_create_symbol(env, nullptr, &key));
      check(env, napi_create_reference(env, key, 1, &parent_key_));
    }
    return key;
  }

  /* A native instance waiting to be adopted by the next class construction. */
  struct pending_instance {
    napi_value token;
    const type_info& type;
    std::unique_ptr<wrapped_instance>& instance;
  };
  pending_instance* pending = nullptr;

 private:
  static uint64_t next_env_salt() {
    // Give independent addons a random starting salt, then advance once per environment.
    static std::atomic<uint64_t> counter{initial_salt()};
    return counter.fetch_add(1, std::memory_order_relaxed);
  }

 public:
  /*
   * Starting salt for this addon. Mixes values that differ between addons and
   * between runs: the address of a static object of this addon (ASLR varies it
   * per run), a high-resolution clock, and a monotonic counter.
   */
  static uint64_t initial_salt() noexcept {
    static std::atomic<uint64_t> counter{0};
    uint64_t x = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(type_id<type_registry>()));
    x ^=
        static_cast<uint64_t>(std::chrono::high_resolution_clock::now().time_since_epoch().count());
    x ^= counter.fetch_add(1, std::memory_order_relaxed) * 0x9e3779b97f4a7c15ULL;
    // splitmix64 finalizer, so nearby inputs give unrelated salts.
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
  }

  static uint64_t fallback_salt() noexcept { return initial_salt(); }

 private:
  struct registry_table {
    std::mutex mutex;
    std::unordered_map<napi_env, type_registry*> owned;
  };

  /*
   * Registries this module created, per environment. Process-wide and immortal so
   * environment teardown on another thread or during shutdown never touches a
   * destroyed thread-local map.
   */
  static registry_table& owned_registries() {
    static auto* table = new registry_table();
    return *table;
  }

  void cleanup(napi_env env) noexcept {
    // User state may hold `ref<T>` handles, so release it while the env is usable,
    // newest first.
    while (!user_data_.empty()) user_data_.pop_back();
    for (auto& [id, info] : types_) {
      (void)id;
      if (info && info->export_ref != nullptr) {
        napi_delete_reference(env, info->export_ref);
        info->export_ref = nullptr;
      }
    }
    types_.clear();
    if (parent_key_) napi_delete_reference(env, parent_key_);
  }

  static void finalize(napi_env env, void* data, void*) noexcept {
    auto* reg = static_cast<type_registry*>(data);
    try {
      auto& table = owned_registries();
      std::lock_guard<std::mutex> lock(table.mutex);
      auto it = table.owned.find(env);
      if (it != table.owned.end() && it->second == reg) table.owned.erase(it);
    } catch (...) {
    }
    reg->cleanup(env);
    delete reg;
  }

  napi_ref parent_key_ = nullptr;
  uint64_t env_salt_;
  uint64_t next_tag_id_ = 0;
  std::unordered_map<const void*, std::unique_ptr<type_info>> types_;
  std::vector<std::pair<const void*, std::unique_ptr<void, void (*)(void*)>>> user_data_;
};

inline std::string resolve_env_bound_name(napi_env env, const void* id) {
  const type_registry* reg = type_registry::try_get(env);
  const type_info* info = reg ? reg->find(id) : nullptr;
  return info ? info->name : std::string("unknown");
}

inline std::string format_number(napi_env env, double d) {
  napi_value number = nullptr;
  napi_value text = nullptr;
  if (napi_create_double(env, d, &number) == napi_ok &&
      napi_coerce_to_string(env, number, &text) == napi_ok) {
    char buf[32];
    size_t len = 0;
    if (napi_get_value_string_utf8(env, text, buf, sizeof buf, &len) == napi_ok) {
      return std::string(buf, len);
    }
  }
  clear_pending_exception(env);
  return std::to_string(d);
}

inline const char* typedarray_name(napi_typedarray_type type) noexcept {
  switch (type) {
    case napi_int8_array:
      return "Int8Array";
    case napi_uint8_array:
      return "Uint8Array";
    case napi_uint8_clamped_array:
      return "Uint8ClampedArray";
    case napi_int16_array:
      return "Int16Array";
    case napi_uint16_array:
      return "Uint16Array";
#ifdef NODE_API_HAS_FLOAT16_ARRAY
    case napi_float16_array:
      return "Float16Array";
#endif
    case napi_int32_array:
      return "Int32Array";
    case napi_uint32_array:
      return "Uint32Array";
    case napi_float32_array:
      return "Float32Array";
    case napi_float64_array:
      return "Float64Array";
    case napi_bigint64_array:
      return "BigInt64Array";
    case napi_biguint64_array:
      return "BigUint64Array";
    default:
      return "TypedArray";
  }
}

/* Names an object by what Node-API can tell without running JS code. */
inline std::string describe_object(napi_env env, napi_value value) {
  bool is = false;
  if (napi_is_array(env, value, &is) == napi_ok && is) return "array";
  if (napi_is_typedarray(env, value, &is) == napi_ok && is) {
    napi_typedarray_type type = napi_uint8_array;
    if (napi_get_typedarray_info(env, value, &type, nullptr, nullptr, nullptr, nullptr) ==
        napi_ok) {
      return typedarray_name(type);
    }
    return "TypedArray";
  }
  if (napi_is_dataview(env, value, &is) == napi_ok && is) return "DataView";
  if (napi_is_arraybuffer(env, value, &is) == napi_ok && is) return "ArrayBuffer";
  if (napi_is_date(env, value, &is) == napi_ok && is) return "Date";
  if (napi_is_promise(env, value, &is) == napi_ok && is) return "Promise";
  if (napi_is_error(env, value, &is) == napi_ok && is) return "Error";
  if (const auto* registry = type_registry::try_get(env)) {
    if (const auto* type = registry->tagged_type(env, value)) return type->name;
  }
  return "object";
}

inline std::string describe_value(napi_env env, napi_value value) {
  napi_valuetype type = napi_undefined;
  if (napi_typeof(env, value, &type) != napi_ok) return "an unknown value";
  switch (type) {
    case napi_undefined:
      return "undefined";
    case napi_null:
      return "null";
    case napi_boolean: {
      bool b = false;
      napi_get_value_bool(env, value, &b);
      return b ? "true" : "false";
    }
    case napi_number: {
      double d = 0;
      napi_get_value_double(env, value, &d);
      return format_number(env, d);
    }
    case napi_bigint: {
      // Long bigints are named by type only; a 64-bit range error never needs the digits.
      napi_value text = nullptr;
      char buf[48];
      size_t len = 0;
      if (napi_coerce_to_string(env, value, &text) == napi_ok &&
          napi_get_value_string_utf8(env, text, buf, sizeof buf, &len) == napi_ok &&
          len + 1 < sizeof buf) {
        return std::string(buf, len) + "n";
      }
      clear_pending_exception(env);
      return "bigint";
    }
    case napi_string:
      return "string";
    case napi_symbol:
      return "symbol";
    case napi_function:
      return "function";
    case napi_external:
      return "external";
    default:
      return describe_object(env, value);
  }
}

template <typename E>
struct type_caster<E, std::enable_if_t<std::is_enum_v<E>>> {
  using ts = anybind::detail::ts::bound<E>;
  static constexpr uint32_t js_kinds = js_kind::number;
  using underlying = std::underlying_type_t<E>;

  static const type_info& info_for(napi_env env) {
    const auto* registry = type_registry::try_get(env);
    const auto* info = registry ? registry->find<E>() : nullptr;
    if (!info) throw std::runtime_error("anybind: enum is not registered in this environment");
    return *info;
  }

  /* Whether a JS number is an exact, safe integer in range of the underlying type. */
  static bool fits(double number) {
    constexpr double max_safe = 9007199254740991.0;
    using limits = std::numeric_limits<underlying>;
    // Bounds beyond the safe range are clamped to it, so they convert exactly.
    const double lo = max_val(-max_safe, static_cast<double>(limits::min()));
    const double hi = min_val(max_safe, static_cast<double>(limits::max()));
    return number >= lo && number <= hi && std::trunc(number) == number;
  }

  static E from_js(napi_env env, napi_value value) {
    const auto& info = info_for(env);
    expect_type(env, value, napi_number, "a value of enum " + info.name);
    double number = 0;
    check(env, napi_get_value_double(env, value, &number));
    if (info.enum_flags) {
      if (!fits(number)) throw expected_error(env, value, "an integer value of enum " + info.name);
    } else if (!info.enum_values.count(number)) {
      throw expected_error(env, value, "a registered value of enum " + info.name);
    }
    return static_cast<E>(static_cast<underlying>(number));
  }

  static void validate_default(napi_env env, E value) {
    const auto& info = info_for(env);
    if (!info.enum_flags && !info.enum_values.count(static_cast<double>(value))) {
      throw std::runtime_error("anybind: default value for enum " + info.name +
                               " is not a registered value");
    }
  }

  static napi_value to_js(napi_env env, E value) {
    const auto number = +static_cast<underlying>(value);
    const auto& info = info_for(env);
    // This is C++ producing a value, not bad JS input, so these are plain Errors.
    if (!info.enum_flags && !info.enum_values.count(static_cast<double>(value))) {
      throw std::runtime_error("anybind: cannot convert " + std::to_string(number) + " to enum " +
                               info.name +
                               ": it is not a registered value (bind the enum with "
                               "anybind::flags to allow combinations)");
    }
    // The integer caster rejects 64-bit values outside the safe range.
    return type_caster<decltype(number)>::to_js(env, number);
  }
};

/* Stub generation fails if a signature still contains an unresolved type name. */
constexpr std::string_view unregistered_type_ts = "unknown /* anybind: type not registered */";

enum class signature_use { declaration, diagnostic };

/* Resolve bound types to local names in declarations and JS export names in diagnostics. */
inline std::string resolve_bound_placeholders(std::string_view text, const type_registry* reg,
                                              signature_use use) {
  std::string out;
  out.reserve(text.size());
  size_t pos = 0;
  while (pos < text.size()) {
    const size_t begin = text.find('\x01', pos);
    const size_t end = begin == std::string_view::npos ? begin : text.find('\x02', begin);
    if (end == std::string_view::npos) {
      out.append(text.substr(pos));
      break;
    }
    out.append(text.substr(pos, begin - pos));
    uintptr_t bits = 0;
    for (size_t i = begin + 1; i < end; ++i) {
      const char c = text[i];
      bits = (bits << 4) | static_cast<uintptr_t>(c <= '9' ? c - '0' : c - 'a' + 10);
    }
    const type_info* info = reg ? reg->find(reinterpret_cast<const void*>(bits)) : nullptr;
    if (info) {
      out += use == signature_use::declaration && !info->ts_alias.empty() ? info->ts_alias
                                                                          : info->name;
    } else {
      out += use == signature_use::declaration ? unregistered_type_ts : "unknown";
    }
    pos = end + 1;
  }
  return out;
}

/* === Callable introspection === */

template <typename F>
struct function_traits : function_traits<decltype(&F::operator())> {};

template <typename R, typename... A>
struct function_traits<R (*)(A...)> {
  using return_type = R;
  using args = type_list<A...>;
  template <size_t I>
  using arg_type = std::tuple_element_t<I, std::tuple<A...>>;
  static constexpr size_t arity = sizeof...(A);
  static constexpr bool const_method = false;
};
template <typename R, typename... A>
struct function_traits<R (*)(A...) noexcept> : function_traits<R (*)(A...)> {};
template <typename C, typename R, typename... A>
struct function_traits<R (C::*)(A...)> : function_traits<R (*)(A...)> {};
template <typename C, typename R, typename... A>
struct function_traits<R (C::*)(A...) const> : function_traits<R (*)(A...)> {
  static constexpr bool const_method = true;
};
template <typename C, typename R, typename... A>
struct function_traits<R (C::*)(A...) noexcept> : function_traits<R (*)(A...)> {};
template <typename C, typename R, typename... A>
struct function_traits<R (C::*)(A...) const noexcept> : function_traits<R (C::*)(A...) const> {};
template <typename C, typename R, typename... A>
struct function_traits<R (C::*)(A...) &> : function_traits<R (*)(A...)> {};
template <typename C, typename R, typename... A>
struct function_traits<R (C::*)(A...) const&> : function_traits<R (C::*)(A...) const> {};
template <typename C, typename R, typename... A>
struct function_traits<R (C::*)(A...) & noexcept> : function_traits<R (*)(A...)> {};
template <typename C, typename R, typename... A>
struct function_traits<R (C::*)(A...) const & noexcept> : function_traits<R (C::*)(A...) const> {};

template <typename List>
struct type_list_split {
  using head = void;
  using tail = type_list<>;
};
template <typename H, typename... T>
struct type_list_split<type_list<H, T...>> {
  using head = H;
  using tail = type_list<T...>;
};

/* A receiver parameter: a reference or pointer to the instance a callable is bound on. */
template <typename P>
struct receiver_param {
  static constexpr bool pointer = std::is_pointer_v<std::remove_cv_t<std::remove_reference_t<P>>>;
  using target =
      std::conditional_t<pointer,
                         std::remove_pointer_t<std::remove_cv_t<std::remove_reference_t<P>>>,
                         std::remove_reference_t<P>>;
  static constexpr bool valid = pointer || std::is_lvalue_reference_v<P>;
};

/*
 * The signature of a callable bound on `Owner` (void for a static callable), without the
 * instance it receives. A member function receives it as `this`. Any other callable bound
 * on a class receives it through its first parameter, a reference or pointer to `Owner` or
 * one of its bases, whose constness decides whether a read-only instance is accepted.
 */
template <typename F, typename Owner,
          bool Explicit = !std::is_void_v<Owner> && !std::is_member_function_pointer_v<F>>
struct bound_traits : function_traits<F> {
  static constexpr bool pointer_receiver = false;
  static constexpr bool const_receiver = function_traits<F>::const_method;
};

template <typename F, typename Owner>
struct bound_traits<F, Owner, true> {
 private:
  using all = function_traits<F>;
  using split = type_list_split<typename all::args>;
  using receiver = receiver_param<typename split::head>;
  using target = std::remove_cv_t<typename receiver::target>;
  static_assert(receiver::valid &&
                    (std::is_same_v<target, Owner> || std::is_base_of_v<target, Owner>),
                "anybind::class_: a callable bound as an instance member must take the instance as "
                "its first parameter (T&, const T&, T* or const T*); use def_static otherwise");

 public:
  using return_type = typename all::return_type;
  using args = typename split::tail;
  template <size_t I>
  using arg_type = typename all::template arg_type<I + 1>;
  static constexpr size_t arity = all::arity > 0 ? all::arity - 1 : 0;
  static constexpr bool pointer_receiver = receiver::pointer;
  static constexpr bool const_receiver = std::is_const_v<typename receiver::target>;
};

/* Passes the instance the way the bound callable takes it: by reference, or by pointer. */
template <typename Traits, typename This>
decltype(auto) receiver_arg(This& self) {
  if constexpr (Traits::pointer_receiver) {
    return std::addressof(self);
  } else {
    return (self);
  }
}

/* === Argument specs === */

template <typename T>
struct is_arg : std::false_type {};
template <>
struct is_arg<arg> : std::true_type {};
template <typename T>
struct is_arg<arg_v<T>> : std::true_type {};

template <typename Policy>
using enable_if_policy_t =
    std::enable_if_t<std::is_base_of_v<return_value_policy::tag, Policy>, int>;

/* Lets a misplaced `anybind::doc` reach the static_assert that explains where it goes. */
template <typename T>
struct is_arg_or_doc : std::bool_constant<is_arg<T>::value || std::is_same_v<T, doc>> {};

template <typename T>
struct arg_slot {
  std::string name;
  std::optional<T> default_value;
  std::string description;
};

inline std::string text_or_empty(const char* text) { return text ? text : ""; }

/*
 * Whether arithmetic value `v` survives conversion to `T` without being
 * truncated or overflowing. Every comparison is ordered so that no step of
 * the check itself performs an out-of-range (undefined) conversion.
 */
template <typename T, typename V>
bool arithmetic_value_fits(V v) {
  using LT = std::numeric_limits<T>;
  using LV = std::numeric_limits<V>;
  if constexpr (std::is_integral_v<T> && std::is_integral_v<V>) {
    // Ranges that trivially fit are skipped to avoid always-true comparisons.
    if constexpr (std::is_signed_v<V> && !std::is_signed_v<T>) {
      if (v < 0) return false;
      if constexpr (LV::digits <= LT::digits) {
        return true;
      } else {
        using UV = std::make_unsigned_t<V>;
        return static_cast<UV>(v) <= static_cast<UV>(LT::max());
      }
    } else if constexpr (LV::digits <= LT::digits) {
      return true;
    } else if constexpr (!std::is_signed_v<V> && std::is_signed_v<T>) {
      return v <= static_cast<std::make_unsigned_t<T>>(LT::max());
    } else if constexpr (std::is_signed_v<V>) {
      // T is narrower than V here, so its limits are representable as V.
      return v >= static_cast<V>(LT::min()) && v <= static_cast<V>(LT::max());
    } else {
      return v <= static_cast<V>(LT::max());
    }
  } else if constexpr (std::is_integral_v<T>) {
    // Floating-point value into an integer: must be integral and in [lo, hi).
    const V hi = std::ldexp(V{1}, LT::digits);
    const V lo = std::is_signed_v<T> ? -hi : V{0};
    return v >= lo && v < hi && std::trunc(v) == v;
  } else if constexpr (std::is_integral_v<V>) {
    // Integer into a floating-point type: must be exactly representable.
    // Every integer with at most LT::digits significant bits is exact.
    if constexpr (LV::digits <= LT::digits) {
      return true;
    } else {
      using wide = std::conditional_t<std::is_signed_v<V>, intmax_t, uintmax_t>;
      const wide limit = wide{1} << LT::digits;  // LT::digits < LV::digits, so no overflow
      const wide w = static_cast<wide>(v);
      if constexpr (std::is_signed_v<V>) {
        return w >= -limit && w <= limit;
      } else {
        return w <= limit;
      }
    }
  } else {
    // Floating-point into floating-point: rounding is fine, overflow is not.
    if (!std::isfinite(v)) return true;
    return std::fabs(static_cast<long double>(v)) <= static_cast<long double>(LT::max());
  }
}

template <typename T, typename V>
void check_default_value([[maybe_unused]] const char* name, [[maybe_unused]] const V& value) {
  static_assert(std::is_copy_constructible_v<storage_t<T>>,
                "anybind::arg: stored defaults must be copyable for repeated calls");
  if constexpr (std::is_arithmetic_v<T> && std::is_arithmetic_v<V>) {
    if (!arithmetic_value_fits<T>(value)) {
      throw std::invalid_argument(std::string("anybind::arg(\"") + (name ? name : "") +
                                  "\"): default value does not fit the parameter type");
    }
  }
}

template <typename A>
arg_slot<storage_t<A>> make_arg_slot(const arg& a) {
  return arg_slot<storage_t<A>>{text_or_empty(a.name), std::nullopt, text_or_empty(a.description)};
}

template <typename A, typename V>
arg_slot<storage_t<A>> make_arg_slot(arg_v<V>&& a) {
  using T = intrinsic_t<A>;
  using S = storage_t<A>;
  static_assert(!(std::is_lvalue_reference_v<A> && !std::is_const_v<std::remove_reference_t<A>> &&
                  is_bound_class_v<T>),
                "anybind::arg: a mutable bound-class reference parameter (T&) cannot have a "
                "default value");
  static_assert(std::is_convertible_v<V&&, T>,
                "anybind::arg: default value is not convertible to the parameter type");
  check_default_value<T>(a.name, a.value);
  // Explicit: arithmetic narrowing was range-checked above.
  return arg_slot<S>{text_or_empty(a.name),
                     std::optional<S>(caster_storage<T>::store(static_cast<T>(std::move(a.value)))),
                     text_or_empty(a.description)};
}

template <typename A, typename V>
arg_slot<storage_t<A>> make_arg_slot(const arg_v<V>& a) {
  using T = intrinsic_t<A>;
  using S = storage_t<A>;
  static_assert(!(std::is_lvalue_reference_v<A> && !std::is_const_v<std::remove_reference_t<A>> &&
                  is_bound_class_v<T>),
                "anybind::arg: a mutable bound-class reference parameter (T&) cannot have a "
                "default value");
  static_assert(std::is_convertible_v<const V&, T>,
                "anybind::arg: default value is not convertible to the parameter type");
  check_default_value<T>(a.name, a.value);
  return arg_slot<S>{text_or_empty(a.name),
                     std::optional<S>(caster_storage<T>::store(static_cast<T>(a.value))),
                     text_or_empty(a.description)};
}

/* Overload 1: no arg() specs passed (backward compatible). */
template <typename... A>
std::tuple<arg_slot<storage_t<A>>...> make_arg_slots(type_list<A...>) {
  return {};
}

/* Overload 2: one arg() spec per parameter. */
template <typename FirstA, typename... RestA, typename FirstExtra, typename... RestExtra>
std::tuple<arg_slot<storage_t<FirstA>>, arg_slot<storage_t<RestA>>...> make_arg_slots(
    type_list<FirstA, RestA...>, FirstExtra&& first, RestExtra&&... rest) {
  return {make_arg_slot<FirstA>(std::forward<FirstExtra>(first)),
          make_arg_slot<RestA>(std::forward<RestExtra>(rest))...};
}

/* Whether the parameter type of `Slot` (an `arg_slot<T>`) accepts `undefined`. */
template <typename Slot>
struct slot_accepts_undefined
    : std::bool_constant<
          ts_accepts_undefined_v<ts_of<typename decltype(Slot::default_value)::value_type>>> {};

/*
 * A trailing parameter may be omitted if it has a default or its type accepts
 * `undefined` (e.g. `std::optional`); a missing argument converts as `undefined`.
 * Written without a generic lambda, which MSVC fails to compile here.
 */
template <typename SlotsTuple, size_t... I>
size_t compute_min_args([[maybe_unused]] const SlotsTuple& slots, std::index_sequence<I...>) {
  size_t min_args = 0;
  if constexpr (sizeof...(I) > 0) {
    const bool required[] = {
        (!std::get<I>(slots).default_value.has_value() &&
         !slot_accepts_undefined<std::tuple_element_t<I, SlotsTuple>>::value)...};
    for (size_t i = 0; i < sizeof...(I); ++i) {
      if (required[i]) min_args = i + 1;
    }
  }
  return min_args;
}

/* === Calling C++ from JS === */

/* Recreates a `js_error` as a JavaScript error of the same kind, or returns null. */
ANYBIND_COLD inline napi_value make_js_error(napi_env env, const js_error& e) noexcept {
  napi_value msg = nullptr;
  napi_value err = nullptr;
  if (napi_create_string_utf8(env, e.message().c_str(), e.message().size(), &msg) != napi_ok) {
    return nullptr;
  }
  napi_status status;
  if (e.name() == "TypeError") {
    status = napi_create_type_error(env, nullptr, msg, &err);
  } else if (e.name() == "RangeError") {
    status = napi_create_range_error(env, nullptr, msg, &err);
  } else {
    status = napi_create_error(env, nullptr, msg, &err);
  }
  if (status != napi_ok) return nullptr;
  auto set = [&](const char* key, const std::string& text) {
    napi_value str = nullptr;
    if (napi_create_string_utf8(env, text.c_str(), text.size(), &str) != napi_ok ||
        napi_set_named_property(env, err, key, str) != napi_ok) {
      clear_pending_exception(env);
    }
  };
  if (!e.name().empty() && e.name() != "Error" && e.name() != "TypeError" &&
      e.name() != "RangeError") {
    set("name", e.name());
  }
  if (!e.stack().empty()) set("stack", e.stack());
  return err;
}

/* Runs `fn` and translates any C++ exception into a pending JS exception. */
template <typename Fn>
napi_value guard(napi_env env, Fn&& fn) noexcept {
  try {
    return fn();
  } catch (const error_already_set&) {
    // A JS exception is already pending; let it propagate.
  } catch (const js_error& e) {
    if (napi_value err = make_js_error(env, e)) {
      napi_throw(env, err);
    } else {
      napi_throw_error(env, nullptr, e.what());
    }
  } catch (const type_error& e) {
    napi_throw_type_error(env, nullptr, e.what());
  } catch (const std::exception& e) {
    napi_throw_error(env, nullptr, e.what());
  } catch (...) {
    napi_throw_error(env, nullptr, "unknown C++ exception");
  }
  return nullptr;
}

template <typename A>
inline constexpr bool mutable_class_reference_v =
    std::is_lvalue_reference_v<A> && !std::is_const_v<std::remove_reference_t<A>> &&
    is_bound_class_v<intrinsic_t<A>>;

/* Handle and callback conversions return the requested C++ type directly. */
template <typename T>
T cast_from_js(napi_env env, napi_value value) {
  static_assert(!contains_view_v<T>,
                "anybind: cannot convert a JS value into a std::string_view (or container holding "
                "one) without owning storage; use std::string (or std::u16string) instead");
  static_assert(!std::is_reference_v<T> ||
                    (std::is_lvalue_reference_v<T> && is_bound_class_v<intrinsic_t<T>>),
                "anybind: cannot convert a JS value to a reference of a non-class type; convert "
                "by value instead");
  if constexpr (mutable_class_reference_v<T>) {
    return type_caster<intrinsic_t<T>>::from_js(env, value).mutable_value();
  } else {
    return type_caster<intrinsic_t<T>>::from_js(env, value);
  }
}

/*
 * JS value kinds `type_caster<T>` accepts: its `js_kinds` member if it declares
 * one (when it accepts more than its TS type says), else derived from its `ts`.
 */
template <typename T, typename = void>
struct caster_kinds_impl : std::integral_constant<uint32_t, ts_kinds_v<ts_of<T>>> {};

template <typename T>
struct caster_kinds_impl<T, std::void_t<decltype(type_caster<T>::js_kinds)>>
    : std::integral_constant<uint32_t, type_caster<T>::js_kinds> {};

template <typename T>
struct caster_kinds_impl<std::optional<T>>
    : std::integral_constant<uint32_t,
                             caster_kinds_impl<intrinsic_t<T>>::value | js_kind::undefined> {};

template <typename... Ts>
struct caster_kinds_impl<std::variant<Ts...>>
    : std::integral_constant<uint32_t,
                             (uint32_t{0} | ... | caster_kinds_impl<intrinsic_t<Ts>>::value)> {};

template <typename T>
struct caster_kinds : caster_kinds_impl<intrinsic_t<T>> {};

[[noreturn]] ANYBIND_COLD inline void throw_arg_type_error(const std::string* callee, size_t index,
                                                           std::string_view name,
                                                           const char* what) {
  std::string message;
  if (callee) message = *callee + "(): ";
  message += "argument " + std::to_string(index + 1);
  if (!name.empty()) {
    message += " (";
    message += name;
    message += ')';
  }
  message += ": ";
  message += what;
  throw type_error(std::move(message));
}

template <typename A>
storage_t<A> load_arg(napi_env env, napi_value* argv, size_t argc, size_t index,
                      const arg_slot<storage_t<A>>& slot, const std::string* callee = nullptr) {
  using T = intrinsic_t<A>;
  constexpr bool accepts_undefined = (caster_kinds<A>::value & js_kind::undefined) != 0;
  try {
    if constexpr (std::is_copy_constructible_v<storage_t<T>>) {
      if (slot.default_value) {
        if (index >= argc) {
          validate_native_default<T>(env, *slot.default_value);
          return *slot.default_value;
        }
        if constexpr (accepts_undefined) {
          napi_valuetype actual = napi_undefined;
          check(env, napi_typeof(env, argv[index], &actual));
          if (actual == napi_undefined) {
            validate_native_default<T>(env, *slot.default_value);
            return *slot.default_value;
          }
        }
      }
    }
    auto converted = type_caster<T>::from_js(env, argv[index]);
    if constexpr (mutable_class_reference_v<A>) (void)converted.mutable_value();
    return converted;
  } catch (const type_error& e) {
    if constexpr (std::is_copy_constructible_v<storage_t<T>> && !accepts_undefined) {
      if (slot.default_value && index < argc) {
        napi_valuetype actual = napi_undefined;
        check(env, napi_typeof(env, argv[index], &actual));
        if (actual == napi_undefined) {
          try {
            validate_native_default<T>(env, *slot.default_value);
          } catch (const type_error& ve) {
            throw_arg_type_error(callee, index, slot.name, ve.what());
          }
          return *slot.default_value;
        }
      }
    }
    throw_arg_type_error(callee, index, slot.name, e.what());
  }
}

/*
 * Hands a converted argument to the bound function. Each stored value is used
 * exactly once, so by-value and rvalue-reference parameters receive it by
 * move instead of a copy; lvalue-reference parameters bind to the stored
 * value. View types (`std::string_view`) are rebuilt from their owning
 * storage by `caster_storage::unwrap` and returned by value.
 */
template <typename A, typename S>
decltype(auto) forward_arg(S& stored) {
  using T = intrinsic_t<A>;
  static_assert(!(std::is_rvalue_reference_v<A> && is_bound_class_v<T>),
                "anybind: a bound class parameter cannot be an rvalue reference, since JS keeps "
                "owning the instance; take it by value (a copy) or by reference");
  if constexpr (mutable_class_reference_v<A>) {
    return stored.mutable_value();
  } else if constexpr (std::is_lvalue_reference_v<A> || !std::is_same_v<S, T>) {
    return caster_storage<T>::unwrap(stored);
  } else {
    return std::move(stored);
  }
}

/* The kind of a JS value; never runs user code (no getters, no proxy traps). */
inline uint32_t js_kind_of(napi_env env, napi_value value) {
  napi_valuetype type = napi_undefined;
  check(env, napi_typeof(env, value, &type));
  switch (type) {
    case napi_undefined:
      return js_kind::undefined;
    case napi_null:
      return js_kind::null;
    case napi_boolean:
      return js_kind::boolean;
    case napi_number:
      return js_kind::number;
    case napi_string:
      return js_kind::string;
    case napi_symbol:
      return js_kind::symbol;
    case napi_function:
      return js_kind::function;
    case napi_external:
      return js_kind::external;
    case napi_bigint:
      return js_kind::bigint;
    case napi_object: {
      bool is_array = false;
      check(env, napi_is_array(env, value, &is_array));
      return is_array ? js_kind::array : js_kind::object;
    }
  }
  return js_kind::any;
}

/* Converts the JS arguments into owned storage. Braced initialization keeps it left to right. */
template <typename... A, typename SlotsTuple, size_t... I>
std::tuple<storage_t<A>...> load_args([[maybe_unused]] napi_env env,
                                      [[maybe_unused]] napi_value* argv,
                                      [[maybe_unused]] size_t argc,
                                      [[maybe_unused]] const SlotsTuple& slots, type_list<A...>,
                                      std::index_sequence<I...>,
                                      [[maybe_unused]] const std::string* callee = nullptr) {
  return std::tuple<storage_t<A>...>{
      load_arg<A>(env, argv, argc, I, std::get<I>(slots), callee)...};
}

/* Untagged objects are never unwrapped. Each edge adjusts to its own base subobject. */
inline instance_view find_instance(napi_env env, napi_value value, const type_info& type) {
  bool matches = false;
  const napi_status status = napi_check_object_type_tag(env, value, &type.tag, &matches);
  if (status != napi_ok) {
    if (status == napi_object_expected) return {};
    if (status == napi_pending_exception) {
      // Some Node-API implementations coerce via ToObject and throw on null/undefined.
      clear_pending_exception(env);
      return {};
    }
    check(env, status);
  }
  if (matches) {
    void* native = nullptr;
    check(env, napi_unwrap(env, value, &native));
    if (!native) throw type_error("anybind: empty native instance");
    auto* owner = static_cast<wrapped_instance*>(native);
    return {owner, owner->pointer};
  }
  for (const auto& child : type.derived) {
    auto view = find_instance(env, value, *child);
    if (view.owner) return {view.owner, child->to_base(view.pointer)};
  }
  return {};
}

[[noreturn]] ANYBIND_COLD inline void throw_unwrap_error(napi_env env, napi_value value,
                                                         std::string_view type_name,
                                                         std::string_view before,
                                                         std::string_view after) {
  throw type_error(std::string(before) + std::string(type_name) + std::string(after) + ", got " +
                   describe_value(env, value));
}

inline instance_view unwrap_tagged_info(napi_env env, napi_value value, const type_info& info,
                                        std::string_view before, std::string_view after) {
  auto view = find_instance(env, value, info);
  if (view.owner) return view;
  throw_unwrap_error(env, value, info.name, before, after);
}

inline instance_view unwrap_tagged(napi_env env, napi_value value, const void* class_id,
                                   std::string_view before, std::string_view after) {
  const auto* reg = type_registry::try_get(env);
  const auto* info = reg ? reg->find(class_id) : nullptr;
  if (!info) {
    throw std::runtime_error(
        "anybind: a C++ class used here is not bound with anybind::class_<T> in this environment");
  }
  return unwrap_tagged_info(env, value, *info, before, after);
}

inline instance_view unwrap_instance(napi_env env, napi_value self, const void* class_id) {
  return unwrap_tagged(env, self, class_id, "expected this to be ", "");
}

[[noreturn]] ANYBIND_COLD inline void throw_receiver_error(napi_env env, napi_value self,
                                                           std::string_view type_name,
                                                           std::string_view prefix) {
  throw type_error(std::string(prefix) + "expected this to be " + std::string(type_name) +
                   ", got " + describe_value(env, self));
}

inline instance_view unwrap_receiver(napi_env env, napi_value self, const type_info& info,
                                     const std::string& callee, std::string_view suffix) {
  try {
    auto view = find_instance(env, self, info);
    if (view.owner) return view;
  } catch (const type_error& e) {
    throw type_error(callee + std::string(suffix) + e.what());
  }
  throw_receiver_error(env, self, info.name, callee + std::string(suffix));
}

inline void attach_instance(napi_env env, napi_value self, const type_info& type,
                            std::unique_ptr<wrapped_instance>& instance) {
  auto& reg = type_registry::get(env);
  check(env, napi_type_tag_object(env, self, &type.tag));
  // The container remains extensible even when JS freezes the wrapper.
  napi_value parents;
  check(env, napi_create_object(env, &parents));
  napi_property_descriptor desc{nullptr, reg.parent_key(env), nullptr, nullptr, nullptr,
                                parents, napi_default,        nullptr};
  check(env, napi_define_properties(env, self, 1, &desc));
  reg.instances.add(type, *instance);
  auto status = napi_wrap(
      env, self, instance.get(),
      [](napi_env e, void* data, void*) {
        std::unique_ptr<wrapped_instance> view(static_cast<wrapped_instance*>(data));
        if (view->cache) view->cache->remove(*view);
        if (e) napi_delete_reference(e, view->weak);
      },
      nullptr, &instance->weak);
  if (status != napi_ok) {
    reg.instances.remove(*instance);
    check(env, status);
  }
  instance.release();
}

inline void retain_parent(napi_env env, napi_value child, napi_value parent) {
  bool same;
  check(env, napi_strict_equals(env, child, parent, &same));
  if (same) return;
  void* native;
  void* parent_native;
  check(env, napi_unwrap(env, child, &native));
  check(env, napi_unwrap(env, parent, &parent_native));
  auto& parents = static_cast<wrapped_instance*>(native)->parents;
  auto* owner = static_cast<wrapped_instance*>(parent_native);
  for (const auto* p : parents) {
    if (p == owner) return;
  }
  napi_value bag, key;
  check(env, napi_get_property(env, child, type_registry::get(env).parent_key(env), &bag));
  check(env, napi_create_symbol(env, nullptr, &key));
  napi_property_descriptor desc{nullptr, key,    nullptr,      nullptr,
                                nullptr, parent, napi_default, nullptr};
  parents.push_back(owner);
  auto status = napi_define_properties(env, bag, 1, &desc);
  if (status != napi_ok) {
    parents.pop_back();
    check(env, status);
  }
}

template <typename T>
const type_info& bound_info(napi_env env) {
  const auto& registry = type_registry::get(env);
  const auto* info = registry.find<std::remove_const_t<T>>();
  if (!info)
    throw std::runtime_error(
        "anybind: cannot return an instance of a C++ class that is not bound with "
        "anybind::class_<T> in this environment");
  return *info;
}

/* Only the constructor receiving this private token can adopt the native object. */
inline napi_value wrap_instance(napi_env env, const type_info& info,
                                std::unique_ptr<wrapped_instance> instance,
                                napi_value parent = nullptr) {
  auto& reg = type_registry::get(env);
  if (auto existing = reg.instances.reuse(env, info, *instance)) {
    if (parent) retain_parent(env, existing, parent);
    return existing;
  }
  napi_value ctor, token, result;
  check(env, napi_get_reference_value(env, info.export_ref, &ctor));
  check(env, napi_create_object(env, &token));
  type_registry::pending_instance pending{token, info, instance};
  auto* previous = std::exchange(reg.pending, &pending);
  const auto status = napi_new_instance(env, ctor, 1, &token, &result);
  reg.pending = previous;
  check(env, status);
  if (instance) throw std::runtime_error("anybind: constructor did not adopt the native instance");
  if (parent) retain_parent(env, result, parent);
  return result;
}

inline napi_value js_null(napi_env env) {
  napi_value result;
  check(env, napi_get_null(env, &result));
  return result;
}

template <typename T, typename D>
napi_value wrap_new_instance(napi_env env, std::unique_ptr<T, D> instance) {
  if (!instance) return js_null(env);
  const auto& info = bound_info<T>(env);
  return wrap_instance(env, info, own_instance(std::move(instance), info.shared_holder));
}

/* anybind allocated this object itself, so no existing wrapper can refer to it. */
template <typename T>
napi_value wrap_fresh_instance(napi_env env, std::unique_ptr<T> instance) {
  const auto& info = bound_info<T>(env);
  auto view = own_instance(std::move(instance), info.shared_holder);
  type_registry::get(env).instances.evict_borrowed(info, view->pointer);
  return wrap_instance(env, info, std::move(view));
}

template <typename T>
struct class_caster {
  static_assert(std::is_class_v<T>, "anybind: no type_caster is defined for this type");

  static constexpr bool bound_class = true;
  using ts = anybind::detail::ts::bound<T>;
  static constexpr uint32_t js_kinds = js_kind::object;

  static instance_ref<T> from_js(napi_env env, napi_value value) {
    const auto view = unwrap_tagged(env, value, type_id<T>(), "expected ", "");
    return {view.template get<const T>(), {}, view.owner->read_only};
  }

  /* A returned value is moved into a new JS instance. */
  static napi_value to_js(napi_env env, T&& value) {
    if constexpr (std::is_move_constructible_v<T>) {
      return wrap_fresh_instance(env, std::make_unique<T>(std::move(value)));
    } else {
      return to_js(env, std::as_const(value));
    }
  }

  /* A returned reference (or any other lvalue) is copied into a new JS instance. */
  static napi_value to_js(napi_env env, const T& value) {
    static_assert(std::is_copy_constructible_v<T>,
                  "anybind: returning a reference to a bound class copies it, which needs a copy "
                  "constructor; use an explicit borrowing policy for a stable lvalue");
    return wrap_fresh_instance(env, std::make_unique<T>(value));
  }
};

/* `T*` parameters accept an instance or `null` (converted to `nullptr`). */
template <typename T>
struct type_caster<
    T*, std::enable_if_t<std::is_class_v<T> && is_bound_class_v<std::remove_const_t<T>>>> {
  using U = std::remove_const_t<T>;
  using ts = anybind::detail::ts::union_<anybind::detail::ts::bound<U>, anybind::detail::ts::null>;
  static constexpr uint32_t js_kinds = js_kind::object | js_kind::null;

  static T* from_js(napi_env env, napi_value value) {
    napi_valuetype kind;
    check(env, napi_typeof(env, value, &kind));
    if (kind == napi_null) return nullptr;
    return unwrap_tagged(env, value, type_id<U>(), "expected ", " or null").template get<T>();
  }

  // Outside a bound return (e.g. a callback argument), a pointer is a borrowed view.
  static napi_value to_js(napi_env env, T* value) {
    if (!value) return js_null(env);
    return wrap_instance(env, bound_info<U>(env), std::make_unique<wrapped_instance>(value));
  }
};

template <typename T>
struct type_caster<std::shared_ptr<T>, std::enable_if_t<is_bound_class_v<std::remove_const_t<T>>>> {
  using U = std::remove_const_t<T>;
  using ts = typename type_caster<T*>::ts;
  static constexpr uint32_t js_kinds = js_kind::object | js_kind::null;

  static std::shared_ptr<T> from_js(napi_env env, napi_value value) {
    napi_valuetype kind;
    check(env, napi_typeof(env, value, &kind));
    if (kind == napi_null) return {};
    const auto view = unwrap_tagged(env, value, type_id<U>(), "expected ", " or null");
    auto owner = view.owner->holder ? view.owner->holder->shared_owner() : nullptr;
    if (!owner) {
      throw type_error("expected " + type_registry::get(env).find<U>()->name +
                       " owned by std::shared_ptr, got one that is borrowed or uniquely owned");
    }
    return std::shared_ptr<T>(owner, view.template get<T>());
  }

  static napi_value to_js(napi_env env, std::shared_ptr<T> value) {
    if (!value) return js_null(env);
    return wrap_instance(env, bound_info<U>(env), hold_instance(std::move(value)));
  }
};

template <typename T, typename D>
struct type_caster<std::unique_ptr<T, D>,
                   std::enable_if_t<is_bound_class_v<std::remove_const_t<T>>>> {
  using ts = typename type_caster<T*>::ts;
  static napi_value to_js(napi_env env, std::unique_ptr<T, D>&& value) {
    return wrap_new_instance(env, std::move(value));
  }
  static std::unique_ptr<T, D> from_js(napi_env, napi_value) {
    static_assert(
        sizeof(T) == 0,
        "anybind: a unique_ptr cannot be taken from a JS wrapper; use T& or shared_ptr<T>");
  }
};

struct call_receiver {
  napi_value self = nullptr;
  instance_view native{};
};

/*
 * When the bound function always throws and is inlined (Release builds), the
 * code after the call is unreachable. MSVC reports that as C4702, which `/WX`
 * would turn into an error in user code, so it is silenced for the invokers below.
 */
#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(push)
#pragma warning(disable : 4702)
#endif
template <typename Policy, typename R>
napi_value convert_return(napi_env env, napi_value parent, R&& value) {
  using P = return_value_policy;
  using V = intrinsic_t<R>;
  constexpr bool pointer = std::is_pointer_v<V>;
  using Target = std::conditional_t<pointer, std::remove_pointer_t<V>, std::remove_reference_t<R>>;
  using T = std::remove_cv_t<Target>;
  constexpr bool bound = std::conjunction_v<std::is_class<T>, is_bound_class<T>>;
  if constexpr (!bound || (!pointer && std::is_same_v<Policy, P::automatic_t>)) {
    static_assert(std::is_same_v<Policy, P::automatic_t>,
                  "anybind: return policies apply to bound class pointers and references");
    return type_caster<V>::to_js(env, std::forward<R>(value));
  } else {
    Target* ptr;
    if constexpr (pointer) {
      ptr = value;
      if (!ptr) return js_null(env);
    } else {
      ptr = std::addressof(value);
    }
    if constexpr (std::is_same_v<Policy, P::automatic_t> ||
                  std::is_same_v<Policy, P::take_ownership_t>) {
      static_assert(pointer, "anybind: take_ownership requires a pointer return");
      std::unique_ptr<Target> transfer(ptr);
      const auto& info = bound_info<T>(env);
      if (auto holder = type_registry::get(env).instances.owner(info, ptr)) {
        transfer.release();
        auto view = std::make_unique<wrapped_instance>(ptr);
        view->holder = std::move(holder);
        return wrap_instance(env, info, std::move(view));
      }
      return wrap_instance(env, info, own_instance(std::move(transfer), info.shared_holder));
    } else if constexpr (std::is_same_v<Policy, P::copy_t>) {
      static_assert(std::is_copy_constructible_v<T>,
                    "anybind: return_value_policy::copy requires a copy-constructible type");
      return wrap_fresh_instance(env, std::make_unique<T>(*ptr));
    } else if constexpr (std::is_same_v<Policy, P::move_t>) {
      static_assert(!std::is_const_v<Target>,
                    "anybind: return_value_policy::move cannot move from a const object");
      static_assert(std::is_move_constructible_v<T>,
                    "anybind: return_value_policy::move requires a move-constructible type");
      return wrap_fresh_instance(env, std::make_unique<T>(std::move(*ptr)));
    } else {
      static_assert(std::is_same_v<Policy, P::reference_t> ||
                    std::is_same_v<Policy, P::reference_internal_t>);
      static_assert(pointer || std::is_lvalue_reference_v<R>,
                    "anybind: a borrowed return must be a pointer or lvalue reference");
      return wrap_instance(env, bound_info<T>(env), std::make_unique<wrapped_instance>(ptr),
                           std::is_same_v<Policy, P::reference_internal_t> ? parent : nullptr);
    }
  }
}

template <typename Policy, typename F, typename... A>
napi_value invoke_to_js(napi_env env, napi_value parent, F& fn, A&&... args) {
  using return_type = std::invoke_result_t<F&, A...>;
  if constexpr (std::is_void_v<return_type>) {
    static_assert(std::is_same_v<Policy, return_value_policy::automatic_t>,
                  "anybind: a void function cannot have a return policy");
    std::invoke(fn, std::forward<A>(args)...);
    napi_value undefined;
    check(env, napi_get_undefined(env, &undefined));
    return undefined;
  } else {
    return convert_return<Policy>(env, parent, std::invoke(fn, std::forward<A>(args)...));
  }
}

inline bool called_with_new(napi_env env, napi_callback_info info) {
  napi_value target = nullptr;
  check(env, napi_get_new_target(env, info, &target));
  // Some runtimes return a handle to JS undefined for an ordinary call.
  napi_valuetype type = napi_undefined;
  if (target) check(env, napi_typeof(env, target, &type));
  return type != napi_undefined;
}

inline void* callback_data(napi_env env, napi_callback_info info) {
  size_t argc = 0;
  void* data = nullptr;
  check(env, napi_get_cb_info(env, info, &argc, nullptr, nullptr, &data));
  return data;
}

/* Node-API passes the same callback data to both halves of an accessor. */
template <typename Owner, typename Getter, typename Setter, typename Policy>
struct property_accessors {
  Getter getter;
  Setter setter;
  /* `Class.property`, prefixed to receiver and setter conversion errors. */
  std::string name;
  const type_info* receiver_info = nullptr;

  template <bool Write>
  static napi_value invoke(napi_env env, napi_callback_info info) {
    return guard(env, [&] {
      napi_value self = nullptr;
      napi_value value = nullptr;
      size_t argc = Write ? 1 : 0;
      void* data = nullptr;
      check(env, napi_get_cb_info(env, info, &argc, &value, &self, &data));
      auto& property = *static_cast<property_accessors*>(data);
      if constexpr (std::is_void_v<Owner>) {
        if (called_with_new(env, info)) throw type_error(property.name + " is not a constructor");
        return property.template call<Write>(env, nullptr, argc, value);
      } else {
        using This = std::conditional_t<!Write && bound_traits<Getter, Owner>::const_receiver,
                                        const Owner, Owner>;
        This* instance = nullptr;
        if (property.receiver_info) {
          instance = unwrap_receiver(env, self, *property.receiver_info, property.name, ": ")
                         .template get<This>();
        } else {
          try {
            instance = unwrap_instance(env, self, type_id<Owner>()).template get<This>();
          } catch (const type_error& e) {
            throw type_error(property.name + ": " + e.what());
          }
        }
        return property.template call<Write>(env, self, argc, value, *instance);
      }
    });
  }

 private:
  template <bool Write, typename... Receiver>
  napi_value call(napi_env env, napi_value parent, size_t argc, napi_value value,
                  Receiver&... receiver) {
    if constexpr (Write) {
      if (!argc) throw type_error(name + ": expected a value to set, got no arguments");
      using setter_traits = bound_traits<Setter, Owner>;
      using A = typename setter_traits::template arg_type<0>;
      storage_t<A> stored = [&] {
        try {
          auto converted = type_caster<intrinsic_t<A>>::from_js(env, value);
          if constexpr (mutable_class_reference_v<A>) (void)converted.mutable_value();
          return converted;
        } catch (const type_error& e) {
          throw type_error(name + ": " + e.what());
        }
      }();
      (void)std::invoke(setter, receiver_arg<setter_traits>(receiver)..., forward_arg<A>(stored));
      napi_value undefined;
      check(env, napi_get_undefined(env, &undefined));
      return undefined;
    } else {
      return invoke_to_js<Policy>(env, parent, getter,
                                  receiver_arg<bound_traits<Getter, Owner>>(receiver)...);
    }
  }
};

template <typename F, typename Owner = void, typename Policy = return_value_policy::automatic_t>
struct function_call {
  using traits = bound_traits<F, Owner>;
  using args = typename traits::args;
  F fn;

  template <typename... A>
  napi_value operator()(napi_env env, call_receiver receiver, A&&... values) {
    if constexpr (std::is_void_v<Owner>) {
      return invoke_to_js<Policy>(env, nullptr, fn, std::forward<A>(values)...);
    } else {
      using This = std::conditional_t<traits::const_receiver, const Owner, Owner>;
      return invoke_to_js<Policy>(env, receiver.self, fn,
                                  receiver_arg<traits>(*receiver.native.template get<This>()),
                                  std::forward<A>(values)...);
    }
  }
};

template <typename T, typename... A>
struct constructor_call {
  using args = type_list<A...>;
  static_assert(std::is_constructible_v<T, A...>,
                "anybind::init: T must be constructible with the specified argument types");

  template <typename... Values>
  napi_value operator()(napi_env env, call_receiver receiver, Values&&... values) const {
    napi_value self = receiver.self;
    auto* registry = type_registry::try_get(env);
    const auto* info = registry ? registry->find<T>() : nullptr;
    if (!info) throw std::runtime_error("anybind: class is not registered in this environment");
    auto instance =
        own_instance(std::make_unique<T>(std::forward<Values>(values)...), info->shared_holder);
    type_registry::get(env).instances.evict_borrowed(*info, instance->pointer);
    attach_instance(env, self, *info, instance);
    return self;
  }
};
#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(pop)
#endif

[[noreturn]] ANYBIND_COLD inline void throw_call_type_error(const std::string* callee,
                                                            std::string_view message) {
  if (callee) throw type_error(*callee + "(): " + std::string(message));
  throw type_error(std::string(message));
}

[[noreturn]] ANYBIND_COLD inline void throw_min_args_error(const std::string* callee,
                                                           size_t min_args, size_t argc) {
  std::string message;
  if (callee) message = *callee + "(): ";
  message += "expected at least " + std::to_string(min_args) +
             (min_args == 1 ? " argument, got " : " arguments, got ") + std::to_string(argc);
  throw type_error(std::move(message));
}

/* One bound C++ callable, as one overload of a JS function. */
struct overload_base {
  /*
   * Converts the arguments and, if every one converts, calls the function and
   * stores its JS result. When `mismatch` is non-null (multi-overload dispatch),
   * a conversion TypeError is reported through `mismatch` and returns false;
   * otherwise it throws directly (prefixing `*callee + "(): "` if non-null).
   * Errors from the function body itself, including TypeErrors, always propagate.
   */
  using exec_fn_t = bool (*)(overload_base*, napi_env, call_receiver, napi_value*, size_t,
                             const std::string*, napi_value*, std::string*);

  size_t min_args = 0;
  size_t arity = 0;
#if !ANYBIND_NO_RUNTIME_DTS
  /* TypeScript parameter list and return type, e.g. `(x: number): number`, for error messages. */
  std::string signature;
  /* JSDoc comment body for this signature: its summary and `@param` tags. */
  std::string jsdoc;
#endif
  bool requires_mutable_receiver = false;
  exec_fn_t exec = nullptr;
  /* JS value kinds each parameter accepts; `undefined` too if it has a default. */
  std::vector<uint32_t> param_kinds;

  /* Whether every given argument has a kind its parameter accepts. */
  bool kinds_match(const uint32_t* arg_kinds, size_t argc) const {
    const size_t n = argc < param_kinds.size() ? argc : param_kinds.size();
    for (size_t i = 0; i < n; ++i) {
      if ((param_kinds[i] & arg_kinds[i]) == 0) return false;
    }
    return true;
  }

  overload_base() = default;
  overload_base(const overload_base&) = delete;
  overload_base& operator=(const overload_base&) = delete;
  virtual ~overload_base() = default;
};

template <typename Call, typename Args = typename Call::args>
struct overload_record;

template <typename Call, typename... A>
struct overload_record<Call, type_list<A...>> final : overload_base {
  using slots_t = std::tuple<arg_slot<storage_t<A>>...>;
  using values_t = std::tuple<storage_t<A>...>;
  using indices = std::index_sequence_for<A...>;

  Call call;
  slots_t slots;

  template <typename F>
  overload_record(F&& fn, slots_t arg_slots, size_t min)
      : call{std::forward<F>(fn)}, slots(std::move(arg_slots)) {
    min_args = min;
    arity = sizeof...(A);
    exec = &execute;
    param_kinds = kinds_of(indices{});
  }

  template <size_t... I>
  std::vector<uint32_t> kinds_of(std::index_sequence<I...>) const {
    return {(caster_kinds<A>::value |
             (std::get<I>(slots).default_value.has_value() ? js_kind::undefined : 0u))...};
  }

  template <size_t... I>
  napi_value invoke_converted(napi_env env, call_receiver receiver,
                              [[maybe_unused]] values_t& values, std::index_sequence<I...>) {
    return call(env, receiver, forward_arg<A>(std::get<I>(values))...);
  }

  static bool execute(overload_base* base, napi_env env, call_receiver receiver, napi_value* argv,
                      size_t argc, const std::string* callee, napi_value* result,
                      std::string* mismatch) {
    auto* self = static_cast<overload_record*>(base);
    if (self->requires_mutable_receiver && receiver.native.owner->read_only) {
      if (mismatch) {
        *mismatch = read_only_message;
        return false;
      }
      throw_call_type_error(callee, read_only_message);
    }
    if constexpr (sizeof...(A) == 0) {
      (void)argv;
      (void)argc;
      (void)callee;
      (void)mismatch;
      *result = self->call(env, receiver);
      return true;
    } else {
      if (argc < self->min_args) {
        if (mismatch) {
          *mismatch = "expected at least " + std::to_string(self->min_args) +
                      (self->min_args == 1 ? " argument, got " : " arguments, got ") +
                      std::to_string(argc);
          return false;
        }
        throw_min_args_error(callee, self->min_args, argc);
      }
      // Extra arguments are ignored, as in JavaScript functions: TypeScript allows
      // passing this function as a callback that receives more arguments (e.g.
      // `array.map(fn)` also passes the index and the array).
      if (argc > sizeof...(A)) argc = sizeof...(A);
      std::optional<values_t> values;
      try {
        values.emplace(
            load_args(env, argv, argc, self->slots, type_list<A...>{}, indices{}, callee));
      } catch (const type_error& e) {
        if (mismatch) {
          *mismatch = e.what();
          return false;
        }
        throw;
      }
      *result = self->invoke_converted(env, receiver, *values, indices{});
      return true;
    }
  }

  /* JS entry point when this callable is the only one behind a JS function. */
  static napi_value invoke(napi_env env, napi_callback_info info) {
    return guard(env, [&]() -> napi_value {
      constexpr size_t n = sizeof...(A);
      size_t argc = n;
      napi_value argv[n > 0 ? n : 1];
      void* data = nullptr;
      check(env, napi_get_cb_info(env, info, &argc, argv, nullptr, &data));
      auto* record = static_cast<overload_record*>(data);
      napi_value result = nullptr;
      execute(record, env, {}, argv, argc, nullptr, &result, nullptr);
      return result;
    });
  }

  static void finalize(napi_env, void* data, void*) { delete static_cast<overload_record*>(data); }
};

/*
 * Every callable bound under one export name, behind a single JS function.
 *
 * Dispatch tries overloads that take every argument first, in declaration
 * order. If none matches, it tries overloads that would ignore extra
 * arguments, the one ignoring the fewest first, then in declaration order.
 * An overload matches when all its arguments convert. Overloads whose
 * parameter kinds (number, string, object, ...) fit the arguments are tried
 * before the others, so conversion, and the getters it may run on argument
 * objects, normally happens once. Getters can still run more than once when
 * several overloads take an object at the same position (two struct types, or
 * a struct and a `std::map`). With a single overload, errors are reported
 * exactly as for it alone.
 */
struct overload_set {
  /* How errors name the callee: `fn`, `Class.method` or `new Class`. */
  std::string name;
  const type_info* receiver_info = nullptr;  // Set only for instance methods.
  overload_base* single_overload = nullptr;
  overload_base::exec_fn_t single_fn = nullptr;
  std::vector<std::unique_ptr<overload_base>> overloads;
  size_t max_arity = 0;

  void add(std::unique_ptr<overload_base> overload) {
    overloads.push_back(std::move(overload));
    max_arity = max_val(max_arity, overloads.back()->arity);
    if (overloads.size() == 1) {
      single_overload = overloads[0].get();
      single_fn = single_overload->exec;
    } else {
      single_overload = nullptr;
      single_fn = nullptr;
    }
  }

  static napi_value invoke(napi_env env, napi_callback_info info) {
    return guard(env, [&] { return invoke_overloads(env, info); });
  }

  static napi_value invoke_static(napi_env env, napi_callback_info info) {
    return guard(env, [&] {
      if (called_with_new(env, info)) {
        auto* set = static_cast<overload_set*>(callback_data(env, info));
        throw type_error(set->name + " is not a constructor");
      }
      return invoke_overloads(env, info);
    });
  }

  static napi_value construct(napi_env env, napi_callback_info info) {
    return guard(env, [&] {
      if (!called_with_new(env, info)) {
        auto* set = static_cast<overload_set*>(callback_data(env, info));
        // `name` is `new Class`; match the engine's wording for class constructors.
        throw type_error("Class constructor " + set->name.substr(4) +
                         " cannot be invoked without 'new'");
      }
      auto* reg = type_registry::try_get(env);
      if (reg && reg->pending) {
        napi_value arg, self;
        size_t argc = 1;
        check(env, napi_get_cb_info(env, info, &argc, &arg, &self, nullptr));
        bool adopting = false;
        if (argc == 1) check(env, napi_strict_equals(env, arg, reg->pending->token, &adopting));
        if (adopting) {
          attach_instance(env, self, reg->pending->type, reg->pending->instance);
          return self;
        }
      }
      auto* set = static_cast<overload_set*>(callback_data(env, info));
      if (set->overloads.empty()) {
        throw type_error(set->name.substr(4) + ": Illegal constructor");
      }
      return invoke_overloads(env, info);
    });
  }

  static void finalize(napi_env, void* data, void*) { delete static_cast<overload_set*>(data); }

 private:
  static napi_value invoke_overloads(napi_env env, napi_callback_info info) {
    constexpr size_t inline_capacity = 8;
    napi_value inline_argv[inline_capacity];
    size_t argc = inline_capacity;
    void* data = nullptr;
    napi_value self = nullptr;
    check(env, napi_get_cb_info(env, info, &argc, inline_argv, &self, &data));
    auto* set = static_cast<overload_set*>(data);
    if (set->max_arity > inline_capacity) {
      return invoke_overloads_large(env, info, set, self, argc);
    }
    call_receiver receiver{self, {}};
    if (set->receiver_info) {
      receiver.native = unwrap_receiver(env, self, *set->receiver_info, set->name, "(): ");
    }
    if (set->single_fn) {
      napi_value result = nullptr;
      set->single_fn(set->single_overload, env, receiver, inline_argv, argc, &set->name, &result,
                     nullptr);
      return result;
    }
    return set->dispatch_multi(env, receiver, inline_argv, argc);
  }

  ANYBIND_COLD static napi_value invoke_overloads_large(napi_env env, napi_callback_info info,
                                                        overload_set* set, napi_value self,
                                                        size_t argc) {
    std::vector<napi_value> heap_argv(set->max_arity);
    size_t capacity = set->max_arity;
    check(env, napi_get_cb_info(env, info, &capacity, heap_argv.data(), nullptr, nullptr));
    call_receiver receiver{self, {}};
    if (set->receiver_info) {
      receiver.native = unwrap_receiver(env, self, *set->receiver_info, set->name, "(): ");
    }
    if (set->single_fn) {
      napi_value result = nullptr;
      set->single_fn(set->single_overload, env, receiver, heap_argv.data(), argc, &set->name,
                     &result, nullptr);
      return result;
    }
    return set->dispatch_multi(env, receiver, heap_argv.data(), argc);
  }

  ANYBIND_COLD napi_value dispatch_multi(napi_env env, call_receiver receiver, napi_value* argv,
                                         size_t argc) {
    napi_value result = nullptr;
    std::vector<size_t> order;
    order.reserve(overloads.size());
    for (size_t i = 0; i < overloads.size(); ++i) {
      if (argc <= overloads[i]->arity) order.push_back(i);
    }
    const size_t taking_all = order.size();
    for (size_t i = 0; i < overloads.size(); ++i) {
      if (argc > overloads[i]->arity) order.push_back(i);
    }
    // Stable insertion sort by descending arity for extra-argument overloads.
    for (size_t i = taking_all + 1; i < order.size(); ++i) {
      const size_t key = order[i];
      const size_t key_arity = overloads[key]->arity;
      size_t j = i;
      while (j > taking_all && overloads[order[j - 1]]->arity < key_arity) {
        order[j] = order[j - 1];
        --j;
      }
      order[j] = key;
    }

    // Overloads whose parameter kinds fit the arguments go first. Checking kinds
    // runs no user code, so a later argument of the wrong kind no longer makes an
    // object argument convert (and its getters run) once per overload. The rest
    // are only tried if none of those matches, so kinds never change which
    // calls succeed.
    const size_t checked = argc < max_arity ? argc : max_arity;
    std::vector<uint32_t> arg_kinds(checked);
    for (size_t i = 0; i < checked; ++i) arg_kinds[i] = js_kind_of(env, argv[i]);
    std::vector<size_t> partitioned;
    partitioned.reserve(order.size());
    for (size_t i : order) {
      if (overloads[i]->kinds_match(arg_kinds.data(), checked)) partitioned.push_back(i);
    }
    for (size_t i : order) {
      if (!overloads[i]->kinds_match(arg_kinds.data(), checked)) partitioned.push_back(i);
    }
    order.swap(partitioned);

    std::vector<std::string> mismatches(overloads.size());
    for (size_t i : order) {
      if (overloads[i]->exec(overloads[i].get(), env, receiver, argv, argc, nullptr, &result,
                             &mismatches[i])) {
        return result;
      }
    }
    std::string message = name + "(): no overload matches the arguments:";
#if ANYBIND_NO_RUNTIME_DTS
    for (size_t i = 0; i < overloads.size(); ++i) {
      message += "\n  overload " + std::to_string(i + 1) + ": " + mismatches[i];
    }
#else
    const type_registry* registry = type_registry::try_get(env);
    for (size_t i = 0; i < overloads.size(); ++i) {
      message +=
          "\n  " + name +
          resolve_bound_placeholders(overloads[i]->signature, registry, signature_use::diagnostic) +
          "\n    " + mismatches[i];
    }
#endif
    throw type_error(message);
  }
};

/*
 * Creates a JS function backed by `record`. The function's finalizer owns the
 * record from then on; if creation fails, the record is freed here.
 */
template <typename Record>
napi_value create_js_function(napi_env env, const char* name, std::unique_ptr<Record> record,
                              napi_callback invoke = &Record::invoke) {
  napi_value fn = nullptr;
  napi_status status = napi_create_function(env, name, NAPI_AUTO_LENGTH, invoke, record.get(), &fn);
  if (status == napi_ok) {
    status = napi_add_finalizer(env, fn, record.get(), &Record::finalize, nullptr, nullptr);
  }
  check(env, status);
  record.release();
  return fn;
}

/*
 * Turns a C++-side parameter name into a valid TypeScript parameter name.
 * Only the generated declarations are affected; JS calls are positional.
 */
inline std::string ts_param_name(std::string_view name, size_t index) {
  if (name.empty()) return "arg" + std::to_string(index);
  std::string out;
  out.reserve(name.size() + 1);
  for (char c : name) {
    const auto u = static_cast<unsigned char>(c);
    // Bytes >= 0x80 are kept so UTF-8 identifiers survive unchanged.
    const bool ok = u >= 0x80 || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9') || c == '_' || c == '$';
    out += ok ? c : '_';
  }
  if (out[0] >= '0' && out[0] <= '9') out.insert(out.begin(), '_');
  if (ts_is_reserved_word(out)) out += '_';
  return out;
}

/* Also appends a JSDoc `@param` tag to `param_docs` for every documented parameter. */
template <typename... A, typename SlotsTuple, size_t... I>
std::string ts_parameters(type_list<A...>, [[maybe_unused]] const SlotsTuple& slots,
                          [[maybe_unused]] size_t min_args, std::index_sequence<I...>,
                          [[maybe_unused]] std::string& param_docs, const ts_context& ctx = {}) {
  std::string s("(");
  // TypeScript rejects duplicate parameter names, which can come from repeated
  // `arg` names or from different names that sanitize to the same identifier.
  [[maybe_unused]] std::vector<std::string> used;
  [[maybe_unused]] auto append_param = [&](size_t i, const auto& slot, auto tag) {
    using ParamT = typename decltype(tag)::type;
    if (i > 0) s += ", ";
    const std::string base = ts_param_name(slot.name, i);
    std::string param = base;
    auto is_used = [&](const std::string& candidate) {
      for (const auto& u : used) {
        if (u == candidate) return true;
      }
      return false;
    };
    for (size_t n = 2; is_used(param); ++n) {
      param = base + "_" + std::to_string(n);
    }
    s += param;
    if (!slot.description.empty()) {
      if (!param_docs.empty()) param_docs += '\n';
      param_docs += "@param " + param + " ";
      jsdoc_append(param_docs, slot.description);
    }
    used.push_back(std::move(param));
    if (i >= min_args) {
      // Trailing optional parameter.
      s += "?: ";
      ts_write_wrapped<ts_of<ParamT>, ts_dir::in, 0>(s, ctx);
    } else if (slot.default_value.has_value()) {
      // Non-trailing default: TS forbids `?` before a required parameter.
      s += ": ";
      if constexpr (ts_accepts_undefined_v<ts_of<ParamT>>) {
        ts_write_wrapped<ts_of<ParamT>, ts_dir::in, 0>(s, ctx);
      } else {
        ts_write_wrapped<anybind::detail::ts::union_<ts_of<ParamT>, anybind::detail::ts::undefined>,
                         ts_dir::in, 0>(s, ctx);
      }
    } else {
      s += ": ";
      ts_write_wrapped<ts_of<ParamT>, ts_dir::in, 0>(s, ctx);
    }
  };
  (append_param(I, std::get<I>(slots), type_tag<A>{}), ...);
  s += ')';
  return s;
}

/* Build the argument conversion and declaration from the same parameter slots. */
template <typename Call, typename F, typename... A, typename... Extra>
std::unique_ptr<overload_base> make_overload(type_list<A...> args, F&& fn,
                                             [[maybe_unused]] const ts_context& ctx,
                                             Extra&&... extra) {
  static_assert(!(std::is_same_v<std::decay_t<Extra>, doc> || ...),
                "anybind::doc must come directly after the bound callable or init<...>");
  static_assert((is_arg<std::decay_t<Extra>>::value && ...),
                "anybind: extra arguments must be anybind::arg");
  static_assert(sizeof...(Extra) == 0 || sizeof...(Extra) == sizeof...(A),
                "anybind: number of anybind::arg specs must match arity");
  auto slots = make_arg_slots(args, std::forward<Extra>(extra)...);
  using indices = std::index_sequence_for<A...>;
  const size_t min = compute_min_args(slots, indices{});
#if !ANYBIND_NO_RUNTIME_DTS
  std::string param_docs;
  auto signature = ts_parameters(args, slots, min, indices{}, param_docs, ctx);
#endif
  auto record = std::make_unique<overload_record<Call>>(std::forward<F>(fn), std::move(slots), min);
#if !ANYBIND_NO_RUNTIME_DTS
  record->signature = std::move(signature);
  record->jsdoc = std::move(param_docs);
#endif
  return record;
}

template <typename T>
napi_value to_js_value(napi_env env, T&& v) {
  using D = std::decay_t<T>;
  if constexpr (std::is_same_v<D, const char*> || std::is_same_v<D, char*>) {
    const char* s = v;
    napi_value out = nullptr;
    check(env, napi_create_string_utf8(env, s ? s : "", s ? NAPI_AUTO_LENGTH : 0, &out));
    return out;
  } else if constexpr (std::is_same_v<D, std::string_view>) {
    napi_value out = nullptr;
    check(env, napi_create_string_utf8(env, v.empty() ? "" : v.data(), v.size(), &out));
    return out;
  } else {
    return type_caster<intrinsic_t<T>>::to_js(env, std::forward<T>(v));
  }
}

}  // namespace detail

/**
 * Per-environment instance of `T`: default-constructed on first use in `env`
 * and destroyed when that environment shuts down (e.g. when a worker thread
 * exits). Each worker thread or context gets its own instance.
 *
 * Use this instead of `napi_set_instance_data`, which anybind reserves for its
 * own registry. Only call it on the JS thread that owns `env`.
 *
 *  struct Cache { std::map<std::string, int> hits; };
 *  ANYBIND_MODULE(m_, m) {
 *    m.def("hit", [env = m.env()](const std::string& k) {
 *      return ++anybind::env_data<Cache>(env).hits[k];
 *    });
 *  }
 */
template <typename T>
T& env_data(napi_env env) {
  static_assert(std::is_same_v<T, detail::intrinsic_t<T>>,
                "anybind::env_data<T>: T must be an unqualified object type");
  static_assert(std::is_default_constructible_v<T>,
                "anybind::env_data<T>: T must be default-constructible");
  return detail::type_registry::get(env).user_data<T>();
}

/* === Scoped JS handle types === */

/**
 * Non-owning handle to a JavaScript value valid within the current Node-API
 * callback scope. Use `ref<T>` to keep a value alive across calls.
 */
class value {
 public:
  value() noexcept = default;
  value(napi_env env, napi_value raw) noexcept : env_(env), raw_(raw) {}

  explicit operator bool() const noexcept { return env_ != nullptr && raw_ != nullptr; }
  napi_env env() const noexcept { return env_; }
  napi_value raw() const noexcept { return raw_; }

  napi_valuetype type() const {
    require_handle();
    napi_valuetype t;
    detail::check(env_, napi_typeof(env_, raw_, &t));
    return t;
  }

  bool is_undefined() const { return type() == napi_undefined; }
  bool is_null() const { return type() == napi_null; }
  bool is_null_or_undefined() const {
    napi_valuetype t = type();
    return t == napi_null || t == napi_undefined;
  }
  bool is_boolean() const { return type() == napi_boolean; }
  bool is_number() const { return type() == napi_number; }
  bool is_string() const { return type() == napi_string; }
  bool is_symbol() const { return type() == napi_symbol; }
  bool is_object() const { return type() == napi_object; }
  bool is_function() const { return type() == napi_function; }
  bool is_bigint() const { return type() == napi_bigint; }

  bool is_array() const {
    require_handle();
    bool result = false;
    detail::check(env_, napi_is_array(env_, raw_, &result));
    return result;
  }

  bool strict_equals(const value& other) const {
    require_handle();
    other.require_handle();
    if (env_ != other.env_) return false;
    bool eq = false;
    detail::check(env_, napi_strict_equals(env_, raw_, other.raw_, &eq));
    return eq;
  }

  /**
   * Converts this JS value to C++ type `T` using its `type_caster`. `T` must
   * own its data: a returned `std::string_view` would outlive its storage.
   */
  template <typename T>
  T as() const {
    static_assert(!detail::contains_view_v<T>,
                  "anybind::value::as<T>: T must not be or contain std::string_view, which "
                  "would dangle; use std::string instead.");
    require_handle();
    return detail::cast_from_js<T>(env_, raw_);
  }

  /** Converts a C++ value to a scoped JS `value` in `env`. */
  template <typename T>
  static value from(napi_env env, T&& v) {
    return value(env, detail::to_js_value(env, std::forward<T>(v)));
  }

  static value undefined(napi_env env) {
    napi_value u = nullptr;
    detail::check(env, napi_get_undefined(env, &u));
    return value(env, u);
  }

  static value null(napi_env env) {
    napi_value n = nullptr;
    detail::check(env, napi_get_null(env, &n));
    return value(env, n);
  }

 protected:
  void require_handle() const {
    if (env_ == nullptr || raw_ == nullptr) {
      throw std::runtime_error("anybind: attempted to use an empty JS handle");
    }
  }

  napi_env env_ = nullptr;
  napi_value raw_ = nullptr;
};

/** Scoped handle to a JavaScript object, with property access helpers. */
class object : public value {
 public:
  object() noexcept = default;
  object(napi_env env, napi_value raw) noexcept : value(env, raw) {}

  /** Creates a new empty plain JavaScript object `{}` in `env`. */
  static object create(napi_env env) {
    napi_value obj = nullptr;
    detail::check(env, napi_create_object(env, &obj));
    return object(env, obj);
  }

  bool has(std::string_view key) const {
    require_handle();
    bool result = false;
    detail::check(env_, napi_has_property(env_, raw_, make_key(env_, key), &result));
    return result;
  }

  bool has_own(std::string_view key) const {
    require_handle();
    bool result = false;
    detail::check(env_, napi_has_own_property(env_, raw_, make_key(env_, key), &result));
    return result;
  }

  value get(std::string_view key) const {
    require_handle();
    napi_value result = nullptr;
    detail::check(env_, napi_get_property(env_, raw_, make_key(env_, key), &result));
    return value(env_, result);
  }

  template <typename T>
  T get(std::string_view key) const {
    return get(key).as<T>();
  }

  template <typename T>
  void set(std::string_view key, T&& val) const {
    require_handle();
    napi_value js_val = detail::to_js_value(env_, std::forward<T>(val));
    detail::check(env_, napi_set_property(env_, raw_, make_key(env_, key), js_val));
  }

  bool del(std::string_view key) const {
    require_handle();
    bool deleted = false;
    detail::check(env_, napi_delete_property(env_, raw_, make_key(env_, key), &deleted));
    return deleted;
  }

  /** Returns own enumerable string keys, matching `Object.keys(obj)`. */
  std::vector<std::string> keys() const {
    require_handle();
    napi_value arr = nullptr;
    detail::check(env_,
                  napi_get_all_property_names(
                      env_, raw_, napi_key_own_only,
                      static_cast<napi_key_filter>(napi_key_enumerable | napi_key_skip_symbols),
                      napi_key_numbers_to_strings, &arr));
    uint32_t len = 0;
    detail::check(env_, napi_get_array_length(env_, arr, &len));
    std::vector<std::string> out;
    out.reserve(len);
    for (uint32_t i = 0; i < len; ++i) {
      napi_value elem = nullptr;
      detail::check(env_, napi_get_element(env_, arr, i, &elem));
      out.push_back(detail::type_caster<std::string>::from_js(env_, elem));
    }
    return out;
  }

 private:
  static napi_value make_key(napi_env env, std::string_view key) {
    napi_value js_key = nullptr;
    detail::check(env,
                  napi_create_string_utf8(env, key.empty() ? "" : key.data(), key.size(), &js_key));
    return js_key;
  }
};

/** Scoped handle to a JavaScript function callable from C++. */
class function : public value {
 public:
  function() noexcept = default;
  function(napi_env env, napi_value raw) noexcept : value(env, raw) {}

  /** Invokes this JS function with `recv` as `this` and converted C++ arguments. */
  template <typename... Args>
  value call_with_this(const value& recv, Args&&... args) const {
    require_handle();
    if (!recv || recv.env() != env_) {
      throw std::runtime_error("anybind: invalid receiver handle for function call");
    }
    napi_value result = nullptr;
    if constexpr (sizeof...(Args) == 0) {
      detail::check(env_, napi_call_function(env_, recv.raw(), raw_, 0, nullptr, &result));
    } else {
      // Braced initialization guarantees left-to-right argument conversion.
      napi_value argv[sizeof...(Args)]{detail::to_js_value(env_, std::forward<Args>(args))...};
      detail::check(env_,
                    napi_call_function(env_, recv.raw(), raw_, sizeof...(Args), argv, &result));
    }
    return value(env_, result);
  }

  /** Invokes this JS function with `undefined` as `this`. */
  template <typename... Args>
  value call(Args&&... args) const {
    require_handle();
    return call_with_this(value::undefined(env_), std::forward<Args>(args)...);
  }

  template <typename... Args>
  value operator()(Args&&... args) const {
    return call(std::forward<Args>(args)...);
  }
};

namespace detail {

/* One cleanup hook per environment, shared by every ref<T> specialization. */
class persistent_reference {
  struct pool {
    napi_env env = nullptr;
    std::vector<persistent_reference*> live;
#if ANYBIND_CHECK_THREADS
    // The environment's JS thread: pools are created there, by the first ref.
    std::thread::id owner = std::this_thread::get_id();
#endif

    /* `live` is unsynchronized, and Node-API calls need the JS thread. */
    void check_thread() const noexcept {
#if ANYBIND_CHECK_THREADS
      if (std::this_thread::get_id() != owner) {
        napi_fatal_error("anybind::ref", NAPI_AUTO_LENGTH,
                         "a ref was created, moved or destroyed outside the JS thread of its "
                         "environment",
                         NAPI_AUTO_LENGTH);
      }
#endif
    }

    static void cleanup(void* data) noexcept {
      auto& refs = *static_cast<pool*>(data);
      while (!refs.live.empty()) refs.live.back()->reset();
      refs.env = nullptr;
    }

    ~pool() noexcept {
      if (env != nullptr) {
        napi_remove_env_cleanup_hook(env, cleanup, this);
        cleanup(this);
      }
    }
  };

 public:
  persistent_reference() noexcept = default;

  void create(napi_env env, napi_value value, uint32_t count) {
    auto& refs = env_data<pool>(env);
    refs.check_thread();
    if (refs.env == nullptr) {
      check(env, napi_add_env_cleanup_hook(env, pool::cleanup, &refs));
      refs.env = env;
    }
    check(env, napi_create_reference(env, value, count, &raw_));
    try {
      refs.live.push_back(this);
    } catch (...) {
      napi_delete_reference(env, raw_);
      raw_ = nullptr;
      throw;
    }
    pool_ = &refs;
    index_ = refs.live.size() - 1;
  }

  persistent_reference(persistent_reference&& other) noexcept { *this = std::move(other); }

  persistent_reference& operator=(persistent_reference&& other) noexcept {
    if (this != &other) {
      reset();
      pool_ = std::exchange(other.pool_, nullptr);
      raw_ = std::exchange(other.raw_, nullptr);
      index_ = other.index_;
      if (pool_) {
        pool_->check_thread();
        pool_->live[index_] = this;
      }
    }
    return *this;
  }

  ~persistent_reference() noexcept { reset(); }

  napi_env env() const noexcept { return pool_ ? pool_->env : nullptr; }
  napi_ref raw() const noexcept { return raw_; }
  void check_thread() const noexcept {
    if (pool_) pool_->check_thread();
  }

  void reset() noexcept {
    if (!pool_) return;
    pool_->check_thread();
    auto& live = pool_->live;
    // Fill the vacated slot with the last owner so removal stays constant-time.
    live[index_] = live.back();
    live[index_]->index_ = index_;
    live.pop_back();
    napi_delete_reference(pool_->env, raw_);
    raw_ = nullptr;
    pool_ = nullptr;
  }

 private:
  pool* pool_ = nullptr;
  napi_ref raw_ = nullptr;
  size_t index_ = 0;
};

}  // namespace detail

/**
 * Persistent RAII handle (`napi_ref`) that keeps a JS handle (`value`,
 * `object`, or `function`) valid across callback scopes.
 *
 * Move-only to keep ownership of the underlying `napi_ref` unambiguous; call
 * `clone()` to create an independent reference. Under Node-API 8, persistent
 * references support objects and functions (or a `value` holding one).
 * When the owning environment shuts down, surviving refs become empty.
 *
 * Create, move and destroy a ref only on the JS thread of its environment, as
 * with any Node-API handle. This includes `std::function` callbacks converted
 * from JS, which hold a ref: do not copy them to or destroy them on another
 * thread. Builds without NDEBUG check this (see ANYBIND_CHECK_THREADS).
 */
template <typename T = value>
class ref {
  static_assert(std::is_base_of_v<value, T> && std::is_same_v<T, detail::intrinsic_t<T>>,
                "anybind::ref<T>: T must be unqualified anybind::value, object, or function");

 public:
  ref() noexcept = default;

  explicit ref(const T& handle, uint32_t initial_refcount = 1) {
    if (!handle) {
      throw std::invalid_argument("anybind::ref: cannot reference an empty JS handle");
    }
    state_.create(handle.env(), handle.raw(), initial_refcount);
  }

  /** Creates a strong persistent reference (`refcount = 1`) preventing GC. */
  static ref strong(const T& handle) { return ref(handle, 1); }

  /** Creates a weak reference (`refcount = 0`); `get()` returns `std::nullopt` once collected. */
  static ref weak(const T& handle) { return ref(handle, 0); }

  ref(const ref&) = delete;
  ref& operator=(const ref&) = delete;

  ref(ref&&) noexcept = default;
  ref& operator=(ref&&) noexcept = default;

  explicit operator bool() const noexcept { return raw() != nullptr; }
  napi_env env() const noexcept { return state_.env(); }
  napi_ref raw() const noexcept { return state_.raw(); }

  /** Releases the underlying `napi_ref`, leaving this handle empty. */
  void reset() noexcept { state_.reset(); }

  /**
   * Returns a scoped `T` handle if this reference is non-empty and still alive,
   * or `std::nullopt` if empty or garbage-collected (for weak references).
   */
  std::optional<T> get() const {
    if (!*this) return std::nullopt;
    state_.check_thread();
    napi_value val = nullptr;
    detail::check(env(), napi_get_reference_value(env(), raw(), &val));
    if (val == nullptr) return std::nullopt;
    return T(env(), val);
  }

  /** Increments the reference count and returns the new count. */
  uint32_t ref_count_inc() {
    require_ref();
    state_.check_thread();
    uint32_t count = 0;
    detail::check(env(), napi_reference_ref(env(), raw(), &count));
    return count;
  }

  /** Decrements the reference count and returns the new count. */
  uint32_t ref_count_dec() {
    require_ref();
    state_.check_thread();
    uint32_t count = 0;
    detail::check(env(), napi_reference_unref(env(), raw(), &count));
    return count;
  }

  /** Creates a new independent `ref<T>` pointing to the same JS value. */
  ref clone(uint32_t initial_refcount = 1) const {
    auto current = get();
    if (!current) {
      throw std::runtime_error("anybind::ref::clone: reference is empty or expired");
    }
    return ref(*current, initial_refcount);
  }

 private:
  void require_ref() const {
    if (!*this) {
      throw std::runtime_error("anybind::ref: attempted to use an empty reference");
    }
  }

  detail::persistent_reference state_;
};

namespace detail {

template <typename T>
struct unwrap_optional {
  using type = T;
};

template <typename T>
struct unwrap_optional<std::optional<T>> {
  using type = T;
};

}  // namespace detail

/* === Plain struct object conversion === */

/** Metadata binding one C++ struct member to a JS object property. */
template <const char* Name, typename Struct, typename Member>
struct struct_field {
  static constexpr const char* name = Name;
  using struct_type = Struct;
  using member_type = Member;
  using value_type = typename detail::unwrap_optional<detail::intrinsic_t<Member>>::type;
  static constexpr bool is_optional = detail::is_std_optional<detail::intrinsic_t<Member>>::value;

  Member Struct::* ptr;
};

/** Helper for declaring a `struct_field` inside a manual `struct_traits<T>` specialization. */
template <const char* Name, typename Struct, typename Member>
constexpr struct_field<Name, Struct, Member> make_field(Member Struct::* ptr) noexcept {
  return {ptr};
}

/**
 * Specialize this trait (or use `ANYBIND_STRUCT` / `ANYBIND_STRUCT_DEFAULTS`)
 * to convert a plain C++ struct to and from a plain JavaScript object.
 */
template <typename T, typename SFINAE = void>
struct struct_traits {
  static constexpr bool is_specialized = false;
};

namespace detail {

template <typename FieldsTuple, bool HasDefaults>
struct struct_ts;

template <typename... Fields, bool HasDefaults>
struct struct_ts<std::tuple<Fields...>, HasDefaults> {
  using in_obj = anybind::detail::ts::object<anybind::detail::ts::field<
      Fields::name, ts_of<typename Fields::value_type>, Fields::is_optional || HasDefaults>...>;
  using out_obj = anybind::detail::ts::object<anybind::detail::ts::field<
      Fields::name, ts_of<typename Fields::value_type>, Fields::is_optional>...>;
  using type = std::conditional_t<HasDefaults, anybind::detail::ts::io<in_obj, out_obj>, out_obj>;
};

template <typename T>
struct type_caster<T, std::enable_if_t<anybind::struct_traits<T>::is_specialized>> {
  using traits_t = anybind::struct_traits<T>;
  using fields_t = decltype(traits_t::fields());
  using ts = typename struct_ts<fields_t, traits_t::has_defaults>::type;

  template <typename Field>
  static void validate_field(napi_env env, const T& value, const Field& field) {
    try {
      const auto& member = value.*(field.ptr);
      validate_native_default<intrinsic_t<decltype(member)>>(env, member);
    } catch (const std::runtime_error& e) {
      throw std::runtime_error(std::string("property '") + Field::name + "': " + e.what());
    }
  }

  static void validate_default(napi_env env, const T& value) {
    std::apply([&](const auto&... fields) { (validate_field(env, value, fields), ...); },
               traits_t::fields());
  }

  template <typename Field>
  static void read_field(napi_env env, napi_value obj, T& out, const Field& f) {
    using ValT = typename Field::value_type;
    ANYBIND_DETAIL_NO_NESTED_VIEW(ValT);
    const char* raw_name = Field::name;
    napi_value js_key = nullptr;
    check(env, napi_create_string_utf8(env, raw_name, NAPI_AUTO_LENGTH, &js_key));
    bool own = false;
    check(env, napi_has_own_property(env, obj, js_key, &own));
    napi_value js_val = nullptr;
    check(env, napi_get_property(env, obj, js_key, &js_val));
    auto handle_missing = [&]() {
      if constexpr (traits_t::has_defaults) {
        // Keep the C++ default member initializer from `T out{}`.
        validate_field(env, out, f);
      } else if constexpr (Field::is_optional) {
        out.*(f.ptr) = std::nullopt;
      } else {
        throw type_error(std::string("property '") + raw_name + "': missing required property");
      }
    };
    constexpr bool accepts_undefined = std::is_same_v<ValT, anybind::value> ||
                                       (caster_kinds<ValT>::value & js_kind::undefined) != 0;
    if constexpr (!accepts_undefined) {
      if (own) {
        try {
          out.*(f.ptr) = type_caster<ValT>::from_js(env, js_val);
          return;
        } catch (const type_error& e) {
          napi_valuetype val_type = napi_undefined;
          check(env, napi_typeof(env, js_val, &val_type));
          if (val_type == napi_undefined) {
            handle_missing();
            return;
          }
          throw type_error(std::string("property '") + raw_name + "': " + e.what());
        }
      }
    }
    napi_valuetype val_type = napi_undefined;
    check(env, napi_typeof(env, js_val, &val_type));
    // Inherited properties count (e.g. getters on a class prototype), except
    // the built-ins every object inherits, such as `constructor` or `toString`.
    bool missing = false;
    if constexpr (std::is_same_v<ValT, anybind::value>) {
      if (own) {
        missing = false;
      } else {
        bool has = false;
        check(env, napi_has_property(env, obj, js_key, &has));
        missing = !has || inherited_from_object_prototype(env, obj, js_key);
      }
    } else {
      missing =
          val_type == napi_undefined || (!own && inherited_from_object_prototype(env, obj, js_key));
    }
    if (missing) {
      handle_missing();
      return;
    }
    try {
      out.*(f.ptr) = type_caster<ValT>::from_js(env, js_val);
    } catch (const type_error& e) {
      throw type_error(std::string("property '") + raw_name + "': " + e.what());
    }
  }

  template <typename Value, typename Field>
  static void write_field(napi_env env, napi_value obj, Value&& value, const Field& f) {
    using ValT = typename Field::value_type;
    auto&& member = std::forward<Value>(value).*(f.ptr);
    napi_value js_val = nullptr;
    if constexpr (Field::is_optional) {
      if (!member.has_value()) return;
      js_val = type_caster<ValT>::to_js(env, *std::forward<decltype(member)>(member));
    } else {
      js_val = type_caster<ValT>::to_js(env, std::forward<decltype(member)>(member));
    }
    define_own_property(env, obj, Field::name, js_val);
  }

  template <size_t... I>
  static T from_js_impl(napi_env env, napi_value value, [[maybe_unused]] const fields_t& fields,
                        std::index_sequence<I...>) {
    T out{};
    (read_field(env, value, out, std::get<I>(fields)), ...);
    return out;
  }

  template <typename Value, size_t... I>
  static napi_value to_js_impl(napi_env env, Value&& value, [[maybe_unused]] const fields_t& fields,
                               std::index_sequence<I...>) {
    napi_value obj = nullptr;
    check(env, napi_create_object(env, &obj));
    (write_field(env, obj, std::forward<Value>(value), std::get<I>(fields)), ...);
    return obj;
  }

  static T from_js(napi_env env, napi_value value) {
    expect_plain_object(env, value);
    constexpr auto fields = traits_t::fields();
    return from_js_impl(env, value, fields,
                        std::make_index_sequence<std::tuple_size_v<fields_t>>{});
  }

  template <typename Value>
  static napi_value to_js(napi_env env, Value&& value) {
    constexpr auto fields = traits_t::fields();
    return to_js_impl(env, std::forward<Value>(value), fields,
                      std::make_index_sequence<std::tuple_size_v<fields_t>>{});
  }
};

template <>
struct type_caster<anybind::value> {
  using ts = anybind::detail::ts::unknown;
  static anybind::value from_js(napi_env env, napi_value v) { return anybind::value(env, v); }
  static napi_value to_js(napi_env env, const anybind::value& v) {
    if (!v || v.env() != env) {
      throw std::runtime_error("anybind: cannot return an empty or foreign-environment JS handle");
    }
    return v.raw();
  }
};

template <>
struct type_caster<anybind::object> {
  using ts = anybind::detail::ts::record<anybind::detail::ts::string, anybind::detail::ts::unknown>;
  static anybind::object from_js(napi_env env, napi_value v) {
    expect_type(env, v, napi_object, "object");
    return anybind::object(env, v);
  }
  static napi_value to_js(napi_env env, const anybind::object& v) {
    if (!v || v.env() != env) {
      throw std::runtime_error("anybind: cannot return an empty or foreign-environment JS handle");
    }
    return v.raw();
  }
};

template <>
struct type_caster<anybind::function> {
  using ts = anybind::detail::ts::io<anybind::detail::ts::function<anybind::detail::ts::unknown(
                                         anybind::detail::ts::rest<anybind::detail::ts::never>)>,
                                     anybind::detail::ts::function<anybind::detail::ts::unknown(
                                         anybind::detail::ts::rest<anybind::detail::ts::unknown>)>>;
  static anybind::function from_js(napi_env env, napi_value v) {
    expect_type(env, v, napi_function, "function");
    return anybind::function(env, v);
  }
  static napi_value to_js(napi_env env, const anybind::function& v) {
    if (!v || v.env() != env) {
      throw std::runtime_error("anybind: cannot return an empty or foreign-environment JS handle");
    }
    return v.raw();
  }
};

/*
 * Recursive type-property check across containers, optionals, variants and
 * `ANYBIND_STRUCT` fields, used to reject non-owning views, scoped JS handles,
 * raw pointers and JS-thread-affine callbacks across scope or thread boundaries.
 */
template <template <typename> class Pred, typename T, typename SFINAE = void>
struct any_nested_matches : Pred<intrinsic_t<T>> {};

template <template <typename> class Pred, typename T>
struct any_nested_matches<Pred, std::optional<T>> : any_nested_matches<Pred, intrinsic_t<T>> {};

template <template <typename> class Pred, typename T, typename Alloc>
struct any_nested_matches<Pred, std::vector<T, Alloc>> : any_nested_matches<Pred, intrinsic_t<T>> {
};

template <template <typename> class Pred, typename T, size_t N>
struct any_nested_matches<Pred, std::array<T, N>> : any_nested_matches<Pred, intrinsic_t<T>> {};

template <template <typename> class Pred, typename K, typename V, typename Compare, typename Alloc>
struct any_nested_matches<Pred, std::map<K, V, Compare, Alloc>>
    : std::disjunction<any_nested_matches<Pred, intrinsic_t<K>>,
                       any_nested_matches<Pred, intrinsic_t<V>>> {};

template <template <typename> class Pred, typename K, typename V, typename Hash, typename KeyEqual,
          typename Alloc>
struct any_nested_matches<Pred, std::unordered_map<K, V, Hash, KeyEqual, Alloc>>
    : std::disjunction<any_nested_matches<Pred, intrinsic_t<K>>,
                       any_nested_matches<Pred, intrinsic_t<V>>> {};

template <template <typename> class Pred, typename... Ts>
struct any_nested_matches<Pred, std::variant<Ts...>>
    : std::disjunction<any_nested_matches<Pred, intrinsic_t<Ts>>...> {};

template <template <typename> class Pred, typename FieldsTuple>
struct any_struct_field_matches;

template <template <typename> class Pred, typename... Fields>
struct any_struct_field_matches<Pred, std::tuple<Fields...>>
    : std::disjunction<any_nested_matches<Pred, intrinsic_t<typename Fields::member_type>>...> {};

template <template <typename> class Pred, typename T>
struct any_nested_matches<Pred, T, std::enable_if_t<anybind::struct_traits<T>::is_specialized>>
    : any_struct_field_matches<Pred, decltype(anybind::struct_traits<T>::fields())> {};

template <template <typename> class Pred, typename T>
inline constexpr bool any_nested_matches_v = any_nested_matches<Pred, intrinsic_t<T>>::value;

template <typename T>
struct is_string_view_pred : std::bool_constant<std::is_same_v<T, std::string_view> ||
                                                std::is_same_v<T, std::u16string_view>> {};

template <typename T>
struct is_binary_view_pred : std::false_type {};
template <typename Byte>
struct is_binary_view_pred<anybind::basic_bytes_view<Byte>> : std::true_type {};
template <typename Byte>
struct is_binary_view_pred<anybind::basic_array_buffer<Byte>> : std::true_type {};
template <typename T>
struct is_binary_view_pred<anybind::typed_array<T>> : std::true_type {};

template <typename T>
struct is_js_handle_pred : std::bool_constant<std::is_base_of_v<anybind::value, T>> {};

template <typename T>
struct is_std_function_pred : std::false_type {};
template <typename Sig>
struct is_std_function_pred<std::function<Sig>> : std::true_type {};

template <typename T>
struct is_raw_pointer_pred : std::is_pointer<T> {};

/*
 * `std::function<R(Args...)>` <-> JS function.
 *
 * JS -> C++: the returned `std::function` calls the JS function with converted
 * arguments and converts its result to `R`. Copies share one persistent
 * reference, so the callback may be stored and called during later calls into
 * the addon, but only on the JS thread that owns `env` and while that
 * environment is alive. A JS exception thrown by the callback propagates
 * through the C++ caller as `error_already_set`.
 *
 * C++ -> JS: a non-empty `std::function` becomes a JS function that converts
 * and checks its arguments like a bound function.
 */
template <typename R, typename... Args>
struct type_caster<std::function<R(Args...)>> {
  static_assert(!std::is_reference_v<R>,
                "anybind: std::function callbacks must return by value, not by reference");
  ANYBIND_DETAIL_NO_NESTED_VIEW(intrinsic_t<R>);
  static_assert(!any_nested_matches_v<is_binary_view_pred, R>,
                "anybind: std::function callbacks cannot return non-owning binary views (the "
                "callback's JS handle scope closes on return); return anybind::bytes instead");
  static_assert(std::is_base_of_v<anybind::value, intrinsic_t<R>> ||
                    !any_nested_matches_v<is_js_handle_pred, R>,
                "anybind: std::function callbacks cannot return containers or structs holding "
                "scoped JS handles (the callback's handle scope closes on return); return "
                "anybind::value/object/function directly or use anybind::ref<T>");

  using fn_t = std::function<R(Args...)>;
  using ts = anybind::detail::ts::function<ts_of<R>(ts_of<Args>...)>;

  static fn_t from_js(napi_env env, napi_value value) {
    expect_type(env, value, napi_function, "function");
    auto target = std::make_shared<anybind::ref<anybind::function>>(anybind::function(env, value));
    return [target](Args... args) -> R { return call_js(*target, std::forward<Args>(args)...); };
  }

  static napi_value to_js(napi_env env, const fn_t& f) {
    if (!f) throw std::runtime_error("anybind: cannot convert an empty std::function to JS");
    using record_t = overload_record<function_call<fn_t>>;
    typename record_t::slots_t slots{};
    const size_t min_args = compute_min_args(slots, std::index_sequence_for<Args...>{});
    return create_js_function(
        env, "", std::unique_ptr<record_t>(new record_t(f, std::move(slots), min_args)));
  }

 private:
  /* Closes a handle scope even when the callback throws. */
  struct scope_guard {
    napi_env env;
    napi_handle_scope scope;
    ~scope_guard() { napi_close_handle_scope(env, scope); }
  };

  struct escapable_scope_guard {
    napi_env env;
    napi_escapable_handle_scope scope;
    ~escapable_scope_guard() { napi_close_escapable_handle_scope(env, scope); }
  };

  template <typename... CallArgs>
  static R call_js(const anybind::ref<anybind::function>& target, CallArgs&&... args) {
    napi_env env = target.env();
    if (!env) throw std::runtime_error("anybind: callback is no longer available");
    if constexpr (std::is_base_of_v<anybind::value, intrinsic_t<R>>) {
      napi_escapable_handle_scope scope = nullptr;
      check(env, napi_open_escapable_handle_scope(env, &scope));
      escapable_scope_guard guard{env, scope};
      std::optional<anybind::function> fn = target.get();
      if (!fn) throw std::runtime_error("anybind: callback is no longer available");
      anybind::value result = fn->call(std::forward<CallArgs>(args)...);
      try {
        R checked = cast_from_js<R>(env, result.raw());
        napi_value escaped = nullptr;
        check(env, napi_escape_handle(env, scope, checked.raw(), &escaped));
        return intrinsic_t<R>(env, escaped);
      } catch (const type_error& e) {
        throw type_error(std::string("callback return value: ") + e.what());
      }
    } else {
      // A fresh scope keeps handles from piling up when C++ calls back in a loop.
      napi_handle_scope scope = nullptr;
      check(env, napi_open_handle_scope(env, &scope));
      scope_guard guard{env, scope};
      std::optional<anybind::function> fn = target.get();
      if (!fn) throw std::runtime_error("anybind: callback is no longer available");
      anybind::value result = fn->call(std::forward<CallArgs>(args)...);
      if constexpr (std::is_void_v<R>) {
        (void)result;
      } else {
        try {
          return cast_from_js<R>(env, result.raw());
        } catch (const type_error& e) {
          throw type_error(std::string("callback return value: ") + e.what());
        }
      }
    }
  }
};

}  // namespace detail

/* === Thread pool async work and Promises === */

template <typename R>
class async_task;

namespace detail {

template <typename>
inline constexpr bool always_false_v = false;

template <typename R>
struct async_callable_base {
  virtual ~async_callable_base() = default;
  virtual R invoke() = 0;
};

template <typename R, typename Fn>
struct async_callable_impl final : async_callable_base<R> {
  Fn fn;
  template <typename F>
  explicit async_callable_impl(F&& f) : fn(std::forward<F>(f)) {}
  R invoke() override { return fn(); }
};

template <typename R, typename Fn>
anybind::async_task<R> make_async_task(std::string name, Fn&& fn);

inline napi_value create_js_error(napi_env env, const char* message,
                                  bool is_type_error = false) noexcept {
  napi_value msg = nullptr;
  napi_value err = nullptr;
  if (napi_create_string_utf8(env, message ? message : "unknown error", NAPI_AUTO_LENGTH, &msg) !=
      napi_ok) {
    return nullptr;
  }
  const napi_status status = is_type_error ? napi_create_type_error(env, nullptr, msg, &err)
                                           : napi_create_error(env, nullptr, msg, &err);
  return status == napi_ok ? err : nullptr;
}

inline napi_value exception_to_js_error(napi_env env, std::exception_ptr ep) noexcept {
  try {
    std::rethrow_exception(ep);
  } catch (const error_already_set&) {
    napi_value pending = nullptr;
    if (napi_get_and_clear_last_exception(env, &pending) == napi_ok && pending != nullptr) {
      return pending;
    }
    return create_js_error(env, "a JavaScript exception is pending");
  } catch (const js_error& e) {
    if (napi_value err = make_js_error(env, e)) return err;
    return create_js_error(env, e.what());
  } catch (const type_error& e) {
    return create_js_error(env, e.what(), true);
  } catch (const std::exception& e) {
    return create_js_error(env, e.what(), false);
  } catch (...) {
    return create_js_error(env, "unknown C++ exception", false);
  }
}

struct empty_async_result {};

template <typename R>
struct async_work_state {
  napi_async_work work = nullptr;
  napi_deferred deferred = nullptr;
  std::unique_ptr<async_callable_base<R>> task;
  std::conditional_t<std::is_void_v<R>, empty_async_result, std::optional<R>> result{};
  std::exception_ptr error;
};

}  // namespace detail

/**
 * Represents work scheduled on the Node-API thread pool whose result resolves
 * a JavaScript `Promise<R>`. Create one with `anybind::async(...)` and return
 * it from a bound function or method.
 *
 * The callable runs off the JS thread, so it must own everything it accesses
 * and must not touch `napi_env` or JS handles. Results and C++ exceptions are
 * marshaled back on the JS thread once the work completes.
 */
template <typename R>
class async_task {
  static_assert(std::is_void_v<R> ||
                    (!std::is_reference_v<R> && !std::is_const_v<R> && !std::is_volatile_v<R>),
                "anybind::async_task<R>: R must be void or an unqualified value type");
  static_assert(std::is_void_v<R> || !detail::any_nested_matches_v<detail::is_raw_pointer_pred, R>,
                "anybind::async_task<R>: return a value, std::unique_ptr<T>, or "
                "std::shared_ptr<T> instead of a raw pointer");
  static_assert(std::is_void_v<R> || !detail::any_nested_matches_v<detail::is_js_handle_pred, R>,
                "anybind::async_task<R>: worker tasks run off the JS thread and cannot return "
                "JS handles");
  static_assert(std::is_void_v<R> ||
                    (!detail::any_nested_matches_v<detail::is_string_view_pred, R> &&
                     !detail::any_nested_matches_v<detail::is_binary_view_pred, R>),
                "anybind::async_task<R>: worker tasks cannot return non-owning views "
                "(std::string_view, bytes_view, typed_array); return owning types like "
                "std::string or anybind::bytes instead");

 public:
  async_task() noexcept = default;
  async_task(const async_task&) = delete;
  async_task& operator=(const async_task&) = delete;
  async_task(async_task&&) noexcept = default;
  async_task& operator=(async_task&&) noexcept = default;

  explicit operator bool() const noexcept { return task_ != nullptr; }

 private:
  template <typename T, typename SFINAE>
  friend struct detail::type_caster;

  template <typename T, typename Fn>
  friend async_task<T> detail::make_async_task(std::string name, Fn&& fn);

  async_task(std::unique_ptr<detail::async_callable_base<R>> task, std::string name) noexcept
      : task_(std::move(task)), name_(std::move(name)) {}

  std::unique_ptr<detail::async_callable_base<R>> task_;
  std::string name_;
};

namespace detail {
template <typename R, typename Fn>
anybind::async_task<R> make_async_task(std::string name, Fn&& fn) {
  using Callable = std::decay_t<Fn>;
  return anybind::async_task<R>(
      std::make_unique<async_callable_impl<R, Callable>>(std::forward<Fn>(fn)), std::move(name));
}

template <typename R>
struct type_caster<anybind::async_task<R>> {
  using ts = anybind::detail::ts::promise<ts_of<R>>;

  static anybind::async_task<R> from_js(napi_env, napi_value) {
    static_assert(always_false_v<R>,
                  "anybind::async_task<R> can only be returned to JavaScript as a Promise");
    return {};
  }

  static napi_value to_js(napi_env env, anybind::async_task<R>&& value) {
    if (!value) throw std::runtime_error("anybind: cannot return an empty async_task");

    auto state = std::make_unique<async_work_state<R>>();
    state->task = std::move(value.task_);

    napi_value resource_name = nullptr;
    const char* label = value.name_.empty() ? "anybind::async" : value.name_.c_str();
    check(env, napi_create_string_utf8(env, label, NAPI_AUTO_LENGTH, &resource_name));

    check(env, napi_create_async_work(env, nullptr, resource_name, &execute, &complete, state.get(),
                                      &state->work));

    napi_deferred deferred = nullptr;
    napi_value promise = nullptr;
    const napi_status promise_status = napi_create_promise(env, &deferred, &promise);
    if (promise_status != napi_ok) {
      napi_delete_async_work(env, state->work);
      state->work = nullptr;
      check(env, promise_status);
    }
    state->deferred = deferred;

    const napi_status status = napi_queue_async_work(env, state->work);
    if (status != napi_ok) {
      napi_delete_async_work(env, state->work);
      state->work = nullptr;
      napi_value undefined = nullptr;
      if (napi_get_undefined(env, &undefined) == napi_ok) {
        napi_resolve_deferred(env, deferred, undefined);
      }
      check(env, status);
    }
    state.release();
    return promise;
  }

 private:
  static void execute(napi_env, void* data) noexcept {
    auto* state = static_cast<async_work_state<R>*>(data);
    try {
      if constexpr (std::is_void_v<R>) {
        state->task->invoke();
      } else {
        state->result.emplace(state->task->invoke());
      }
    } catch (...) {
      state->error = std::current_exception();
    }
    state->task.reset();
  }

  static void complete(napi_env env, napi_status status, void* data) noexcept {
    std::unique_ptr<async_work_state<R>> state(static_cast<async_work_state<R>*>(data));
    if (state->work != nullptr) {
      napi_delete_async_work(env, state->work);
      state->work = nullptr;
    }
    if (status != napi_ok) {
      const char* message = status == napi_cancelled ? "anybind: async work was cancelled"
                                                     : "anybind: async work failed";
      if (napi_value err = create_js_error(env, message)) {
        napi_reject_deferred(env, state->deferred, err);
      }
      return;
    }
    if (state->error) {
      if (napi_value err = exception_to_js_error(env, state->error)) {
        napi_reject_deferred(env, state->deferred, err);
      }
      return;
    }
    try {
      napi_value js_result = nullptr;
      if constexpr (std::is_void_v<R>) {
        check(env, napi_get_undefined(env, &js_result));
      } else {
        js_result = type_caster<R>::to_js(env, std::move(*state->result));
      }
      napi_resolve_deferred(env, state->deferred, js_result);
    } catch (...) {
      if (napi_value err = exception_to_js_error(env, std::current_exception())) {
        napi_reject_deferred(env, state->deferred, err);
      }
    }
  }
};
}  // namespace detail

/**
 * Schedules `fn` on the Node-API thread pool with an async resource name and
 * returns an `async_task<R>` that resolves a JavaScript `Promise<R>`.
 */
template <typename Fn>
auto async(std::string_view name, Fn&& fn) {
  using Callable = std::decay_t<Fn>;
  static_assert(std::is_invocable_v<Callable&>,
                "anybind::async: callable must be invocable with no arguments");
  using R = std::invoke_result_t<Callable&>;
  return detail::make_async_task<R>(std::string(name), std::forward<Fn>(fn));
}

/**
 * Schedules `fn` on the Node-API thread pool and returns an `async_task<R>`
 * that resolves a JavaScript `Promise<R>`.
 */
template <typename Fn>
auto async(Fn&& fn) {
  return async(std::string_view{}, std::forward<Fn>(fn));
}

/* === Thread-safe callbacks === */

namespace detail {

template <typename T>
struct tsfn_safe_arg {
  static constexpr bool value = !any_nested_matches_v<is_string_view_pred, T> &&
                                !any_nested_matches_v<is_binary_view_pred, T> &&
                                !any_nested_matches_v<is_js_handle_pred, T> &&
                                !any_nested_matches_v<is_raw_pointer_pred, T>;
};

template <typename R>
struct tsfn_safe_return {
  static constexpr bool value =
      std::is_void_v<R> ||
      (!std::is_reference_v<R> && !std::is_const_v<R> && !std::is_volatile_v<R> &&
       tsfn_safe_arg<R>::value && !any_nested_matches_v<is_std_function_pred, R>);
};

/* Reads `value` as a string: a string property of an object, or the value coerced. */
inline bool read_js_text(napi_env env, napi_value value, std::string& out) noexcept {
  try {
    size_t len = 0;
    if (napi_get_value_string_utf8(env, value, nullptr, 0, &len) != napi_ok) return false;
    std::string text(len, '\0');
    if (napi_get_value_string_utf8(env, value, text.data(), len + 1, &len) != napi_ok) {
      return false;
    }
    text.resize(len);
    out = std::move(text);
    return true;
  } catch (...) {
    return false;
  }
}

inline void read_js_string_property(napi_env env, napi_value obj, const char* key,
                                    std::string& out) noexcept {
  napi_value prop = nullptr;
  napi_valuetype type = napi_undefined;
  if (napi_get_named_property(env, obj, key, &prop) != napi_ok ||
      napi_typeof(env, prop, &type) != napi_ok || type != napi_string) {
    // A getter may have thrown; drop that exception rather than the one being captured.
    napi_value ignored = nullptr;
    napi_get_and_clear_last_exception(env, &ignored);
    return;
  }
  read_js_text(env, prop, out);
}

/*
 * Takes the pending JS exception as a `js_error`, keeping its name, message and
 * stack so the error can cross threads and be recreated on the JS thread.
 */
inline js_error capture_js_error(napi_env env) noexcept {
  std::string name;
  std::string message = "JavaScript callback failed";
  std::string stack;
  try {
    bool pending = false;
    napi_value exc = nullptr;
    if (napi_is_exception_pending(env, &pending) != napi_ok || !pending ||
        napi_get_and_clear_last_exception(env, &exc) != napi_ok || exc == nullptr) {
      return js_error(std::move(name), std::move(message));
    }
    napi_valuetype type = napi_undefined;
    if (napi_typeof(env, exc, &type) == napi_ok && (type == napi_object || type == napi_function)) {
      read_js_string_property(env, exc, "name", name);
      read_js_string_property(env, exc, "stack", stack);
      std::string text;
      napi_value prop = nullptr;
      napi_valuetype prop_type = napi_undefined;
      if (napi_get_named_property(env, exc, "message", &prop) == napi_ok &&
          napi_typeof(env, prop, &prop_type) == napi_ok && prop_type == napi_string &&
          read_js_text(env, prop, text)) {
        message = std::move(text);
        return js_error(std::move(name), std::move(message), std::move(stack));
      }
      napi_value ignored = nullptr;
      napi_get_and_clear_last_exception(env, &ignored);
    }
    // Not an error object: use the thrown value as text, as `String(value)` would.
    napi_value str = nullptr;
    std::string text;
    if (napi_coerce_to_string(env, exc, &str) == napi_ok && read_js_text(env, str, text)) {
      message = std::move(text);
    } else {
      napi_value ignored = nullptr;
      napi_get_and_clear_last_exception(env, &ignored);
      message = "JavaScript callback threw an exception";
    }
    return js_error(std::move(name), std::move(message), std::move(stack));
  } catch (...) {
    return js_error(std::string(), "JavaScript callback threw an exception");
  }
}

/*
 * Shared ownership state for one `napi_threadsafe_function`.
 *
 * `napi_create_threadsafe_function` starts with `initial_thread_count = 1`,
 * owned by `tsfn_owner`. Both `tsfn_owner` and the Node-API finalizer hold a
 * strong `std::shared_ptr<tsfn_core>` so teardown never races with destruction.
 *
 * Node-API invokes `finalize` on the JS thread and frees the handle once
 * `finalize` returns. Every worker-thread call into the handle (`enqueue` or
 * `close`) therefore increments `worker_in_flight` while holding `mutex`,
 * unlocks before touching Node-API (so synchronous finalization on the JS
 * thread never deadlocks), and decrements `worker_in_flight` afterwards.
 * `finalize` waits for `worker_in_flight == 0` before returning.
 */
struct tsfn_core {
  mutable std::mutex mutex;
  std::condition_variable idle;
  size_t worker_in_flight = 0;
  napi_threadsafe_function tsfn = nullptr;
  napi_env env = nullptr;
  std::thread::id js_thread;
  bool closed = false;

  void close(napi_threadsafe_function_release_mode mode) noexcept {
    const bool on_js_thread = std::this_thread::get_id() == js_thread;
    napi_threadsafe_function handle = nullptr;
    {
      std::lock_guard<std::mutex> lock(mutex);
      handle = tsfn;
      tsfn = nullptr;
      closed = true;
      if (handle != nullptr && !on_js_thread) ++worker_in_flight;
    }
    if (handle != nullptr) {
      napi_release_threadsafe_function(handle, mode);
      if (!on_js_thread) {
        std::lock_guard<std::mutex> lock(mutex);
        if (--worker_in_flight == 0) idle.notify_all();
      }
    }
  }

  static void finalize(napi_env, void* data, void*) noexcept {
    std::unique_ptr<std::shared_ptr<tsfn_core>> ref(static_cast<std::shared_ptr<tsfn_core>*>(data));
    auto& core = **ref;
    std::unique_lock<std::mutex> lock(core.mutex);
    core.tsfn = nullptr;
    core.closed = true;
    // The handle is freed when this returns: wait for worker calls still using it.
    core.idle.wait(lock, [&] { return core.worker_in_flight == 0; });
  }
};

struct tsfn_owner {
  std::shared_ptr<tsfn_core> core;
  explicit tsfn_owner(std::shared_ptr<tsfn_core> c) noexcept : core(std::move(c)) {}
  ~tsfn_owner() noexcept {
    if (core) core->close(napi_tsfn_release);
  }
};

template <typename R, typename... Args>
struct tsfn_payload {
  std::tuple<std::decay_t<Args>...> args;
  std::optional<std::promise<R>> promise;

  explicit tsfn_payload(std::tuple<std::decay_t<Args>...> a, bool with_promise)
      : args(std::move(a)) {
    if (with_promise) promise.emplace();
  }
};

template <typename Tuple, size_t... I>
void tsfn_convert_args(napi_env env, Tuple& args, napi_value* argv, std::index_sequence<I...>) {
  ((argv[I] =
        type_caster<std::tuple_element_t<I, Tuple>>::to_js(env, std::move(std::get<I>(args)))),
   ...);
}

template <typename R, typename... Args>
void tsfn_call_js(napi_env env, napi_value js_callback, void*, void* data) noexcept {
  using payload_t = tsfn_payload<R, Args...>;
  std::unique_ptr<payload_t> payload(static_cast<payload_t*>(data));
  if (env == nullptr || js_callback == nullptr) {
    if (payload->promise) {
      payload->promise->set_exception(std::make_exception_ptr(
          std::runtime_error("anybind::threadsafe_function: environment is closing")));
    }
    return;
  }

  try {
    napi_value undefined = nullptr;
    check(env, napi_get_undefined(env, &undefined));
    napi_value result = nullptr;
    napi_status status = napi_ok;
    if constexpr (sizeof...(Args) == 0) {
      status = napi_call_function(env, undefined, js_callback, 0, nullptr, &result);
    } else {
      napi_value argv[sizeof...(Args)];
      tsfn_convert_args(env, payload->args, argv, std::index_sequence_for<Args...>{});
      status = napi_call_function(env, undefined, js_callback, sizeof...(Args), argv, &result);
    }

    if (status != napi_ok) {
      if (payload->promise) {
        payload->promise->set_exception(std::make_exception_ptr(capture_js_error(env)));
      }
      // For fire-and-forget calls, leave any pending JS exception for Node-API to report.
      return;
    }

    if (payload->promise) {
      if constexpr (std::is_void_v<R>) {
        payload->promise->set_value();
      } else {
        try {
          payload->promise->set_value(cast_from_js<R>(env, result));
        } catch (const type_error& e) {
          throw type_error(std::string("callback return value: ") + e.what());
        }
      }
    }
  } catch (const error_already_set&) {
    if (payload->promise) {
      payload->promise->set_exception(std::make_exception_ptr(capture_js_error(env)));
    }
  } catch (const type_error& e) {
    if (payload->promise) {
      payload->promise->set_exception(std::current_exception());
    } else {
      napi_throw_type_error(env, nullptr, e.what());
    }
  } catch (const std::exception& e) {
    if (payload->promise) {
      payload->promise->set_exception(std::current_exception());
    } else {
      napi_throw_error(env, nullptr, e.what());
    }
  } catch (...) {
    if (payload->promise) {
      payload->promise->set_exception(std::current_exception());
    } else {
      napi_throw_error(env, nullptr, "unknown C++ exception");
    }
  }
}

}  // namespace detail

/**
 * Thread-safe handle to a JavaScript function (`napi_threadsafe_function`),
 * callable from any thread. Copies share the same underlying handle and release
 * it automatically once the last copy is destroyed (or when `release()` /
 * `abort()` is called).
 *
 * Arguments and return values cross threads by ownership, so non-owning views
 * (`std::string_view`, `bytes_view`, `typed_array<T>`) and scoped JS handles
 * (`value`, `object`, `function`) are rejected at compile time.
 */
template <typename Sig>
class threadsafe_function;

template <typename R, typename... Args>
class threadsafe_function<R(Args...)> {
  static_assert((detail::tsfn_safe_arg<Args>::value && ...),
                "anybind::threadsafe_function: arguments must be owning C++ types that can cross "
                "threads (use std::string, anybind::bytes, or smart pointers instead of "
                "non-owning views, raw pointers, or JS handles)");
  static_assert(detail::tsfn_safe_return<R>::value,
                "anybind::threadsafe_function: return type must be void or an owning C++ value "
                "type (not a reference, raw pointer, view, JS handle, or std::function)");

 public:
  threadsafe_function() noexcept = default;

  /**
   * Creates a thread-safe callback from a scoped JS `function`, with an optional
   * queue limit (`0` = unbounded) and async resource name.
   */
  static threadsafe_function create(
      const function& callback, size_t max_queue_size = 0,
      std::string_view resource_name = "anybind::threadsafe_function") {
    if (!callback) {
      throw std::invalid_argument("anybind::threadsafe_function: callback handle is empty");
    }
    return from_raw(callback.env(), callback.raw(), max_queue_size, resource_name);
  }

  explicit operator bool() const noexcept {
    if (!owner_) return false;
    auto& core = *owner_->core;
    std::lock_guard<std::mutex> lock(core.mutex);
    return !core.closed && core.tsfn != nullptr;
  }

  /**
   * Queues a call on the JS thread and returns a `std::future<R>` settled with
   * the JS callback's return value. If the callback throws, the future holds an
   * `anybind::js_error`; a result that fails to convert gives a `type_error`. Safe to call
   * from any thread. Blocks while a bounded queue is full, except on the JS
   * thread, where waiting would deadlock: there the future fails instead.
   */
  std::future<R> call_async(Args... args) const {
    auto payload = std::make_unique<detail::tsfn_payload<R, Args...>>(
        std::tuple<std::decay_t<Args>...>(std::forward<Args>(args)...), true);
    std::future<R> future = payload->promise->get_future();
    const napi_status status = enqueue(std::move(payload), napi_tsfn_blocking);
    if (status != napi_ok) {
      std::promise<R> failed;
      failed.set_exception(std::make_exception_ptr(std::runtime_error(
          status == napi_queue_full ? "anybind::threadsafe_function: queue is full"
                                    : "anybind::threadsafe_function: callback is closed")));
      return failed.get_future();
    }
    return future;
  }

  /**
   * Queues a fire-and-forget call on the JS thread, blocking while a bounded
   * queue is full. On the JS thread itself, where waiting would deadlock, it
   * does not block. Returns `false` if the call was not queued: the queue is
   * full on the JS thread, or the callback is empty, released, aborted, or closing.
   */
  template <typename Ret = R, std::enable_if_t<std::is_void_v<Ret>, int> = 0>
  bool call(Args... args) const {
    return enqueue(std::make_unique<detail::tsfn_payload<R, Args...>>(
                       std::tuple<std::decay_t<Args>...>(std::forward<Args>(args)...), false),
                   napi_tsfn_blocking) == napi_ok;
  }

  /**
   * Queues a fire-and-forget call without blocking. Returns `false` if the queue
   * is full or the callback is empty, released, aborted, or closing.
   */
  template <typename Ret = R, std::enable_if_t<std::is_void_v<Ret>, int> = 0>
  bool try_call(Args... args) const {
    return enqueue(std::make_unique<detail::tsfn_payload<R, Args...>>(
                       std::tuple<std::decay_t<Args>...>(std::forward<Args>(args)...), false),
                   napi_tsfn_nonblocking) == napi_ok;
  }

  /**
   * Calls the JS callback from a background thread and blocks until it returns.
   * Throws if called from the JS thread itself (which would deadlock), if the
   * environment closes, or with an `anybind::js_error` if the JS callback throws.
   */
  template <typename Ret = R, std::enable_if_t<!std::is_void_v<Ret>, int> = 0>
  Ret call(Args... args) const {
    if (owner_ && std::this_thread::get_id() == owner_->core->js_thread) {
      throw std::runtime_error(
          "anybind::threadsafe_function::call: cannot block for a return value on the JS thread; "
          "use call_async() instead");
    }
    return call_async(std::forward<Args>(args)...).get();
  }

  auto operator()(Args... args) const { return call(std::forward<Args>(args)...); }

  /** Releases the underlying handle; already-queued calls still run. */
  void release() noexcept {
    if (owner_) owner_->core->close(napi_tsfn_release);
  }

  /** Aborts the underlying handle, unblocking blocked callers and rejecting new calls. */
  void abort() noexcept {
    if (owner_) owner_->core->close(napi_tsfn_abort);
  }

  /** Keeps the JS event loop alive while this handle is active (JS thread only). */
  void ref() const {
    if (!owner_) return;
    auto& core = *owner_->core;
    if (std::this_thread::get_id() != core.js_thread) {
      throw std::runtime_error(
          "anybind::threadsafe_function::ref: must be called on the JS thread");
    }
    std::lock_guard<std::mutex> lock(core.mutex);
    if (core.closed || core.tsfn == nullptr) return;
    detail::check(core.env, napi_ref_threadsafe_function(core.env, core.tsfn));
  }

  /** Allows the JS event loop to exit even if this handle is still active (JS thread only). */
  void unref() const {
    if (!owner_) return;
    auto& core = *owner_->core;
    if (std::this_thread::get_id() != core.js_thread) {
      throw std::runtime_error(
          "anybind::threadsafe_function::unref: must be called on the JS thread");
    }
    std::lock_guard<std::mutex> lock(core.mutex);
    if (core.closed || core.tsfn == nullptr) return;
    detail::check(core.env, napi_unref_threadsafe_function(core.env, core.tsfn));
  }

 private:
  template <typename T, typename SFINAE>
  friend struct detail::type_caster;

  explicit threadsafe_function(std::shared_ptr<detail::tsfn_owner> owner) noexcept
      : owner_(std::move(owner)) {}

  static threadsafe_function from_raw(napi_env env, napi_value func, size_t max_queue_size,
                                      std::string_view resource_name) {
    napi_value name = nullptr;
    const char* ptr = resource_name.empty() ? "anybind::threadsafe_function" : resource_name.data();
    const size_t len = resource_name.empty() ? NAPI_AUTO_LENGTH : resource_name.size();
    detail::check(env, napi_create_string_utf8(env, ptr, len, &name));

    auto core = std::make_shared<detail::tsfn_core>();
    core->env = env;
    core->js_thread = std::this_thread::get_id();
    auto finalize_ref = std::make_unique<std::shared_ptr<detail::tsfn_core>>(core);
    detail::check(env, napi_create_threadsafe_function(
                           env, func, nullptr, name, max_queue_size, 1, finalize_ref.get(),
                           &detail::tsfn_core::finalize, nullptr, &detail::tsfn_call_js<R, Args...>,
                           &core->tsfn));
    finalize_ref.release();
    return threadsafe_function(std::make_shared<detail::tsfn_owner>(std::move(core)));
  }

  napi_status enqueue(std::unique_ptr<detail::tsfn_payload<R, Args...>> payload,
                      napi_threadsafe_function_call_mode mode) const noexcept {
    if (!owner_) return napi_closing;
    auto& core = *owner_->core;
    const bool on_js_thread = std::this_thread::get_id() == core.js_thread;
    // Only the JS thread drains the queue, so it must never wait for space in it.
    if (on_js_thread) mode = napi_tsfn_nonblocking;
    napi_threadsafe_function handle = nullptr;
    {
      std::lock_guard<std::mutex> lock(core.mutex);
      if (core.closed || core.tsfn == nullptr) return napi_closing;
      if (napi_acquire_threadsafe_function(core.tsfn) != napi_ok) {
        core.closed = true;
        return napi_closing;
      }
      handle = core.tsfn;
      if (!on_js_thread) ++core.worker_in_flight;
    }
    const napi_status status = napi_call_threadsafe_function(handle, payload.get(), mode);
    if (status == napi_ok) {
      payload.release();
    }
    napi_release_threadsafe_function(handle, napi_tsfn_release);
    if (!on_js_thread) {
      std::lock_guard<std::mutex> lock(core.mutex);
      if (--core.worker_in_flight == 0) core.idle.notify_all();
    }
    return status;
  }

  std::shared_ptr<detail::tsfn_owner> owner_;
};

namespace detail {

template <typename R, typename... Args>
struct type_caster<anybind::threadsafe_function<R(Args...)>> {
  using fn_t = anybind::threadsafe_function<R(Args...)>;
  using ts = anybind::detail::ts::function<ts_of<R>(ts_of<Args>...)>;

  static fn_t from_js(napi_env env, napi_value value) {
    expect_type(env, value, napi_function, "function");
    return fn_t::from_raw(env, value, 0, "anybind::threadsafe_function");
  }

  static napi_value to_js(napi_env, const fn_t&) {
    static_assert(always_false_v<R>,
                  "anybind::threadsafe_function<Sig> can only be converted from a JS function "
                  "parameter");
    return nullptr;
  }
};

}  // namespace detail

/** Handle to the module being initialized inside ANYBIND_MODULE. */
class module_ {
 public:
  module_(napi_env env, napi_value exports)
      : env_(env), exports_(exports), registry_(&detail::type_registry::get(env)) {}

  module_(const module_&) = delete;
  module_& operator=(const module_&) = delete;
  module_(module_&&) = delete;
  module_& operator=(module_&&) = delete;

  /**
   * Binds a free function, function pointer or (capturing) lambda. Binding
   * several callables under the same name creates overloads: a call runs the
   * first one, by the rules of `detail::overload_set`, whose parameters match
   * the arguments, and the `.d.ts` lists one signature per overload.
   */
  template <typename Func, typename... Extra>
  module_& def(const char* name, Func&& f, Extra&&... extra) {
    if constexpr (std::is_pointer_v<std::remove_reference_t<Func>>) {
      if (!f) throw std::invalid_argument("anybind: null function pointer");
    }
    return add_function(name,
                        make_function<void>(std::forward<Func>(f), std::forward<Extra>(extra)...));
  }

  /** Binds a documented function: the doc becomes the JSDoc summary of this overload. */
  template <typename Func, typename... Extra>
  module_& def(const char* name, Func&& f, doc summary, Extra&&... extra) {
    if constexpr (std::is_pointer_v<std::remove_reference_t<Func>>) {
      if (!f) throw std::invalid_argument("anybind: null function pointer");
    }
    auto record = make_function<void>(std::forward<Func>(f), std::forward<Extra>(extra)...);
#if !ANYBIND_NO_RUNTIME_DTS
    detail::jsdoc_prepend_summary(record->jsdoc, summary.text);
#else
    (void)summary;
#endif
    return add_function(name, std::move(record));
  }

  napi_env env() const { return env_; }
  napi_value exports() const { return exports_; }

  /** TypeScript declarations for everything bound so far. */
  const std::string& dts() const { return dts_; }

 private:
  template <typename T, typename Holder>
  friend class class_;
  template <typename E>
  friend class enum_;

  ANYBIND_COLD module_& add_function(const char* name,
                                     std::unique_ptr<detail::overload_base> record) {
    if (!name) throw std::invalid_argument("anybind: export name cannot be null");
    const std::string export_name = name;
    check_export_name(export_name);
    export_entry* found = nullptr;
    for (auto& e : entries_) {
      if (e.name == export_name) {
        found = &e;
        break;
      }
    }
    if (!found) {
      auto set = std::make_unique<detail::overload_set>();
      set->name = export_name;
#if !ANYBIND_NO_RUNTIME_DTS
      signature_decl sig{record->signature, record->jsdoc};
#endif
      set->add(std::move(record));
      detail::overload_set* raw_set = set.get();
      napi_value fn = detail::create_js_function(env_, export_name.c_str(), std::move(set));
#if !ANYBIND_NO_RUNTIME_DTS
      entries_.push_back(
          {export_name, local_name_for(export_name), overload_binding{{std::move(sig)}, raw_set}});
#else
      entries_.push_back({export_name, {}, overload_binding{raw_set}});
#endif
      try {
#if !ANYBIND_NO_RUNTIME_DTS
        auto declarations = render_dts();
#endif
        detail::define_own_property(env_, exports_, export_name.c_str(), fn);
#if !ANYBIND_NO_RUNTIME_DTS
        dts_.swap(declarations);
#endif
      } catch (...) {
        entries_.pop_back();
        throw;
      }
    } else if (auto* overloads = std::get_if<overload_binding>(&found->binding)) {
      append_overload(*overloads, std::move(record));
    } else {
      const char* kind =
          std::holds_alternative<class_binding>(found->binding) ? "a class" : "an enum";
      throw std::runtime_error("anybind: export '" + export_name + "' is " + kind);
    }
    return *this;
  }

  template <typename Owner, typename Func, typename... Extra,
            std::enable_if_t<(detail::is_arg_or_doc<std::decay_t<Extra>>::value && ...), int> = 0>
  auto make_function(Func&& f, Extra&&... extra) const {
    return make_function<Owner>(std::forward<Func>(f), return_value_policy::automatic,
                                std::forward<Extra>(extra)...);
  }

  template <typename Owner, typename Func, typename Policy, typename... Extra,
            std::enable_if_t<std::is_base_of_v<return_value_policy::tag, Policy>, int> = 0>
  auto make_function(Func&& f, Policy, Extra&&... extra) const {
    static_assert(!std::is_same_v<Policy, return_value_policy::reference_internal_t> ||
                      !std::is_void_v<Owner>,
                  "anybind: reference_internal requires an instance receiver");
    using F = std::decay_t<Func>;
    using traits = detail::bound_traits<F, Owner>;
    auto ctx = ts_context();
    auto record = detail::make_overload<detail::function_call<F, Owner, Policy>>(
        typename traits::args{}, std::forward<Func>(f), ctx, std::forward<Extra>(extra)...);
    if constexpr (!std::is_void_v<Owner>)
      record->requires_mutable_receiver = !traits::const_receiver;
#if !ANYBIND_NO_RUNTIME_DTS
    record->signature += ": ";
    detail::ts_write_wrapped<detail::ts_of<typename traits::return_type>, detail::ts_dir::out, 0>(
        record->signature, ctx);
#endif
    return record;
  }

#if !ANYBIND_NO_RUNTIME_DTS
  struct signature_decl {
    std::string text;
    std::string jsdoc;
  };
#endif

  struct overload_binding {
#if !ANYBIND_NO_RUNTIME_DTS
    std::vector<signature_decl> signatures;
#endif
    detail::overload_set* set;
  };

  struct method_binding {
    overload_binding overloads;
    // Keep the callback data alive while the builder can add overloads, even
    // if addon initialization replaces or removes the prototype property.
    std::shared_ptr<ref<function>> keep_alive;
  };

  struct property_types {
#if !ANYBIND_NO_RUNTIME_DTS
    std::string read;
    std::string write;  // Empty for a read-only property.
#endif
  };

  enum class member_target { prototype, constructor };

  struct class_member {
    std::string name;
    std::variant<method_binding, property_types> binding;
    member_target target = member_target::prototype;
#if !ANYBIND_NO_RUNTIME_DTS
    /* JSDoc comment body of a property; methods document each overload instead. */
    std::string jsdoc;
#endif
  };

  struct class_binding {
    overload_binding constructors;
    std::vector<class_member> members;
#if !ANYBIND_NO_RUNTIME_DTS
    std::string jsdoc;
#endif
  };

  struct enum_member {
    std::string name;
    int64_t value;
  };

  struct enum_binding {
    std::vector<enum_member> members;
    bool flags = false;
  };

  struct export_entry {
    std::string name;
    /* Private declaration name, or empty if `name` can be declared directly. */
    std::string local;
    std::variant<overload_binding, class_binding, enum_binding> binding;
    detail::type_info* type = nullptr;
  };

  /* Class names are resolved when the declarations are rendered (`render_dts`). */
  detail::ts_context ts_context() const {
    detail::ts_context ctx;
    ctx.defer_bound = true;
    return ctx;
  }

  ANYBIND_COLD void append_overload(overload_binding& entry,
                                    std::unique_ptr<detail::overload_base> record) {
#if !ANYBIND_NO_RUNTIME_DTS
    entry.signatures.push_back({record->signature, record->jsdoc});
    try {
      auto declarations = render_dts();
      entry.set->add(std::move(record));
      dts_.swap(declarations);
    } catch (...) {
      entry.signatures.pop_back();
      throw;
    }
#else
    entry.set->add(std::move(record));
#endif
  }

#if !ANYBIND_NO_RUNTIME_DTS
  /*
   * A valid identifier is declared as `export function name(...)`. A reserved
   * word (`delete`, `default`) or a name that is not an identifier (`my-fn`) is
   * declared under a private local name and re-exported with
   * `export { local as name }`; the string form `export { local as "my-fn" }`
   * needs TypeScript 5.6 or later.
   */
  std::string local_name_for(std::string_view export_name, bool needs_alias = false) const {
    auto taken = [&](std::string_view candidate) {
      for (const auto& e : entries_) {
        if ((e.local.empty() ? e.name : e.local) == candidate) return true;
      }
      return false;
    };
    if (!needs_alias && detail::ts_is_ident(export_name) &&
        !detail::ts_is_reserved_word(export_name) && !taken(export_name))
      return {};
    std::string base = "__anybind_";
    for (char c : export_name) {
      const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                      c == '_' || c == '$';
      base += ok ? c : '_';
    }
    std::string local = base;
    for (size_t n = 2; taken(local); ++n) local = base + "_" + std::to_string(n);
    return local;
  }
#endif

  static void check_export_name(std::string_view name) {
    if (name == "__anybind_dts__")
      throw std::runtime_error("anybind: export name '__anybind_dts__' is already in use");
  }

  std::string type_local_name(const char* name) const {
    if (!name || !*name) throw std::invalid_argument("anybind: a bound type needs an export name");
    check_export_name(name);
    for (const auto& e : entries_) {
      if (e.name == name) {
        throw std::runtime_error("anybind: export name '" + std::string(name) +
                                 "' is already in use");
      }
    }
#if ANYBIND_NO_RUNTIME_DTS
    return {};
#else
    // TypeScript restricts some bindings or parses them as type operators.
    // Keep the built-in Record<K, V> available for dictionary signatures.
    constexpr std::string_view restricted[] = {"Record",
                                               "Date",
                                               "Promise",
                                               "Int8Array",
                                               "Uint8Array",
                                               "Uint8ClampedArray",
                                               "Int16Array",
                                               "Uint16Array",
                                               "Int32Array",
                                               "Uint32Array",
                                               "Float32Array",
                                               "Float64Array",
                                               "BigInt64Array",
                                               "BigUint64Array",
                                               "ArrayBuffer",
                                               "ArrayBufferView",
                                               "any",
                                               "arguments",
                                               "as",
                                               "await",
                                               "bigint",
                                               "boolean",
                                               "eval",
                                               "implements",
                                               "infer",
                                               "interface",
                                               "intrinsic",
                                               "keyof",
                                               "let",
                                               "never",
                                               "number",
                                               "object",
                                               "package",
                                               "private",
                                               "protected",
                                               "public",
                                               "readonly",
                                               "static",
                                               "string",
                                               "symbol",
                                               "undefined",
                                               "unique",
                                               "unknown",
                                               "yield"};
    bool needs_alias = false;
    for (auto word : restricted) {
      if (word == name) needs_alias = true;
    }
    return local_name_for(name, needs_alias);
#endif
  }

  size_t publish_type(export_entry entry, const void* id, napi_value value,
                      bool shared_holder = false) {
    entries_.push_back(std::move(entry));
    try {
      napi_ref ref = nullptr;
      detail::check(env_, napi_create_reference(env_, value, 1, &ref));
      auto& added = entries_.back();
      auto& info = registry_->register_type(env_, id, added.name, ref, added.local);
      info.shared_holder = shared_holder;
      added.type = &info;
      try {
#if !ANYBIND_NO_RUNTIME_DTS
        auto declarations = render_dts();
#endif
        napi_property_descriptor desc{
            added.name.c_str(),      nullptr, nullptr, nullptr, nullptr, value,
            napi_default_jsproperty, nullptr};
        detail::check(env_, napi_define_properties(env_, exports_, 1, &desc));
#if !ANYBIND_NO_RUNTIME_DTS
        dts_.swap(declarations);
#endif
      } catch (...) {
        registry_->unregister_type(env_, info);
        throw;
      }
    } catch (...) {
      entries_.pop_back();
      throw;
    }
    return entries_.size() - 1;
  }

  ANYBIND_COLD size_t add_class(const char* name, const void* id, bool shared_holder,
                                std::unique_ptr<detail::overload_base> record,
                                [[maybe_unused]] const char* summary) {
    auto local = type_local_name(name);
    auto constructors = std::make_unique<detail::overload_set>();
    constructors->name = std::string("new ") + name;
#if !ANYBIND_NO_RUNTIME_DTS
    std::string jsdoc;
    detail::jsdoc_prepend_summary(jsdoc, summary);
    class_binding binding{{{}, constructors.get()}, {}, std::move(jsdoc)};
    if (record) {
      binding.constructors.signatures.push_back({record->signature, record->jsdoc});
      constructors->add(std::move(record));
    }
#else
    class_binding binding{{constructors.get()}, {}};
    if (record) constructors->add(std::move(record));
#endif
    napi_value ctor = nullptr;
    detail::check(env_,
                  napi_define_class(env_, name, NAPI_AUTO_LENGTH, detail::overload_set::construct,
                                    constructors.get(), 0, nullptr, &ctor));
    detail::check(env_, napi_add_finalizer(env_, ctor, constructors.get(),
                                           detail::overload_set::finalize, nullptr, nullptr));
    constructors.release();
    return publish_type({name, std::move(local), std::move(binding)}, id, ctor, shared_holder);
  }

  template <typename T, typename Base>
  void set_base(size_t index) {
    static_assert(std::is_class_v<Base> && std::is_same_v<Base, detail::intrinsic_t<Base>> &&
                      !std::is_same_v<T, Base> && std::is_convertible_v<T*, Base*>,
                  "anybind: expected a distinct, public, unambiguous base class");
    auto& parent = registry_->registered_base(detail::type_id<Base>());
    auto& child = *entries_[index].type;
    if (child.base) throw std::invalid_argument("anybind: class already has a registered base");
    parent.derived.push_back(&child);
    child.to_base = [](const void* p) -> const void* {
      return static_cast<const Base*>(static_cast<const T*>(p));
    };
    child.base = &parent;
    registry_->instances.reindex(env_, child);
    try {
#if !ANYBIND_NO_RUNTIME_DTS
      auto declarations = render_dts();
#endif
      detail::link_class_prototypes(env_, child.export_ref, parent.export_ref);
#if !ANYBIND_NO_RUNTIME_DTS
      dts_.swap(declarations);
#endif
    } catch (...) {
      child.base = nullptr;
      child.to_base = nullptr;
      registry_->instances.reindex(env_, child);
      for (auto it = parent.derived.begin(); it != parent.derived.end(); ++it) {
        if (*it == &child) {
          parent.derived.erase(it);
          break;
        }
      }
      throw;
    }
  }

  size_t add_enum(const char* name, const void* id, bool is_flags) {
    auto local = type_local_name(name);
    napi_value object = nullptr;
    detail::check(env_, napi_create_object(env_, &object));
    const size_t index =
        publish_type({name, std::move(local), enum_binding{{}, is_flags}}, id, object);
    entries_[index].type->enum_flags = is_flags;
    return index;
  }

  void add_enum_value(size_t index, const char* name, int64_t value, napi_value js_value) {
    if (!name || !*name) throw std::invalid_argument("anybind: an enum value needs a name");
    auto& entry = entries_[index];
    auto& members = std::get<enum_binding>(entry.binding).members;
    for (const auto& m : members) {
      if (m.name == name) {
        throw std::invalid_argument("anybind: duplicate enum member '" + entry.name + "." + name +
                                    "'");
      }
    }
    napi_value object = nullptr;
    detail::check(env_, napi_get_reference_value(env_, entry.type->export_ref, &object));
    members.push_back({name, value});
    bool inserted = false;
    try {
      inserted = entry.type->enum_values.insert(static_cast<double>(value)).second;
#if !ANYBIND_NO_RUNTIME_DTS
      auto declarations = render_dts();
#endif
      napi_property_descriptor desc{name,    nullptr,  nullptr,         nullptr,
                                    nullptr, js_value, napi_enumerable, nullptr};
      detail::check(env_, napi_define_properties(env_, object, 1, &desc));
#if !ANYBIND_NO_RUNTIME_DTS
      dts_.swap(declarations);
#endif
    } catch (...) {
      if (inserted) entry.type->enum_values.erase(static_cast<double>(value));
      members.pop_back();
      throw;
    }
  }

  static class_member* find_member(export_entry& entry, const char* name,
                                   member_target target = member_target::prototype) {
    if (!name || !*name || std::string_view(name) == "constructor")
      throw std::invalid_argument(
          "anybind: a class member needs a non-empty name other than 'constructor'");

    if (target == member_target::constructor) {
      const std::string_view key(name);
      if (key == "prototype" || key == "caller" || key == "arguments")
        throw std::invalid_argument("anybind: reserved static member name '" + std::string(key) +
                                    "'");
    }
    for (auto& member : std::get<class_binding>(entry.binding).members) {
      if (member.target == target && member.name == name) return &member;
    }
    return nullptr;
  }

  ANYBIND_COLD void define_member(export_entry& entry, class_member member,
                                  const napi_property_descriptor& desc,
                                  std::shared_ptr<void> accessors = {}) {
    napi_value ctor = nullptr;
    detail::check(env_, napi_get_reference_value(env_, entry.type->export_ref, &ctor));

    napi_value target = ctor;
    if (member.target == member_target::prototype)
      detail::check(env_, napi_get_named_property(env_, ctor, "prototype", &target));

    auto& members = std::get<class_binding>(entry.binding).members;
    members.push_back(std::move(member));
    try {
#if !ANYBIND_NO_RUNTIME_DTS
      auto declarations = render_dts();
#endif
      // A replacement prototype can expose the accessor functions even if its
      // defineProperty trap throws. Their callback data must survive that call.
      if (accessors) entry.type->accessors.push_back(std::move(accessors));
      detail::check(env_, napi_define_properties(env_, target, 1, &desc));
#if !ANYBIND_NO_RUNTIME_DTS
      dts_.swap(declarations);
#endif
    } catch (...) {
      members.pop_back();
      throw;
    }
  }

  ANYBIND_COLD void add_method(size_t index, const char* name,
                               std::unique_ptr<detail::overload_base> record,
                               member_target target = member_target::prototype) {
    auto& entry = entries_[index];
    if (auto* member = find_member(entry, name, target)) {
      if (auto* method = std::get_if<method_binding>(&member->binding)) {
        append_overload(method->overloads, std::move(record));
        return;
      }
      throw std::invalid_argument("anybind: class member '" + member->name +
                                  "' is already a property");
    }
    auto set = std::make_unique<detail::overload_set>();
    set->name = entry.name + "." + name;
    if (target == member_target::prototype) set->receiver_info = entry.type;
#if !ANYBIND_NO_RUNTIME_DTS
    overload_binding binding{{{record->signature, record->jsdoc}}, set.get()};
#else
    overload_binding binding{set.get()};
#endif
    set->add(std::move(record));
    auto invoke = target == member_target::constructor ? detail::overload_set::invoke_static
                                                       : detail::overload_set::invoke;
    napi_value fn = detail::create_js_function(env_, name, std::move(set), invoke);
    method_binding method{std::move(binding), std::make_shared<ref<function>>(function(env_, fn))};
    napi_property_descriptor desc{
        name, nullptr, nullptr, nullptr, nullptr, fn, napi_default_method, nullptr};
#if !ANYBIND_NO_RUNTIME_DTS
    define_member(entry, {name, std::move(method), target, {}}, desc);
#else
    define_member(entry, {name, std::move(method), target}, desc);
#endif
  }

  template <typename Owner, typename Getter, typename Setter, typename Policy>
  void add_property(size_t index, const char* name, Getter getter, Setter setter, Policy,
                    [[maybe_unused]] const char* summary = nullptr) {
    static_assert(!std::is_same_v<Policy, return_value_policy::reference_internal_t> ||
                      !std::is_void_v<Owner>,
                  "anybind: reference_internal requires an instance receiver");
    constexpr bool is_static = std::is_void_v<Owner>;
    static_assert(
        is_static ? !std::is_member_pointer_v<Getter> : !std::is_member_object_pointer_v<Getter>,
        "anybind: a property getter must be a member function or a callable, and only instance "
        "property getters take a member function pointer");
    using G = detail::bound_traits<Getter, Owner>;
    constexpr auto target = is_static ? member_target::constructor : member_target::prototype;
    static_assert(G::arity == 0 && !std::is_void_v<typename G::return_type>,
                  "anybind: a property getter must take no arguments and return a value");
    auto& entry = entries_[index];
    if (find_member(entry, name, target))
      throw std::invalid_argument("anybind: class member '" + std::string(name) +
                                  "' is already bound");
    if constexpr (std::is_pointer_v<Getter> || std::is_member_pointer_v<Getter>) {
      if (!getter) throw std::invalid_argument("anybind: null property getter");
    }

    using accessors = detail::property_accessors<Owner, Getter, Setter, Policy>;
#if !ANYBIND_NO_RUNTIME_DTS
    auto ctx = ts_context();
    property_types types{
        detail::ts_format<detail::ts_of<typename G::return_type>>(detail::ts_dir::out, ctx), {}};
#else
    property_types types{};
#endif
    napi_property_descriptor desc{
        name,    nullptr, nullptr,           accessors::template invoke<false>,
        nullptr, nullptr, napi_configurable, nullptr};
    if constexpr (!std::is_same_v<Setter, decltype(nullptr)>) {
      static_assert(
          is_static ? !std::is_member_pointer_v<Setter> : !std::is_member_object_pointer_v<Setter>,
          "anybind: a property setter must be a member function or a callable, and only instance "
          "property setters take a member function pointer");
      using S = detail::bound_traits<Setter, Owner>;
      static_assert(S::arity == 1, "anybind: a property setter must take one argument");
      if constexpr (std::is_pointer_v<Setter> || std::is_member_pointer_v<Setter>) {
        if (!setter) throw std::invalid_argument("anybind: null property setter");
      }
#if !ANYBIND_NO_RUNTIME_DTS
      types.write = detail::ts_format<detail::ts_of<typename S::template arg_type<0>>>(
          detail::ts_dir::in, ctx);
#endif
      desc.setter = accessors::template invoke<true>;
    }
    auto callbacks = std::make_shared<accessors>(accessors{std::move(getter), std::move(setter),
                                                           entry.name + "." + name,
                                                           is_static ? nullptr : entry.type});
    desc.data = callbacks.get();
#if !ANYBIND_NO_RUNTIME_DTS
    std::string jsdoc;
    detail::jsdoc_prepend_summary(jsdoc, summary);
    define_member(entry, {name, std::move(types), target, std::move(jsdoc)}, desc,
                  std::move(callbacks));
#else
    define_member(entry, {name, std::move(types), target}, desc, std::move(callbacks));
#endif
  }

#if !ANYBIND_NO_RUNTIME_DTS
  static void append_signatures(std::string& out, std::string_view indent,
                                const std::string& prefix, const overload_binding& binding) {
    const auto& signatures = binding.signatures;
    for (auto it = signatures.begin(); it != signatures.end(); ++it) {
      // Distinct C++ overloads can share one TypeScript signature; the first one's doc is kept.
      bool duplicate = false;
      for (auto prev = signatures.begin(); prev != it; ++prev) {
        if (prev->text == it->text) {
          duplicate = true;
          break;
        }
      }
      if (duplicate) continue;
      detail::append_jsdoc(out, indent, it->jsdoc);
      out += prefix + it->text + ";\n";
    }
  }

  ANYBIND_COLD static void append_enum(std::string& out, const export_entry& entry,
                                       const enum_binding& binding) {
    const auto& name = entry.local.empty() ? entry.name : entry.local;
    out += entry.local.empty() ? "export declare const " : "declare const ";
    out += name + ": {\n";
    std::string values;
    std::unordered_set<int64_t> seen;
    for (const auto& member : binding.members) {
      out += "  readonly ";
      detail::ts_append_property_name(out, member.name);
      auto literal = std::to_string(member.value);
      out += ": " + literal + ";\n";
      if (seen.insert(member.value).second) {
        if (!values.empty()) values += " | ";
        values += literal;
      }
    }
    out += "};\n";
    if (entry.local.empty()) out += "export ";
    // Flags combine freely, so any number is a valid value.
    const std::string type = binding.flags ? "number" : values.empty() ? "never" : values;
    out += "type " + name + " = " + type + ";\n";
  }

  /*
   * TypeScript rejects a member that changes the type of an inherited one, but C++ hides base
   * members freely. Extend the base without the names the derived class declares;
   * compatible members still keep the derived class assignable to the base.
   */
  ANYBIND_COLD std::string render_heritage(std::string& out, const std::string& decl,
                                           const detail::type_info& base,
                                           const class_binding& cls) const {
    std::string name, instance_keys, static_keys = "\"prototype\"";
    detail::append_bound_placeholder(name, base.id);
    for (const auto& member : cls.members) {
      auto& keys = member.target == member_target::constructor ? static_keys : instance_keys;
      if (!keys.empty()) keys += " | ";
      detail::ts_append_quoted(keys, member.name);
    }
    if (cls.members.empty()) return " extends " + name;
    const auto local = local_name_for(decl + "_base", true);
    out += "declare const " + local + ": (new () => Omit<" + name + ", ";
    out += (instance_keys.empty() ? "never" : instance_keys) + ">) & Omit<typeof " + name;
    out += ", " + static_keys + ">;\n";
    return " extends " + local;
  }

  ANYBIND_COLD std::string render_dts() const {
    std::string out;
    for (const auto& e : entries_) {
      if (const auto* cls = std::get_if<class_binding>(&e.binding)) {
        const auto heritage =
            e.type->base
                ? render_heritage(out, e.local.empty() ? e.name : e.local, *e.type->base, *cls)
                : std::string();
        detail::append_jsdoc(out, "", cls->jsdoc);
        out += e.local.empty() ? "export class " + e.name : "declare class " + e.local;
        out += heritage + " {\n";
        if (cls->constructors.signatures.empty()) {
          out += "  protected constructor();\n";
        } else {
          append_signatures(out, "  ", "  constructor", cls->constructors);
        }
        for (const auto& member : cls->members) {
          std::string name;
          detail::ts_append_property_name(name, member.name);
          std::string prefix = member.target == member_target::constructor ? "  static " : "  ";
          if (const auto* method = std::get_if<method_binding>(&member.binding)) {
            append_signatures(out, "  ", prefix + name, method->overloads);
          } else {
            detail::append_jsdoc(out, "  ", member.jsdoc);
            const auto& types = std::get<property_types>(member.binding);
            if (types.write.empty()) {
              out += prefix + "readonly " + name + ": " + types.read + ";\n";
            } else if (types.read == types.write) {
              out += prefix + name + ": " + types.read + ";\n";
            } else {
              out += prefix + "get " + name + "(): " + types.read + ";\n";
              out += prefix + "set " + name + "(value: " + types.write + ");\n";
            }
          }
        }
        out += "}\n";
      } else if (const auto* enumeration = std::get_if<enum_binding>(&e.binding)) {
        append_enum(out, e, *enumeration);
      } else {
        append_signatures(
            out, "", e.local.empty() ? "export function " + e.name : "declare function " + e.local,
            std::get<overload_binding>(e.binding));
      }
      if (e.local.empty()) continue;
      out += "export { ";
      out += e.local;
      out += " as ";
      if (detail::ts_is_ident(e.name)) {
        out += e.name;
      } else {
        detail::ts_append_quoted(out, e.name);
      }
      out += " };\n";
    }
    // Resolve class names now, so classes registered after a signature that uses
    // them (or after their own constructors) still get their names.
    return detail::resolve_bound_placeholders(out, registry_, detail::signature_use::declaration);
  }
#endif

  napi_env env_;
  napi_value exports_;
  detail::type_registry* registry_;
  std::string dts_;
  std::vector<export_entry> entries_;
};

/** Exports named C++ enum values as read-only numeric properties during module initialization. */
template <typename E>
class enum_ {
  static_assert(std::is_enum_v<E> && std::is_same_v<E, detail::intrinsic_t<E>>,
                "anybind::enum_<E>: E must be an unqualified enum type");

 public:
  enum_(module_& m, const char* name)
      : module_ref_(m), index_(m.add_enum(name, detail::type_id<E>(), false)) {}

  /** Binds a bit-flag enum: integer combinations of its values convert too. */
  enum_(module_& m, const char* name, flags_t)
      : module_ref_(m), index_(m.add_enum(name, detail::type_id<E>(), true)) {}

  /** Adds a named value. Different names may refer to the same numeric value. */
  enum_& value(const char* name, E value) {
    // Promote small underlying types (including bool) to a number. The integer
    // caster rejects values outside the JS safe range before we store the literal.
    auto number = +static_cast<std::underlying_type_t<E>>(value);
    napi_value js_value = detail::type_caster<decltype(number)>::to_js(module_ref_.env(), number);
    module_ref_.add_enum_value(index_, name, static_cast<int64_t>(number), js_value);
    return *this;
  }

 private:
  module_& module_ref_;
  size_t index_;
};

/** Exports a C++ class with JS-owned instances. Use this builder during module initialization. */
template <typename T, typename Holder = std::unique_ptr<T>>
class class_ {
  static_assert(std::is_same_v<Holder, std::unique_ptr<T>> ||
                    std::is_same_v<Holder, std::shared_ptr<T>>,
                "anybind::class_: holder must be unique_ptr<T> or shared_ptr<T>");
  static_assert(std::is_class_v<T> && std::is_same_v<T, detail::intrinsic_t<T>>,
                "anybind::class_<T>: T must be an unqualified class type");
  static_assert(detail::is_bound_class_v<T>,
                "anybind::class_<T>: T already has a specialized type_caster (e.g. "
                "ANYBIND_STRUCT or built-in type)");

 public:
  class_(module_& m, const char* name) : class_(m, name, init<>{}) {}

  /** Binds a documented class: the doc becomes the class declaration's JSDoc comment. */
  class_(module_& m, const char* name, doc summary) : class_(m, name, summary, init<>{}) {}

  /** Binds a class that cannot be constructed directly from JavaScript (e.g. abstract base). */
  class_(module_& m, const char* name, no_init_t) : class_(m, name, doc(nullptr), no_init) {}

  /** Binds a documented class that cannot be constructed directly from JavaScript. */
  class_(module_& m, const char* name, doc summary, no_init_t)
      : module_ref_(m),
        index_(m.add_class(name, detail::type_id<T>(), std::is_same_v<Holder, std::shared_ptr<T>>,
                           nullptr, summary.text)) {}

  /**
   * Binds the first constructor, optionally followed by an `anybind::doc` for it and one arg
   * specification per parameter.
   */
  template <typename... A, typename... Extra>
  class_(module_& m, const char* name, init<A...> signature, Extra&&... extra)
      : class_(m, name, doc(nullptr), signature, std::forward<Extra>(extra)...) {}

  /** Binds a documented class and its first constructor. */
  template <typename... A, typename... Extra>
  class_(module_& m, const char* name, doc summary, init<A...> signature, Extra&&... extra)
      : module_ref_(m),
        index_(m.add_class(name, detail::type_id<T>(), std::is_same_v<Holder, std::shared_ptr<T>>,
                           make_constructor(m, signature, std::forward<Extra>(extra)...),
                           summary.text)) {}

  /** Inherits the registered base's JS members and accepts T as that base in native calls. */
  template <typename Base>
  class_& base() {
    module_ref_.template set_base<T, Base>(index_);
    return *this;
  }

  /**
   * Adds another constructor overload in declaration order, optionally followed by an
   * `anybind::doc` for it and one arg specification per parameter.
   */
  template <typename... A, typename... Extra>
  class_& def(init<A...> signature, Extra&&... extra) {
    auto record = make_constructor(module_ref_, signature, std::forward<Extra>(extra)...);
    auto& cls = std::get<module_::class_binding>(module_ref_.entries_[index_].binding);
    module_ref_.append_overload(cls.constructors, std::move(record));
    return *this;
  }

  /**
   * Binds a method on the prototype. Repeated names add overloads. The method is a member
   * function, or any callable that takes the instance first (`T&`, `const T&`, `T*` or
   * `const T*`, or the same for a base class); a const instance parameter also accepts
   * read-only instances.
   */
  template <typename Method, typename... Extra>
  class_& def(const char* name, Method&& method, Extra&&... extra) {
    return def(name, std::forward<Method>(method), doc(nullptr), std::forward<Extra>(extra)...);
  }

  /** Binds a documented method: the doc becomes the JSDoc summary of this overload. */
  template <typename Method, typename... Extra>
  class_& def(const char* name, Method&& method, doc summary, Extra&&... extra) {
    using M = std::remove_reference_t<Method>;
    static_assert(!std::is_member_object_pointer_v<M>,
                  "anybind::class_::def: expected a member function or a callable taking the "
                  "instance first");
    if constexpr (std::is_member_function_pointer_v<M> || std::is_pointer_v<M>) {
      if (!method) throw std::invalid_argument("anybind: null method pointer");
    }
    auto record =
        module_ref_.make_function<T>(std::forward<Method>(method), std::forward<Extra>(extra)...);
#if !ANYBIND_NO_RUNTIME_DTS
    detail::jsdoc_prepend_summary(record->jsdoc, summary.text);
#else
    (void)summary;
#endif
    module_ref_.add_method(index_, name, std::move(record));
    return *this;
  }

  /** Binds a callable on the class constructor. Repeated names add overloads. */
  template <typename Func, typename... Extra>
  class_& def_static(const char* name, Func&& f, Extra&&... extra) {
    return def_static(name, std::forward<Func>(f), doc(nullptr), std::forward<Extra>(extra)...);
  }

  /** Binds a documented static callable: the doc becomes the JSDoc summary of this overload. */
  template <typename Func, typename... Extra>
  class_& def_static(const char* name, Func&& f, doc summary, Extra&&... extra) {
    using F = std::remove_reference_t<Func>;
    static_assert(!std::is_member_pointer_v<F>,
                  "anybind::class_::def_static expects a callable without an instance");

    if constexpr (std::is_pointer_v<F>) {
      if (!f) throw std::invalid_argument("anybind: null static method pointer");
    }

    auto record =
        module_ref_.make_function<void>(std::forward<Func>(f), std::forward<Extra>(extra)...);
#if !ANYBIND_NO_RUNTIME_DTS
    detail::jsdoc_prepend_summary(record->jsdoc, summary.text);
#else
    (void)summary;
#endif
    module_ref_.add_method(index_, name, std::move(record), module_::member_target::constructor);
    return *this;
  }

  /**
   * Binds a read-only prototype property, optionally documented. The getter is a
   * zero-argument member function or a callable that takes only the instance.
   */
  template <typename Getter, typename Policy = return_value_policy::automatic_t,
            detail::enable_if_policy_t<Policy> = 0>
  class_& def_property_readonly(const char* name, Getter getter, Policy policy = {}) {
    return def_property_readonly(name, std::move(getter), doc(nullptr), policy);
  }

  template <typename Getter, typename Policy = return_value_policy::automatic_t,
            detail::enable_if_policy_t<Policy> = 0>
  class_& def_property_readonly(const char* name, Getter getter, doc summary, Policy policy = {}) {
    module_ref_.add_property<T>(index_, name, std::move(getter), nullptr, policy, summary.text);
    return *this;
  }

  /**
   * Binds a prototype property to a getter and a setter, optionally documented. Each is a
   * member function or a callable that takes the instance first; the setter takes one value.
   */
  template <typename Getter, typename Setter, typename Policy = return_value_policy::automatic_t,
            detail::enable_if_policy_t<Policy> = 0>
  class_& def_property(const char* name, Getter getter, Setter setter, Policy policy = {}) {
    return def_property(name, std::move(getter), std::move(setter), doc(nullptr), policy);
  }

  template <typename Getter, typename Setter, typename Policy = return_value_policy::automatic_t,
            detail::enable_if_policy_t<Policy> = 0>
  class_& def_property(const char* name, Getter getter, Setter setter, doc summary,
                       Policy policy = {}) {
    static_assert(!std::is_same_v<Setter, decltype(nullptr)>,
                  "anybind::class_::def_property: expected a setter");
    module_ref_.add_property<T>(index_, name, std::move(getter), std::move(setter), policy,
                                summary.text);
    return *this;
  }

  /**
   * Binds a read-only property on the class constructor to a zero-argument callable,
   * optionally documented.
   */
  template <typename Getter, typename Policy = return_value_policy::automatic_t,
            detail::enable_if_policy_t<Policy> = 0>
  class_& def_property_readonly_static(const char* name, Getter getter, Policy policy = {}) {
    return def_property_readonly_static(name, std::move(getter), doc(nullptr), policy);
  }

  template <typename Getter, typename Policy = return_value_policy::automatic_t,
            detail::enable_if_policy_t<Policy> = 0>
  class_& def_property_readonly_static(const char* name, Getter getter, doc summary,
                                       Policy policy = {}) {
    module_ref_.add_property<void>(index_, name, std::move(getter), nullptr, policy, summary.text);
    return *this;
  }

  /**
   * Binds a property on the class constructor to a getter and a single-argument setter,
   * optionally documented.
   */
  template <typename Getter, typename Setter, typename Policy = return_value_policy::automatic_t,
            detail::enable_if_policy_t<Policy> = 0>
  class_& def_property_static(const char* name, Getter getter, Setter setter, Policy policy = {}) {
    return def_property_static(name, std::move(getter), std::move(setter), doc(nullptr), policy);
  }

  template <typename Getter, typename Setter, typename Policy = return_value_policy::automatic_t,
            detail::enable_if_policy_t<Policy> = 0>
  class_& def_property_static(const char* name, Getter getter, Setter setter, doc summary,
                              Policy policy = {}) {
    static_assert(!std::is_same_v<Setter, decltype(nullptr)>,
                  "anybind::class_::def_property_static: expected a setter");
    module_ref_.add_property<void>(index_, name, std::move(getter), std::move(setter), policy,
                                   summary.text);
    return *this;
  }

 private:
  template <typename... A, typename... Extra>
  static auto make_constructor(module_& m, init<A...>, Extra&&... extra) {
    using call = detail::constructor_call<T, A...>;
    return detail::make_overload<call>(typename call::args{}, call{}, m.ts_context(),
                                       std::forward<Extra>(extra)...);
  }

  template <typename... A, typename... Extra>
  static auto make_constructor(module_& m, init<A...> signature, doc summary, Extra&&... extra) {
    auto record = make_constructor(m, signature, std::forward<Extra>(extra)...);
#if !ANYBIND_NO_RUNTIME_DTS
    detail::jsdoc_prepend_summary(record->jsdoc, summary.text);
#else
    (void)summary;
#endif
    return record;
  }

  module_& module_ref_;
  size_t index_;
};

namespace detail {

inline napi_value init_module(napi_env env, napi_value exports, void (*init)(module_&)) {
  return guard(env, [&]() -> napi_value {
    module_ m(env, exports);
    init(m);
#if !ANYBIND_NO_RUNTIME_DTS
    // Hidden (non-enumerable) property read by `anybind-stubgen`.
    napi_value dts;
    check(env, napi_create_string_utf8(env, m.dts().data(), m.dts().size(), &dts));
    napi_property_descriptor desc{"__anybind_dts__", nullptr, nullptr,      nullptr,
                                  nullptr,           dts,     napi_default, nullptr};
    check(env, napi_define_properties(env, exports, 1, &desc));
#endif
    return exports;
  });
}

}  // namespace detail
}  // namespace anybind

#undef ANYBIND_DETAIL_NO_NESTED_VIEW

/**
 * Defines the entry point of an anybind extension.
 *
 *  ANYBIND_MODULE(my_addon, m) {
 *    m.def("add", [](int a, int b) { return a + b; });
 *  }
 */
#define ANYBIND_MODULE(name, variable)                                         \
  static void anybind_init_##name(::anybind::module_&);                        \
  NAPI_MODULE_INIT() {                                                         \
    return ::anybind::detail::init_module(env, exports, &anybind_init_##name); \
  }                                                                            \
  static void anybind_init_##name(::anybind::module_& variable)

/* === Plain struct registration macros (1 to 32 fields, MSVC-safe) === */

#define ANYBIND_DETAIL_PP_EXPAND(x) x
#define ANYBIND_DETAIL_PP_CAT_IMPL(a, b) a##b
#define ANYBIND_DETAIL_PP_CAT(a, b) ANYBIND_DETAIL_PP_CAT_IMPL(a, b)

#define ANYBIND_DETAIL_PP_NARGS_IMPL(p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13, p14, \
                                     p15, p16, p17, p18, p19, p20, p21, p22, p23, p24, p25, p26,  \
                                     p27, p28, p29, p30, p31, p32, n, ...)                        \
  n
#define ANYBIND_DETAIL_PP_NARGS(...)                                                               \
  ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_NARGS_IMPL(                                           \
      __VA_ARGS__, 32, 31, 30, 29, 28, 27, 26, 25, 24, 23, 22, 21, 20, 19, 18, 17, 16, 15, 14, 13, \
      12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0))

#define ANYBIND_DETAIL_PP_MAP_1(fn, c, x) fn(c, x)
#define ANYBIND_DETAIL_PP_MAP_2(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_1(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_3(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_2(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_4(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_3(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_5(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_4(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_6(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_5(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_7(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_6(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_8(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_7(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_9(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_8(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_10(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_9(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_11(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_10(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_12(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_11(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_13(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_12(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_14(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_13(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_15(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_14(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_16(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_15(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_17(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_16(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_18(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_17(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_19(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_18(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_20(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_19(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_21(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_20(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_22(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_21(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_23(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_22(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_24(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_23(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_25(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_24(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_26(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_25(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_27(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_26(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_28(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_27(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_29(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_28(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_30(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_29(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_31(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_30(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_32(fn, c, x, ...) \
  fn(c, x) ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_31(fn, c, __VA_ARGS__))

#define ANYBIND_DETAIL_PP_MAP_COMMA_1(fn, c, x) fn(c, x)
#define ANYBIND_DETAIL_PP_MAP_COMMA_2(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_1(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_3(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_2(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_4(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_3(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_5(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_4(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_6(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_5(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_7(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_6(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_8(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_7(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_9(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_8(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_10(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_9(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_11(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_10(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_12(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_11(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_13(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_12(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_14(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_13(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_15(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_14(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_16(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_15(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_17(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_16(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_18(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_17(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_19(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_18(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_20(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_19(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_21(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_20(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_22(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_21(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_23(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_22(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_24(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_23(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_25(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_24(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_26(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_25(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_27(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_26(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_28(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_27(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_29(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_28(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_30(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_29(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_31(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_30(fn, c, __VA_ARGS__))
#define ANYBIND_DETAIL_PP_MAP_COMMA_32(fn, c, x, ...) \
  fn(c, x), ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_MAP_COMMA_31(fn, c, __VA_ARGS__))

#define ANYBIND_DETAIL_PP_MAP(fn, c, ...)         \
  ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_CAT( \
      ANYBIND_DETAIL_PP_MAP_, ANYBIND_DETAIL_PP_NARGS(__VA_ARGS__))(fn, c, __VA_ARGS__))

#define ANYBIND_DETAIL_PP_MAP_COMMA(fn, c, ...)   \
  ANYBIND_DETAIL_PP_EXPAND(ANYBIND_DETAIL_PP_CAT( \
      ANYBIND_DETAIL_PP_MAP_COMMA_, ANYBIND_DETAIL_PP_NARGS(__VA_ARGS__))(fn, c, __VA_ARGS__))

#define ANYBIND_DETAIL_STRUCT_NAME(Type, field) \
  static constexpr char anybind_name##field[] = #field;
#define ANYBIND_DETAIL_STRUCT_ENTRY(Type, field) \
  ::anybind::make_field<anybind_name##field>(&Type::field)

#define ANYBIND_DETAIL_DEFINE_STRUCT(Type, HasDefaults, ...)                            \
  namespace anybind {                                                                   \
  template <>                                                                           \
  struct struct_traits<Type> {                                                          \
    static constexpr bool is_specialized = true;                                        \
    static constexpr bool has_defaults = (HasDefaults);                                 \
    ANYBIND_DETAIL_PP_MAP(ANYBIND_DETAIL_STRUCT_NAME, Type, __VA_ARGS__)                \
    static constexpr auto fields() noexcept {                                           \
      return ::std::make_tuple(                                                         \
          ANYBIND_DETAIL_PP_MAP_COMMA(ANYBIND_DETAIL_STRUCT_ENTRY, Type, __VA_ARGS__)); \
    }                                                                                   \
  };                                                                                    \
  } /* namespace anybind */                                                             \
  static_assert(true, "")

/**
 * Registers a plain C++ struct for value-based conversion to/from JS objects.
 * Invoke at global scope. Non-`std::optional` fields are required on JS input;
 * `std::optional<T>` fields become optional TS properties (`name?: T`).
 *
 *   struct Point { double x; double y; };
 *   ANYBIND_STRUCT(Point, x, y);
 */
#define ANYBIND_STRUCT(Type, ...) ANYBIND_DETAIL_DEFINE_STRUCT(Type, false, __VA_ARGS__)

/**
 * Registers a plain C++ struct whose fields have default member initializers.
 * Missing or `undefined` JS properties keep their C++ default values, and
 * TypeScript declarations mark all fields optional in parameter position
 * while keeping non-`std::optional` fields required in return position.
 *
 *   struct Options { bool gfm = true; bool xhtml = false; };
 *   ANYBIND_STRUCT_DEFAULTS(Options, gfm, xhtml);
 */
#define ANYBIND_STRUCT_DEFAULTS(Type, ...) ANYBIND_DETAIL_DEFINE_STRUCT(Type, true, __VA_ARGS__)
