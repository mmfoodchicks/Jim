// Base types and macros for the compile check. Declarations only: enough for
// clang to type-check the project the way MSVC does with the real engine.
// Written from the public UE 5.7 API; contains no engine source.
#pragma once

#include <atomic>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <new>
#include <type_traits>
#include <utility>

typedef unsigned char       uint8;
typedef unsigned short      uint16;
typedef unsigned int        uint32;
typedef unsigned long long  uint64;
typedef signed char         int8;
typedef short               int16;
typedef int                 int32;
typedef long long           int64;
typedef char                ANSICHAR;
typedef wchar_t             WIDECHAR;
typedef wchar_t             TCHAR;
typedef char8_t             UTF8CHAR;
typedef char16_t            UTF16CHAR;
typedef char32_t            UTF32CHAR;
typedef uint8               CHAR8;
typedef size_t              SIZE_T;
typedef ptrdiff_t           SSIZE_T;
typedef uintptr_t           UPTRINT;
typedef intptr_t            PTRINT;
typedef decltype(nullptr)   TYPE_OF_NULLPTR;

#define UE_BUILD_SHIPPING_WITH_EDITOR 0
#define USE_LOGGING_IN_SHIPPING 0
#define NO_LOGGING 0
#define WITH_ENGINE 1
#define WITH_COREUOBJECT 1
#define WITH_UNREAL_DEVELOPER_TOOLS 1
#define IS_MONOLITHIC 0
#define PLATFORM_WINDOWS_STUB 1
#define PLATFORM_64BITS 1
#define PLATFORM_LINUX 0
#define PLATFORM_MAC 0
#define PLATFORM_ANDROID 0
#define PLATFORM_IOS 0
#define PLATFORM_DESKTOP 1
#define PLATFORM_LITTLE_ENDIAN 1
#define ENGINE_PATCH_VERSION 0
#define STATS 1
#define DO_GUARD_SLOW 0
#define DO_ENSURE 1
#define WITH_METADATA 1
#define WITH_PHYSX 0
#define WITH_CHAOS 1
#define WITH_STATE_TREE 0

#define UE_STUB_EXPORT __attribute__((visibility("default")))
#define DLLEXPORT UE_STUB_EXPORT
#define DLLIMPORT

#define TEXT_PASTE(x) L##x
#define TEXT(x) TEXT_PASTE(x)
#define UTF8TEXT(x) u8##x
#define FORCEINLINE inline
#define UE_FORCEINLINE_HINT inline
#define FORCEINLINE_DEBUGGABLE inline
#define FORCENOINLINE __attribute__((noinline))
#define RESTRICT __restrict
#define CDECL
#define VARARGS
#define STDCALL
#define ABSTRACT abstract
#define UE_NODISCARD [[nodiscard]]
#define UE_NORETURN [[noreturn]]
#define UE_DEPRECATED(Version, Message) [[deprecated(Message)]]
#define UE_EXPERIMENTAL(Version, Message)
#define UE_INTERNAL
#define UE_LIFETIMEBOUND
#define PRAGMA_DISABLE_DEPRECATION_WARNINGS _Pragma("clang diagnostic push") _Pragma("clang diagnostic ignored \"-Wdeprecated-declarations\"")
#define PRAGMA_ENABLE_DEPRECATION_WARNINGS _Pragma("clang diagnostic pop")
#define PRAGMA_DISABLE_OPTIMIZATION
#define PRAGMA_ENABLE_OPTIMIZATION
#define UE_DISABLE_OPTIMIZATION
#define UE_ENABLE_OPTIMIZATION
#define LIKELY(x) (!!(x))
#define UNLIKELY(x) (!!(x))
#define UE_REQUIRES(...) , std::enable_if_t<(__VA_ARGS__), int> = 0
#define PURE_VIRTUAL(func, ...) { __VA_ARGS__ }
#define STRUCT_OFFSET(struc, member) offsetof(struc, member)
#define PREPROCESSOR_JOIN_INNER(x, y) x##y
#define PREPROCESSOR_JOIN(x, y) PREPROCESSOR_JOIN_INNER(x, y)
#define PREPROCESSOR_TO_STRING_INNER(x) #x
#define PREPROCESSOR_TO_STRING(x) PREPROCESSOR_TO_STRING_INNER(x)
#define UE_JOIN(x, y) PREPROCESSOR_JOIN(x, y)
#define UE_STRINGIZE(x) PREPROCESSOR_TO_STRING(x)
#define ANONYMOUS_VARIABLE(Name) PREPROCESSOR_JOIN(Name, __LINE__)
#define UE_SOURCE_LOCATION TEXT("source")
#define UE_NONCOPYABLE(TypeName) \
	TypeName(TypeName&&) = delete; TypeName(const TypeName&) = delete; \
	TypeName& operator=(const TypeName&) = delete; TypeName& operator=(TypeName&&) = delete;

// Every module's API macro. The module being compiled exports its own names;
// the others are plain declarations. check.py passes <MODULE>_API for project
// modules, so only engine modules are listed here.
#define CORE_API
#define COREUOBJECT_API
#define ENGINE_API
#define INPUTCORE_API
#define ENHANCEDINPUT_API
#define UMG_API
#define SLATE_API
#define SLATECORE_API
#define AIMODULE_API
#define NAVIGATIONSYSTEM_API
#define NIAGARA_API
#define GAMEPLAYTAGS_API
#define GAMEPLAYTASKS_API
#define NETCORE_API
#define DEVELOPERSETTINGS_API
#define ASSETREGISTRY_API
#define IMAGECORE_API
#define IMAGEWRAPPER_API
#define PHYSICSCORE_API
#define PROCEDURALMESHCOMPONENT_API
#define MOVIEPLAYER_API
#define LANDSCAPE_API
#define UNREALED_API
#define RENDERCORE_API
#define RHI_API
#define APPLICATIONCORE_API

enum { INDEX_NONE = -1 };
enum { UNICODE_BOM = 0xfeff };
enum EForceInit { ForceInit, ForceInitToZero };
enum ENoInit { NoInit };
enum EInPlace { InPlace };
enum EConstEval { ConstEval };

// ── Checks ───────────────────────────────────────────────────────────────
namespace UE::Stub
{
	template<typename T> T Ret() { return T(); }
	template<> inline void Ret<void>() {}
	bool Eval(bool bValue);
	template<typename T> std::add_rvalue_reference_t<T> Make();
}
#define UE_STUB_RETURN(...) return ::UE::Stub::RetAny<__VA_ARGS__>();
namespace UE::Stub { template<typename T> T RetAny(); }

#define check(expr) do { if (UNLIKELY(!(expr))) { ::UE::Stub::Eval(false); } } while (0)
#define checkSlow(expr) check(expr)
#define checkCode(Code) do { Code; } while (0)
#define checkNoEntry() do { } while (0)
#define checkNoRecursion() do { } while (0)
#define unimplemented() do { } while (0)
#define verify(expr) check(expr)
#define checkf(expr, format, ...) do { if (UNLIKELY(!(expr))) { ::UE::Stub::Logf(format, ##__VA_ARGS__); } } while (0)
#define verifyf(expr, format, ...) checkf(expr, format, ##__VA_ARGS__)
#define ensure(expr) (LIKELY(!!(expr)) || ::UE::Stub::Eval(false))
#define ensureAlways(expr) ensure(expr)
#define ensureMsgf(expr, format, ...) (LIKELY(!!(expr)) || ::UE::Stub::Logf(format, ##__VA_ARGS__))
#define ensureAlwaysMsgf(expr, format, ...) ensureMsgf(expr, format, ##__VA_ARGS__)
#define UE_DEBUG_BREAK() ((void)0)

namespace UE::Stub { template<typename T, uint32 N> char (&ArrayCountHelper(const T (&)[N]))[N + 1]; }
#define UE_ARRAY_COUNT(array) (sizeof(::UE::Stub::ArrayCountHelper(array)) - 1)

// ── Numbers ──────────────────────────────────────────────────────────────
#define MIN_uint8  ((uint8)0x00)
#define MIN_uint16 ((uint16)0x0000)
#define MIN_uint32 ((uint32)0x00000000)
#define MIN_uint64 ((uint64)0x0000000000000000)
#define MIN_int8   ((int8)-128)
#define MIN_int16  ((int16)-32768)
#define MIN_int32  ((int32)0x80000000)
#define MIN_int64  ((int64)0x8000000000000000)
#define MAX_uint8  ((uint8)0xff)
#define MAX_uint16 ((uint16)0xffff)
#define MAX_uint32 ((uint32)0xffffffff)
#define MAX_uint64 ((uint64)0xffffffffffffffff)
#define MAX_int8   ((int8)0x7f)
#define MAX_int16  ((int16)0x7fff)
#define MAX_int32  ((int32)0x7fffffff)
#define MAX_int64  ((int64)0x7fffffffffffffff)
#define MIN_flt    (1.175494351e-38F)
#define MAX_flt    (3.402823466e+38F)
#define MIN_FLT    MIN_flt
#define MAX_FLT    MAX_flt
#define MIN_dbl    (2.2250738585072014e-308)
#define MAX_dbl    (1.7976931348623158e+308)
#define MAX_DBL    MAX_dbl

#define UE_PI                (3.1415926535897932f)
#define UE_SMALL_NUMBER      (1.e-8f)
#define UE_KINDA_SMALL_NUMBER (1.e-4f)
#define UE_BIG_NUMBER        (3.4e+38f)
#define UE_EULERS_NUMBER     (2.71828182845904523536f)
#define UE_INV_PI            (0.31830988618f)
#define UE_HALF_PI           (1.57079632679f)
#define UE_TWO_PI            (6.28318530718f)
#define UE_PI_SQUARED        (9.86960440108f)
#define UE_SQRT_2            (1.4142135623730950488016887242097f)
#define UE_SQRT_3            (1.7320508075688772935274463415059f)
#define UE_GOLDEN_RATIO      (1.6180339887498948482045868343656381f)
#define UE_DOUBLE_PI         (3.141592653589793238462643383279502884197169399)
#define UE_DOUBLE_SMALL_NUMBER (1.e-8)
#define UE_DOUBLE_KINDA_SMALL_NUMBER (1.e-4)
#define UE_DOUBLE_TWO_PI     (6.283185307179586476925286766559)
#define UE_DOUBLE_HALF_PI    (1.57079632679489661923)
#define PI                 UE_PI
#define SMALL_NUMBER       UE_SMALL_NUMBER
#define KINDA_SMALL_NUMBER UE_KINDA_SMALL_NUMBER
#define BIG_NUMBER         UE_BIG_NUMBER
#define EULERS_NUMBER      UE_EULERS_NUMBER
#define INV_PI             UE_INV_PI
#define HALF_PI            UE_HALF_PI
#define TWO_PI             UE_TWO_PI
#define DOUBLE_PI          UE_DOUBLE_PI
#define WORLD_MAX          UE_FLOAT_HUGE_DISTANCE
#define HALF_WORLD_MAX     (UE_OLD_HALF_WORLD_MAX)
#define UE_LARGE_WORLD_MAX 8796093022208.0
#define UE_OLD_WORLD_MAX   2097152.0
#define UE_OLD_HALF_WORLD_MAX (UE_OLD_WORLD_MAX * 0.5)
#define UE_LARGE_HALF_WORLD_MAX (UE_LARGE_WORLD_MAX * 0.5)
#define UE_FLOAT_HUGE_DISTANCE UE_LARGE_WORLD_MAX
#define THRESH_NORMALS_ARE_PARALLEL (0.999845f)
#define THRESH_POINT_ON_PLANE (0.10f)
#define THRESH_VECTOR_NORMALIZED (0.01f)

#define ENUM_CLASS_FLAGS(Enum) \
	inline           Enum& operator|=(Enum& Lhs, Enum Rhs) { return Lhs = (Enum)((__underlying_type(Enum))Lhs | (__underlying_type(Enum))Rhs); } \
	inline           Enum& operator&=(Enum& Lhs, Enum Rhs) { return Lhs = (Enum)((__underlying_type(Enum))Lhs & (__underlying_type(Enum))Rhs); } \
	inline           Enum& operator^=(Enum& Lhs, Enum Rhs) { return Lhs = (Enum)((__underlying_type(Enum))Lhs ^ (__underlying_type(Enum))Rhs); } \
	inline constexpr Enum  operator| (Enum  Lhs, Enum Rhs) { return (Enum)((__underlying_type(Enum))Lhs | (__underlying_type(Enum))Rhs); } \
	inline constexpr Enum  operator& (Enum  Lhs, Enum Rhs) { return (Enum)((__underlying_type(Enum))Lhs & (__underlying_type(Enum))Rhs); } \
	inline constexpr Enum  operator^ (Enum  Lhs, Enum Rhs) { return (Enum)((__underlying_type(Enum))Lhs ^ (__underlying_type(Enum))Rhs); } \
	inline constexpr bool  operator! (Enum  E)             { return !(__underlying_type(Enum))E; } \
	inline constexpr Enum  operator~ (Enum  E)             { return (Enum)~(__underlying_type(Enum))E; }
template<typename Enum> constexpr bool EnumHasAllFlags(Enum Flags, Enum Contains) { return ((__underlying_type(Enum))Flags & (__underlying_type(Enum))Contains) == (__underlying_type(Enum))Contains; }
template<typename Enum> constexpr bool EnumHasAnyFlags(Enum Flags, Enum Contains) { return ((__underlying_type(Enum))Flags & (__underlying_type(Enum))Contains) != 0; }
template<typename Enum> void EnumAddFlags(Enum& Flags, Enum FlagsToAdd) { Flags |= FlagsToAdd; }
template<typename Enum> void EnumRemoveFlags(Enum& Flags, Enum FlagsToRemove) { Flags &= ~FlagsToRemove; }

// ── Traits and moves ─────────────────────────────────────────────────────
template<typename T> struct TRemoveReference { typedef std::remove_reference_t<T> Type; };
template<typename T> struct TRemoveConst { typedef std::remove_const_t<T> Type; };
template<typename T> struct TRemoveCV { typedef std::remove_cv_t<T> Type; };
template<typename T> struct TRemovePointer { typedef std::remove_pointer_t<T> Type; };
template<typename T> struct TDecay { typedef std::decay_t<T> Type; };
template<typename T> struct TIsEnum { enum { Value = std::is_enum_v<T> }; };
template<typename T> struct TIsEnumClass { enum { Value = std::is_enum_v<T> && !std::is_convertible_v<T, int> }; };
template<typename T> struct TIsPointer { enum { Value = std::is_pointer_v<T> }; };
template<typename T> struct TIsArithmetic { enum { Value = std::is_arithmetic_v<T> }; };
template<typename T> struct TIsFloatingPoint { enum { Value = std::is_floating_point_v<T> }; };
template<typename T> struct TIsIntegral { enum { Value = std::is_integral_v<T> }; };
template<typename A, typename B> struct TIsSame { enum { Value = std::is_same_v<A, B> }; };
template<typename D, typename B> struct TIsDerivedFrom { enum { Value = std::is_base_of_v<B, D>, IsDerived = Value }; };
template<typename D, typename B> struct TPointerIsConvertibleFromTo { enum { Value = std::is_convertible_v<D*, B*> }; };
template<bool P, typename R = void> struct TEnableIf : std::enable_if<P, R> {};
template<bool P, typename R> struct TEnableIf_Stub {};
template<bool P, typename A, typename B> struct TChooseClass { typedef std::conditional_t<P, A, B> Result; };
template<typename T> struct TIdentity { typedef T Type; };
template<typename T> struct TTypeTraits { typedef const T& ConstInitType; typedef const T& ConstPointerType; typedef const T& ConstReference; };
template<typename T> struct TIsUEnumClass { enum { Value = false }; };
template<typename T> struct TIsPODType { enum { Value = std::is_trivially_copyable_v<T> }; };
template<typename T> struct TIsZeroConstructType { enum { Value = std::is_arithmetic_v<T> || std::is_pointer_v<T> }; };
template<typename T> struct TIsContiguousContainer { enum { Value = false }; };
template<typename T, T Val> struct TIntegralConstant { static constexpr T Value = Val; };
template<typename T> struct TNumericLimits
{
	static constexpr T Min() { return std::is_floating_point_v<T> ? std::numeric_limits<T>::min() : std::numeric_limits<T>::min(); }
	static constexpr T Max() { return std::numeric_limits<T>::max(); }
	static constexpr T Lowest() { return std::numeric_limits<T>::lowest(); }
};
template<typename T> std::add_rvalue_reference_t<T> DeclVal() noexcept;

template<typename T> constexpr std::remove_reference_t<T>&& MoveTemp(T&& Obj)
{
	// The real one refuses const objects and rvalues.
	static_assert(std::is_lvalue_reference_v<T>, "MoveTemp called on an rvalue");
	static_assert(!std::is_const_v<std::remove_reference_t<T>>, "MoveTemp called on a const object");
	return static_cast<std::remove_reference_t<T>&&>(Obj);
}
template<typename T> constexpr std::remove_reference_t<T>&& MoveTempIfPossible(T&& Obj) { return static_cast<std::remove_reference_t<T>&&>(Obj); }
template<typename T> constexpr T&& Forward(std::remove_reference_t<T>& Obj) { return static_cast<T&&>(Obj); }
template<typename T> constexpr T&& Forward(std::remove_reference_t<T>&& Obj) { return static_cast<T&&>(Obj); }
template<typename T> constexpr void Swap(T& A, T& B) { T Temp = static_cast<T&&>(A); A = static_cast<T&&>(B); B = static_cast<T&&>(Temp); }
template<typename T> void Exchange(T& A, T& B) { Swap(A, B); }
template<typename T> T CopyTemp(const T& Val) { return Val; }
template<typename T> constexpr T* AddressOf(T& Obj) { return &Obj; }
template<typename T> constexpr T ImplicitConv(std::type_identity_t<T> Obj) { return Obj; }

template<typename A, typename... B> struct TOr { enum { Value = A::Value || (B::Value || ...) }; };
template<typename A, typename... B> struct TAnd { enum { Value = A::Value && (B::Value && ...) }; };
template<typename A> struct TNot { enum { Value = !A::Value }; };

template<typename EnumType> constexpr __underlying_type(EnumType) ToUnderlying(EnumType E) { return (__underlying_type(EnumType))E; }

template<typename T>
struct TGuardValue
{
	TGuardValue(T& ReferenceValue, const T& NewValue) : RefValue(ReferenceValue), OriginalValue(ReferenceValue) { RefValue = NewValue; }
	~TGuardValue() { RefValue = OriginalValue; }
	TGuardValue(const TGuardValue&) = delete;
	const T& operator*() const { return OriginalValue; }
private:
	T& RefValue; T OriginalValue;
};
template<typename T> TGuardValue(T&, const T&) -> TGuardValue<T>;
template<typename F> struct TScopeGuard { TScopeGuard(F&& InFunc); ~TScopeGuard(); };
struct FScopeGuardSyntaxSupport { template<typename F> TScopeGuard<F> operator+(F&& InFunc) { return TScopeGuard<F>((F&&)InFunc); } };
#define ON_SCOPE_EXIT const auto ANONYMOUS_VARIABLE(ScopeGuard_) = ::FScopeGuardSyntaxSupport() + [&]()

class FNoncopyable
{
protected:
	FNoncopyable() {}
	~FNoncopyable() {}
private:
	FNoncopyable(const FNoncopyable&);
	FNoncopyable& operator=(const FNoncopyable&);
};
