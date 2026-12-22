// Containers, smart pointers, functions, optionals, tuples.
#pragma once
#include "UEStub.h"

class FString;
class FName;
class FArchive;

enum class EAllowShrinking : uint8 { No, Yes, Default = Yes };

// ── Hashing ──────────────────────────────────────────────────────────────
constexpr uint32 HashCombine(uint32 A, uint32 C) { return A ^ C; }
constexpr uint32 HashCombineFast(uint32 A, uint32 B) { return A ^ B; }
constexpr uint32 PointerHash(const void* Key) { return 0; }
uint32 PointerHash(const void* Key, uint32 C);
template<typename T, std::enable_if_t<std::is_arithmetic_v<T>, int> = 0> constexpr uint32 GetTypeHash(T Value) { return (uint32)Value; }
template<typename T, std::enable_if_t<std::is_enum_v<T>, int> = 0> constexpr uint32 GetTypeHash(T Value) { return (uint32)(__underlying_type(T))Value; }
template<typename T> uint32 GetTypeHash(T* Value);
template<typename T> constexpr uint32 GetTypeHashHelper(const T& V) { return GetTypeHash(V); }

// ── Allocators ───────────────────────────────────────────────────────────
template<int IndexSize> struct TSizedDefaultAllocator { typedef int32 SizeType; };
template<> struct TSizedDefaultAllocator<64> { typedef int64 SizeType; };
typedef TSizedDefaultAllocator<32> FHeapAllocator;
typedef TSizedDefaultAllocator<32> FDefaultAllocator;
typedef TSizedDefaultAllocator<64> FDefaultAllocator64;
template<uint32 NumInlineElements, typename SecondaryAllocator = FDefaultAllocator> struct TInlineAllocator { typedef int32 SizeType; };
template<uint32 NumInlineElements> struct TFixedAllocator { typedef int32 SizeType; };
template<uint32 Alignment = 16> struct TAlignedHeapAllocator { typedef int32 SizeType; };
struct FDefaultSetAllocator {};
template<uint32 N, typename Secondary = FDefaultSetAllocator> struct TInlineSetAllocator {};

template<typename T = void> struct TLess { constexpr bool operator()(const T& A, const T& B) const { return A < B; } };
template<> struct TLess<void> { template<typename T, typename U> constexpr bool operator()(T&& A, U&& B) const { return A < B; } };
template<typename T = void> struct TGreater { constexpr bool operator()(const T& A, const T& B) const { return B < A; } };
template<> struct TGreater<void> { template<typename T, typename U> constexpr bool operator()(T&& A, U&& B) const { return B < A; } };

template<typename T> struct TObjectPtr;
namespace UE::Stub
{
	// TArray::Sort hands its predicate dereferenced elements when the array holds pointers.
	template<typename T> struct TSortArg { typedef T& Type; };
	template<typename T> struct TSortArg<T*> { typedef T& Type; };
	template<typename T> struct TSortArg<TObjectPtr<T>> { typedef T& Type; };
	// The engine lets TArray<TObjectPtr<T>> and TArray<T*> convert (TContainerElementTypeCompatibility).
	template<typename T> struct TRawElement { static constexpr bool bObjectPtr = false; typedef T Type; };
	template<typename T> struct TRawElement<TObjectPtr<T>> { static constexpr bool bObjectPtr = true; typedef T* Type; };
	template<typename T> T DeclValUnsafe();
	template<typename T, typename P> void CheckSort(const P& Predicate)
	{
		if (false) { bool bLess = Predicate(DeclValUnsafe<typename TSortArg<T>::Type>(), DeclValUnsafe<typename TSortArg<T>::Type>()); (void)bLess; }
	}
	template<typename T, typename K> void CheckEquals() { if (false) { bool b = DeclValUnsafe<const T&>() == DeclValUnsafe<const K&>(); (void)b; } }
	template<typename T> void CheckHash() { if (false) { uint32 H = GetTypeHash(DeclValUnsafe<const T&>()); (void)H; CheckEquals<T, T>(); } }
	template<typename T, typename P> void CheckPredicate(const P& Predicate) { if (false) { bool b = Predicate(DeclValUnsafe<T&>()) ? true : false; (void)b; } }
}

template<typename InElementType, typename InSizeType = int32> class TArrayView;

template<typename InElementType, typename InAllocator = FDefaultAllocator>
class TArray
{
public:
	typedef InElementType ElementType;
	typedef InAllocator Allocator;
	typedef typename InAllocator::SizeType SizeType;

	TArray();
	TArray(const ElementType* Ptr, SizeType Count);
	TArray(std::initializer_list<InElementType> InitList);
	template<typename OtherElementType, typename OtherAllocator, std::enable_if_t<std::is_convertible_v<const OtherElementType&, ElementType> && std::is_same_v<OtherElementType, ElementType>, int> = 0>
	explicit TArray(const TArray<OtherElementType, OtherAllocator>& Other);
	template<typename OtherElementType, typename OtherSizeType, std::enable_if_t<std::is_convertible_v<const OtherElementType&, ElementType>, int> = 0>
	explicit TArray(const TArrayView<OtherElementType, OtherSizeType>& Other);
	TArray(const TArray& Other);
	TArray(TArray&& Other);
	~TArray();
	template<typename A = InElementType, std::enable_if_t<UE::Stub::TRawElement<A>::bObjectPtr, int> = 0> TArray(const TArray<typename UE::Stub::TRawElement<A>::Type, InAllocator>& Other);
	template<typename A = InElementType, std::enable_if_t<UE::Stub::TRawElement<A>::bObjectPtr, int> = 0> TArray& operator=(const TArray<typename UE::Stub::TRawElement<A>::Type, InAllocator>& Other);
	template<typename A = InElementType, std::enable_if_t<UE::Stub::TRawElement<A>::bObjectPtr, int> = 0> operator TArray<typename UE::Stub::TRawElement<A>::Type, InAllocator>&();
	template<typename A = InElementType, std::enable_if_t<UE::Stub::TRawElement<A>::bObjectPtr, int> = 0> operator const TArray<typename UE::Stub::TRawElement<A>::Type, InAllocator>&() const;
	TArray& operator=(std::initializer_list<InElementType> InitList);
	template<typename OtherAllocator, std::enable_if_t<!std::is_same_v<OtherAllocator, InAllocator>, int> = 0> TArray& operator=(const TArray<ElementType, OtherAllocator>& Other);
	TArray& operator=(const TArray& Other);
	TArray& operator=(TArray&& Other);

	ElementType* GetData() UE_LIFETIMEBOUND;
	const ElementType* GetData() const;
	uint32 GetTypeSize() const;
	SIZE_T GetAllocatedSize() const;
	SizeType GetSlack() const;
	void CheckInvariants() const;
	bool IsValidIndex(SizeType Index) const;
	bool IsEmpty() const;
	SizeType Num() const;
	SIZE_T NumBytes() const;
	SizeType Max() const;
	ElementType& operator[](SizeType Index);
	const ElementType& operator[](SizeType Index) const;
	ElementType Pop(EAllowShrinking AllowShrinking = EAllowShrinking::Default);
	void Push(ElementType&& Item);
	void Push(const ElementType& Item);
	ElementType& Top();
	const ElementType& Top() const;
	ElementType& Last(SizeType IndexFromTheEnd = 0);
	const ElementType& Last(SizeType IndexFromTheEnd = 0) const;
	void Shrink();
	bool Find(const ElementType& Item, SizeType& Index) const { UE::Stub::CheckEquals<ElementType, ElementType>(); return false; }
	SizeType Find(const ElementType& Item) const { UE::Stub::CheckEquals<ElementType, ElementType>(); return 0; }
	bool FindLast(const ElementType& Item, SizeType& Index) const { UE::Stub::CheckEquals<ElementType, ElementType>(); return false; }
	SizeType FindLast(const ElementType& Item) const { UE::Stub::CheckEquals<ElementType, ElementType>(); return 0; }
	template<typename Predicate> SizeType FindLastByPredicate(Predicate Pred, SizeType Count) const { UE::Stub::CheckPredicate<const ElementType>(Pred); return 0; }
	template<typename Predicate> SizeType FindLastByPredicate(Predicate Pred) const { UE::Stub::CheckPredicate<const ElementType>(Pred); return 0; }
	template<typename KeyType> SizeType IndexOfByKey(const KeyType& Key) const { UE::Stub::CheckEquals<ElementType, KeyType>(); return 0; }
	template<typename Predicate> SizeType IndexOfByPredicate(Predicate Pred) const { UE::Stub::CheckPredicate<const ElementType>(Pred); return 0; }
	template<typename KeyType> const ElementType* FindByKey(const KeyType& Key) const { UE::Stub::CheckEquals<ElementType, KeyType>(); return nullptr; }
	template<typename KeyType> ElementType* FindByKey(const KeyType& Key) { UE::Stub::CheckEquals<ElementType, KeyType>(); return nullptr; }
	template<typename Predicate> const ElementType* FindByPredicate(Predicate Pred) const { UE::Stub::CheckPredicate<const ElementType>(Pred); return nullptr; }
	template<typename Predicate> ElementType* FindByPredicate(Predicate Pred) { UE::Stub::CheckPredicate<ElementType>(Pred); return nullptr; }
	template<typename Predicate> TArray<ElementType> FilterByPredicate(Predicate Pred) const { UE::Stub::CheckPredicate<const ElementType>(Pred); return {}; }
	template<typename ComparisonType> bool Contains(const ComparisonType& Item) const { UE::Stub::CheckEquals<ElementType, ComparisonType>(); return false; }
	template<typename Predicate> bool ContainsByPredicate(Predicate Pred) const { UE::Stub::CheckPredicate<const ElementType>(Pred); return false; }
	bool operator==(const TArray& OtherArray) const { UE::Stub::CheckEquals<ElementType, ElementType>(); return false; }

	SizeType AddUninitialized(SizeType Count = 1);
	void InsertZeroed(SizeType Index, SizeType Count = 1);
	ElementType& InsertZeroed_GetRef(SizeType Index);
	void InsertDefaulted(SizeType Index, SizeType Count = 1);
	ElementType& InsertDefaulted_GetRef(SizeType Index);
	SizeType Insert(std::initializer_list<ElementType> InitList, const SizeType InIndex);
	template<typename OtherAllocator> SizeType Insert(const TArray<ElementType, OtherAllocator>& Items, const SizeType InIndex);
	SizeType Insert(const ElementType* Ptr, SizeType Count, SizeType Index);
	SizeType Insert(ElementType&& Item, SizeType Index);
	SizeType Insert(const ElementType& Item, SizeType Index);
	void RemoveAt(SizeType Index, EAllowShrinking AllowShrinking = EAllowShrinking::Default);
	void RemoveAt(SizeType Index, SizeType Count, EAllowShrinking AllowShrinking = EAllowShrinking::Default);
	[[deprecated("use EAllowShrinking")]] void RemoveAt(SizeType Index, SizeType Count, bool bAllowShrinking);
	void RemoveAtSwap(SizeType Index, EAllowShrinking AllowShrinking = EAllowShrinking::Default);
	void RemoveAtSwap(SizeType Index, SizeType Count, EAllowShrinking AllowShrinking = EAllowShrinking::Default);
	[[deprecated("use EAllowShrinking")]] void RemoveAtSwap(SizeType Index, SizeType Count, bool bAllowShrinking);
	void Reset(SizeType NewSize = 0);
	void Empty(SizeType Slack = 0);
	void SetNum(SizeType NewNum, EAllowShrinking AllowShrinking = EAllowShrinking::Default) { if (false) { ElementType Default{}; (void)Default; } }
	[[deprecated("use EAllowShrinking")]] void SetNum(SizeType NewNum, bool bAllowShrinking);
	void SetNumZeroed(SizeType NewNum, EAllowShrinking AllowShrinking = EAllowShrinking::Default);
	void SetNumUninitialized(SizeType NewNum, EAllowShrinking AllowShrinking = EAllowShrinking::Default);
	template<typename OtherElementType, typename OtherAllocator> void Append(const TArray<OtherElementType, OtherAllocator>& Source) { if (false) { ElementType E(*Source.GetData()); (void)E; } }
	template<typename OtherElementType, typename OtherAllocator> void Append(TArray<OtherElementType, OtherAllocator>&& Source) { if (false) { ElementType E(*Source.GetData()); (void)E; } }
	template<typename OtherElementType, typename OtherSizeType> void Append(const TArrayView<OtherElementType, OtherSizeType>& Source) { if (false) { ElementType E(*Source.GetData()); (void)E; } }
	void Append(const ElementType* Ptr, SizeType Count);
	void Append(std::initializer_list<ElementType> InitList);
	template<typename Other> TArray& operator+=(const Other& InOther) { Append(InOther); return *this; }
	TArray& operator+=(std::initializer_list<ElementType> InitList);
	template<typename... ArgsType> SizeType Emplace(ArgsType&&... Args) { if (false) { ElementType E((ArgsType&&)Args...); (void)E; } return 0; }
	template<typename... ArgsType> ElementType& Emplace_GetRef(ArgsType&&... Args) { if (false) { ElementType E((ArgsType&&)Args...); (void)E; } return *GetData(); }
	template<typename... ArgsType> void EmplaceAt(SizeType Index, ArgsType&&... Args) { if (false) { ElementType E((ArgsType&&)Args...); (void)E; } }
	SizeType Add(ElementType&& Item);
	SizeType Add(const ElementType& Item);
	ElementType& Add_GetRef(ElementType&& Item);
	ElementType& Add_GetRef(const ElementType& Item);
	SizeType AddZeroed(SizeType Count = 1);
	ElementType& AddZeroed_GetRef();
	SizeType AddDefaulted(SizeType Count = 1);
	ElementType& AddDefaulted_GetRef();
	SizeType AddUnique(ElementType&& Item) { UE::Stub::CheckEquals<ElementType, ElementType>(); return 0; }
	SizeType AddUnique(const ElementType& Item) { UE::Stub::CheckEquals<ElementType, ElementType>(); return 0; }
	void Reserve(SizeType Number);
	void Init(const ElementType& Element, SizeType Number);
	SizeType RemoveSingle(const ElementType& Item) { UE::Stub::CheckEquals<ElementType, ElementType>(); return 0; }
	SizeType Remove(const ElementType& Item) { UE::Stub::CheckEquals<ElementType, ElementType>(); return 0; }
	template<class PREDICATE_CLASS> SizeType RemoveAll(const PREDICATE_CLASS& Predicate) { UE::Stub::CheckPredicate<ElementType>(Predicate); return 0; }
	template<class PREDICATE_CLASS> SizeType RemoveAllSwap(const PREDICATE_CLASS& Predicate, EAllowShrinking AllowShrinking = EAllowShrinking::Default) { UE::Stub::CheckPredicate<ElementType>(Predicate); return 0; }
	SizeType RemoveSingleSwap(const ElementType& Item, EAllowShrinking AllowShrinking = EAllowShrinking::Default);
	SizeType RemoveSwap(const ElementType& Item, EAllowShrinking AllowShrinking = EAllowShrinking::Default);
	void SwapMemory(SizeType FirstIndexToSwap, SizeType SecondIndexToSwap);
	void Swap(SizeType FirstIndexToSwap, SizeType SecondIndexToSwap);

	template<typename ArrayType, typename ItemType> struct TIter
	{
		ItemType& operator*() const; ItemType* operator->() const; TIter& operator++(); TIter& operator--(); explicit operator bool() const; bool operator!() const;
		SizeType GetIndex() const; void Reset(); void RemoveCurrent(); void RemoveCurrentSwap();
	};
	typedef TIter<TArray, ElementType> TIterator;
	typedef TIter<const TArray, const ElementType> TConstIterator;
	TIterator CreateIterator();
	TConstIterator CreateConstIterator() const;
	ElementType* begin(); const ElementType* begin() const; ElementType* end(); const ElementType* end() const;

	void Sort() { UE::Stub::CheckSort<ElementType>(TLess<>()); }
	template<class PREDICATE_CLASS> void Sort(const PREDICATE_CLASS& Predicate) { UE::Stub::CheckSort<ElementType>(Predicate); }
	void StableSort() { UE::Stub::CheckSort<ElementType>(TLess<>()); }
	template<class PREDICATE_CLASS> void StableSort(const PREDICATE_CLASS& Predicate) { UE::Stub::CheckSort<ElementType>(Predicate); }
	void Heapify() { UE::Stub::CheckSort<ElementType>(TLess<>()); }
	template<class PREDICATE_CLASS> void Heapify(const PREDICATE_CLASS& Predicate) { UE::Stub::CheckSort<ElementType>(Predicate); }
	template<class PREDICATE_CLASS> SizeType HeapPush(ElementType&& InItem, const PREDICATE_CLASS& Predicate) { UE::Stub::CheckSort<ElementType>(Predicate); return 0; }
	template<class PREDICATE_CLASS> SizeType HeapPush(const ElementType& InItem, const PREDICATE_CLASS& Predicate) { UE::Stub::CheckSort<ElementType>(Predicate); return 0; }
	SizeType HeapPush(const ElementType& InItem);
	template<class PREDICATE_CLASS> void HeapPop(ElementType& OutItem, const PREDICATE_CLASS& Predicate, EAllowShrinking AllowShrinking = EAllowShrinking::Default) { UE::Stub::CheckSort<ElementType>(Predicate); }
	void HeapPop(ElementType& OutItem, EAllowShrinking AllowShrinking = EAllowShrinking::Default);
	void HeapPopDiscard(EAllowShrinking AllowShrinking = EAllowShrinking::Default);
	const ElementType& HeapTop() const;
	ElementType& HeapTop();
};
template<typename T> using TArray64 = TArray<T, FDefaultAllocator64>;
template<typename T, typename A> struct TIsContiguousContainer<TArray<T, A>> { enum { Value = true }; };
template<typename T, typename A> uint32 GetTypeHash(const TArray<T, A>& V) { return GetTypeHash(*V.GetData()); }
template<typename T, typename A> FArchive& operator<<(FArchive& Ar, TArray<T, A>& V);

template<typename InElementType, typename InSizeType>
class TArrayView
{
public:
	typedef InElementType ElementType;
	typedef InSizeType SizeType;
	TArrayView();
	template<typename OtherType, typename OtherAllocator, std::enable_if_t<std::is_convertible_v<OtherType(*)[], InElementType(*)[]>, int> = 0> TArrayView(TArray<OtherType, OtherAllocator>& Other);
	template<typename OtherType, typename OtherAllocator, std::enable_if_t<std::is_convertible_v<const OtherType(*)[], InElementType(*)[]>, int> = 0> TArrayView(const TArray<OtherType, OtherAllocator>& Other);
	template<typename OtherType, std::enable_if_t<!std::is_same_v<OtherType, InElementType> && std::is_convertible_v<OtherType(*)[], InElementType(*)[]>, int> = 0> TArrayView(const TArrayView<OtherType, InSizeType>& Other);
	template<typename OtherType, size_t N, std::enable_if_t<std::is_convertible_v<OtherType(*)[], InElementType(*)[]>, int> = 0> TArrayView(OtherType (&Other)[N]);
	TArrayView(InElementType* InData, InSizeType InCount);
	TArrayView(std::initializer_list<std::remove_const_t<InElementType>> List);
	ElementType* GetData() const;
	bool IsValidIndex(SizeType Index) const;
	bool IsEmpty() const;
	SizeType Num() const;
	ElementType& operator[](SizeType Index) const;
	ElementType& Last(SizeType IndexFromTheEnd = 0) const;
	TArrayView Slice(SizeType Index, SizeType InNum) const;
	TArrayView Left(SizeType Count) const; TArrayView Right(SizeType Count) const; TArrayView Mid(SizeType Index, SizeType Count = 0) const;
	template<typename ComparisonType> bool Contains(const ComparisonType& Item) const { UE::Stub::CheckEquals<ElementType, ComparisonType>(); return false; }
	template<typename Predicate> bool ContainsByPredicate(Predicate Pred) const { UE::Stub::CheckPredicate<ElementType>(Pred); return false; }
	template<typename Predicate> ElementType* FindByPredicate(Predicate Pred) const { UE::Stub::CheckPredicate<ElementType>(Pred); return nullptr; }
	template<typename Predicate> SizeType IndexOfByPredicate(Predicate Pred) const { UE::Stub::CheckPredicate<ElementType>(Pred); return 0; }
	SizeType Find(const ElementType& Item) const;
	template<class P> void Sort(const P& Predicate) { UE::Stub::CheckSort<ElementType>(Predicate); }
	ElementType* begin() const; ElementType* end() const;
};
template<typename T> using TConstArrayView = TArrayView<const T>;
template<typename T, typename A> TArrayView<T> MakeArrayView(TArray<T, A>& Other);
template<typename T, typename A> TArrayView<const T> MakeArrayView(const TArray<T, A>& Other);
template<typename T, size_t N> TArrayView<T> MakeArrayView(T (&Other)[N]);
template<typename T> TArrayView<T> MakeArrayView(T* Pointer, int32 Size);
template<typename T> TArrayView<const T> MakeArrayView(std::initializer_list<T> List);

template<typename InElementType, uint32 NumElements, uint32 Alignment = alignof(InElementType)>
class TStaticArray
{
public:
	TStaticArray(); explicit TStaticArray(const InElementType& Default); TStaticArray(EInPlace, const InElementType& Default);
	InElementType& operator[](uint32 Index); const InElementType& operator[](uint32 Index) const;
	int32 Num() const; const InElementType* GetData() const; InElementType* GetData();
	InElementType* begin(); const InElementType* begin() const; InElementType* end(); const InElementType* end() const;
};

// ── Tuples ───────────────────────────────────────────────────────────────
namespace UE::Stub
{
	template<uint32 N, typename T, typename... R> struct TNth { typedef typename TNth<N - 1, R...>::Type Type; };
	template<typename T, typename... R> struct TNth<0, T, R...> { typedef T Type; };
}
template<typename... Types> struct TTuple
{
	TTuple(); template<typename... A, std::enable_if_t<sizeof...(A) == sizeof...(Types) && (sizeof...(A) > 0), int> = 0> TTuple(A&&... Args);
	template<uint32 Index> auto& Get() { return UE::Stub::DeclValUnsafe<typename UE::Stub::TNth<Index, Types...>::Type&>(); }
	template<uint32 Index> const auto& Get() const { return UE::Stub::DeclValUnsafe<const typename UE::Stub::TNth<Index, Types...>::Type&>(); }
	template<typename T> T& Get(); template<typename T> const T& Get() const;
	bool operator==(const TTuple&) const; bool operator<(const TTuple&) const;
};
template<typename KeyType, typename ValueType> struct TTuple<KeyType, ValueType>
{
	KeyType Key;
	ValueType Value;
	TTuple() = default;
	template<typename K, typename V, std::enable_if_t<std::is_constructible_v<KeyType, K&&> && std::is_constructible_v<ValueType, V&&>, int> = 0> TTuple(K&& InKey, V&& InValue) : Key((K&&)InKey), Value((V&&)InValue) {}
	TTuple(const TTuple&) = default; TTuple(TTuple&&) = default; TTuple& operator=(const TTuple&) = default; TTuple& operator=(TTuple&&) = default;
	template<uint32 Index> auto& Get() { if constexpr (Index == 0) return Key; else return Value; }
	template<uint32 Index> const auto& Get() const { if constexpr (Index == 0) return Key; else return Value; }
	bool operator==(const TTuple& O) const { return Key == O.Key && Value == O.Value; }
	bool operator<(const TTuple& O) const { return Key < O.Key; }
};
template<typename K, typename V> using TPair = TTuple<K, V>;
template<typename K, typename V> uint32 GetTypeHash(const TTuple<K, V>& T) { return HashCombine(GetTypeHash(T.Key), GetTypeHash(T.Value)); }
template<typename... T> TTuple<std::decay_t<T>...> MakeTuple(T&&... Args);
template<typename... T> TTuple<T&...> Tie(T&... Args);

// ── Sets and maps ────────────────────────────────────────────────────────
struct FSetElementId { bool IsValidId() const; int32 AsInteger() const; static FSetElementId FromInteger(int32); };
template<typename T, bool bAllowDuplicate = false> struct DefaultKeyFuncs {};

template<typename InElementType, typename KeyFuncs = DefaultKeyFuncs<InElementType>, typename Allocator = FDefaultSetAllocator>
class TSet
{
public:
	typedef InElementType ElementType;
	typedef const InElementType& KeyInitType;
	TSet() {}
	TSet(const TSet&); TSet(TSet&&);
	explicit TSet(const TArray<ElementType>& InArray);
	explicit TSet(TArray<ElementType>&& InArray);
	TSet(std::initializer_list<ElementType> InitList);
	TSet& operator=(const TSet&); TSet& operator=(TSet&&); TSet& operator=(std::initializer_list<ElementType> InitList);
	void Empty(int32 ExpectedNumElements = 0); void Reset(); void Shrink(); void Compact(); void Reserve(int32 Number);
	int32 Num() const; bool IsEmpty() const; int32 GetMaxIndex() const; bool IsValidId(FSetElementId Id) const;
	ElementType& operator[](FSetElementId Id); const ElementType& operator[](FSetElementId Id) const;
	FSetElementId Add(const ElementType& InElement, bool* bIsAlreadyInSetPtr = nullptr) { UE::Stub::CheckHash<ElementType>(); return {}; }
	FSetElementId Add(ElementType&& InElement, bool* bIsAlreadyInSetPtr = nullptr) { UE::Stub::CheckHash<ElementType>(); return {}; }
	template<typename ArgsType> FSetElementId Emplace(ArgsType&& Args, bool* bIsAlreadyInSetPtr = nullptr) { UE::Stub::CheckHash<ElementType>(); return {}; }
	ElementType& FindOrAdd(const ElementType& InElement, bool* bIsAlreadyInSetPtr = nullptr); ElementType& FindOrAdd(ElementType&& InElement, bool* bIsAlreadyInSetPtr = nullptr);
	void Append(const TArray<ElementType>& InElements); void Append(const TSet& OtherSet); void Append(TSet&& OtherSet); void Append(TArrayView<const ElementType> InElements);
	int32 Remove(KeyInitType Key) { UE::Stub::CheckHash<ElementType>(); return 0; }
	void Remove(FSetElementId ElementId);
	FSetElementId FindId(KeyInitType Key) const;
	ElementType* Find(KeyInitType Key) { UE::Stub::CheckHash<ElementType>(); return nullptr; }
	const ElementType* Find(KeyInitType Key) const { UE::Stub::CheckHash<ElementType>(); return nullptr; }
	bool Contains(KeyInitType Key) const { UE::Stub::CheckHash<ElementType>(); return false; }
	template<typename P> void Sort(const P& Predicate); template<typename P> void StableSort(const P& Predicate);
	bool Includes(const TSet& OtherSet) const;
	TSet Intersect(const TSet& OtherSet) const; TSet Union(const TSet& OtherSet) const; TSet Difference(const TSet& OtherSet) const;
	TArray<ElementType> Array() const;
	bool OrderIndependentCompareEqual(const TSet& Other) const;
	struct TConstIterator { const ElementType& operator*() const; const ElementType* operator->() const; TConstIterator& operator++(); explicit operator bool() const; bool operator!() const; bool operator!=(const TConstIterator&) const; FSetElementId GetId() const; };
	struct TIterator { ElementType& operator*() const; ElementType* operator->() const; TIterator& operator++(); explicit operator bool() const; bool operator!() const; bool operator!=(const TIterator&) const; void RemoveCurrent(); FSetElementId GetId() const; };
	TIterator CreateIterator(); TConstIterator CreateConstIterator() const;
	TConstIterator begin() const; TConstIterator end() const; TIterator begin(); TIterator end();
};

template<typename InKeyType, typename InValueType, typename SetAllocator = FDefaultSetAllocator, typename KeyFuncs = DefaultKeyFuncs<InKeyType>>
class TMap
{
public:
	typedef InKeyType KeyType;
	typedef InValueType ValueType;
	typedef TPair<InKeyType, InValueType> ElementType;
	typedef const InKeyType& KeyConstPointerType;
	TMap() {}
	TMap(const TMap&); TMap(TMap&&);
	TMap(std::initializer_list<TPair<InKeyType, InValueType>> InitList);
	TMap& operator=(const TMap&); TMap& operator=(TMap&&); TMap& operator=(std::initializer_list<TPair<InKeyType, InValueType>> InitList);
	void Empty(int32 ExpectedNumElements = 0); void Reset(); void Shrink(); void Compact(); void Reserve(int32 Number);
	bool IsEmpty() const; int32 Num() const; int32 GetMaxIndex() const;
	template<typename A> int32 GetKeys(TArray<KeyType, A>& OutKeys) const; int32 GetKeys(TSet<KeyType>& OutKeys) const;
	ValueType& Add(const KeyType& InKey, const ValueType& InValue) { UE::Stub::CheckHash<KeyType>(); return *Find(InKey); }
	ValueType& Add(const KeyType& InKey, ValueType&& InValue) { UE::Stub::CheckHash<KeyType>(); return *Find(InKey); }
	ValueType& Add(KeyType&& InKey, const ValueType& InValue) { UE::Stub::CheckHash<KeyType>(); return *Find(InKey); }
	ValueType& Add(KeyType&& InKey, ValueType&& InValue) { UE::Stub::CheckHash<KeyType>(); return *Find(InKey); }
	ValueType& Add(const KeyType& InKey) { UE::Stub::CheckHash<KeyType>(); return *Find(InKey); }
	ValueType& Add(KeyType&& InKey) { UE::Stub::CheckHash<KeyType>(); return *Find(InKey); }
	ValueType& Add(const TTuple<KeyType, ValueType>& InKeyValue); ValueType& Add(TTuple<KeyType, ValueType>&& InKeyValue);
	template<typename InitKeyType = KeyType, typename InitValueType = ValueType> ValueType& Emplace(InitKeyType&& InKey, InitValueType&& InValue) { if (false) { KeyType K((InitKeyType&&)InKey); ValueType V((InitValueType&&)InValue); (void)K; (void)V; } UE::Stub::CheckHash<KeyType>(); return UE::Stub::DeclValUnsafe<ValueType&>(); }
	template<typename InitKeyType = KeyType> ValueType& Emplace(InitKeyType&& InKey) { if (false) { KeyType K((InitKeyType&&)InKey); (void)K; } return UE::Stub::DeclValUnsafe<ValueType&>(); }
	int32 Remove(KeyConstPointerType InKey) { UE::Stub::CheckHash<KeyType>(); return 0; }
	bool RemoveAndCopyValue(KeyConstPointerType Key, ValueType& OutRemovedValue);
	ValueType FindAndRemoveChecked(KeyConstPointerType Key);
	const KeyType* FindKey(const ValueType& Value) const { UE::Stub::CheckEquals<ValueType, ValueType>(); return nullptr; }
	template<typename Predicate> TMap FilterByPredicate(Predicate Pred) const;
	ValueType* Find(KeyConstPointerType Key) { UE::Stub::CheckHash<KeyType>(); return nullptr; }
	const ValueType* Find(KeyConstPointerType Key) const { UE::Stub::CheckHash<KeyType>(); return nullptr; }
	ValueType& FindOrAdd(const KeyType& Key) { UE::Stub::CheckHash<KeyType>(); return *Find(Key); }
	ValueType& FindOrAdd(KeyType&& Key) { UE::Stub::CheckHash<KeyType>(); return *Find(Key); }
	ValueType& FindOrAdd(const KeyType& Key, const ValueType& Value); ValueType& FindOrAdd(const KeyType& Key, ValueType&& Value);
	ValueType& FindOrAdd(KeyType&& Key, const ValueType& Value); ValueType& FindOrAdd(KeyType&& Key, ValueType&& Value);
	const ValueType& FindChecked(KeyConstPointerType Key) const; ValueType& FindChecked(KeyConstPointerType Key);
	ValueType FindRef(KeyConstPointerType Key) const { UE::Stub::CheckHash<KeyType>(); return UE::Stub::DeclValUnsafe<ValueType>(); }
	ValueType FindRef(KeyConstPointerType Key, ValueType DefaultValue) const;
	bool Contains(KeyConstPointerType Key) const { UE::Stub::CheckHash<KeyType>(); return false; }
	template<typename A> void GenerateKeyArray(TArray<KeyType, A>& OutArray) const; template<typename A> void GenerateValueArray(TArray<ValueType, A>& OutArray) const;
	TMap& Append(const TMap& OtherMap); TMap& Append(TMap&& OtherMap);
	const ValueType& operator[](KeyConstPointerType Key) const; ValueType& operator[](KeyConstPointerType Key);
	template<typename P> void KeySort(const P& Predicate) { if (false) { bool b = Predicate(UE::Stub::DeclValUnsafe<typename UE::Stub::TSortArg<KeyType>::Type>(), UE::Stub::DeclValUnsafe<typename UE::Stub::TSortArg<KeyType>::Type>()); (void)b; } }
	template<typename P> void KeyStableSort(const P& Predicate) { KeySort(Predicate); }
	template<typename P> void ValueSort(const P& Predicate) { if (false) { bool b = Predicate(UE::Stub::DeclValUnsafe<typename UE::Stub::TSortArg<ValueType>::Type>(), UE::Stub::DeclValUnsafe<typename UE::Stub::TSortArg<ValueType>::Type>()); (void)b; } }
	template<typename P> void ValueStableSort(const P& Predicate) { ValueSort(Predicate); }
	bool OrderIndependentCompareEqual(const TMap& Other) const;
	struct TIterator { ElementType& operator*() const; ElementType* operator->() const; TIterator& operator++(); explicit operator bool() const; bool operator!() const; bool operator!=(const TIterator&) const; const KeyType& Key() const; ValueType& Value() const; void RemoveCurrent(); };
	struct TConstIterator { const ElementType& operator*() const; const ElementType* operator->() const; TConstIterator& operator++(); explicit operator bool() const; bool operator!() const; bool operator!=(const TConstIterator&) const; const KeyType& Key() const; const ValueType& Value() const; };
	TIterator CreateIterator(); TConstIterator CreateConstIterator() const;
	TIterator begin(); TIterator end(); TConstIterator begin() const; TConstIterator end() const;
};

template<typename KeyType, typename ValueType, typename SetAllocator = FDefaultSetAllocator, typename KeyFuncs = DefaultKeyFuncs<KeyType, true>>
class TMultiMap
{
public:
	typedef TPair<KeyType, ValueType> ElementType;
	TMultiMap(); void Empty(int32 = 0); void Reset(); int32 Num() const; bool Contains(const KeyType& Key) const;
	ValueType& Add(const KeyType& InKey, const ValueType& InValue);
	template<typename A> void MultiFind(const KeyType& InKey, TArray<ValueType, A>& OutValues, bool bMaintainOrder = false) const;
	int32 Remove(const KeyType& InKey); int32 Remove(const KeyType& InKey, const ValueType& InValue);
	const ElementType* begin() const; const ElementType* end() const;
};

template<typename InElementType, typename Allocator = FDefaultAllocator>
class TSparseArray
{
public:
	int32 Add(const InElementType& Element); void RemoveAt(int32 Index, int32 Count = 1); bool IsValidIndex(int32 Index) const; int32 Num() const;
	InElementType& operator[](int32 Index); const InElementType& operator[](int32 Index) const;
};
template<typename Allocator = FDefaultAllocator>
class TBitArray
{
public:
	TBitArray(); explicit TBitArray(bool bValue, int32 InNumBits); void Init(bool bValue, int32 InNumBits); int32 Num() const; int32 Add(const bool Value);
	struct FRef { operator bool() const; FRef& operator=(bool); }; FRef operator[](int32 Index); bool operator[](int32 Index) const;
};

template<typename T> class TQueue { public: bool Enqueue(const T& Item); bool Enqueue(T&& Item); bool Dequeue(T& OutItem); bool IsEmpty() const; bool Peek(T& Out) const; void Empty(); bool Pop(); };
template<typename T> class TDoubleLinkedList;

// ── Optional and variant ─────────────────────────────────────────────────
struct FNullOpt {}; inline constexpr FNullOpt NullOpt{};
template<typename OptionalType> struct TOptional
{
	TOptional(); TOptional(FNullOpt); TOptional(const OptionalType& InValue); TOptional(OptionalType&& InValue); TOptional(const TOptional&); TOptional(TOptional&&);
	template<typename... A> explicit TOptional(EInPlace, A&&... Args);
	TOptional& operator=(const TOptional&); TOptional& operator=(TOptional&&); TOptional& operator=(const OptionalType& InValue); TOptional& operator=(OptionalType&& InValue);
	void Reset(); template<typename... A> OptionalType& Emplace(A&&... Args);
	bool IsSet() const; explicit operator bool() const;
	const OptionalType& GetValue() const; OptionalType& GetValue();
	const OptionalType* operator->() const; OptionalType* operator->(); const OptionalType& operator*() const; OptionalType& operator*();
	const OptionalType& Get(const OptionalType& DefaultValue) const; const OptionalType* GetPtrOrNull() const; OptionalType* GetPtrOrNull();
	friend bool operator==(const TOptional& A, const TOptional& B) { return false; }
};

// ── Shared and unique pointers ───────────────────────────────────────────
enum class ESPMode : uint8 { NotThreadSafe = 0, ThreadSafe = 1 };
template<class ObjectType, ESPMode Mode = ESPMode::ThreadSafe> class TSharedPtr;
template<class ObjectType, ESPMode Mode = ESPMode::ThreadSafe> class TWeakPtr;
template<class ObjectType> struct TStubRawPtrProxy { ObjectType* Object; };

template<class ObjectType, ESPMode Mode = ESPMode::ThreadSafe>
class TSharedRef
{
public:
	typedef ObjectType ElementType;
	template<class OtherType, std::enable_if_t<std::is_convertible_v<OtherType*, ObjectType*>, int> = 0> TSharedRef(TStubRawPtrProxy<OtherType> const& InRawPtrProxy);
	template<class OtherType, std::enable_if_t<std::is_convertible_v<OtherType*, ObjectType*>, int> = 0> explicit TSharedRef(OtherType* InObject);
	template<class OtherType, std::enable_if_t<std::is_convertible_v<OtherType*, ObjectType*>, int> = 0> TSharedRef(TSharedRef<OtherType, Mode> const& InSharedRef);
	TSharedRef(const TSharedRef&); TSharedRef& operator=(const TSharedRef&);
	ObjectType& Get() const; ObjectType& operator*() const; ObjectType* operator->() const; TSharedPtr<ObjectType, Mode> ToSharedPtr() const; TWeakPtr<ObjectType, Mode> ToWeakPtr() const; int32 GetSharedReferenceCount() const; bool IsUnique() const;
	bool operator==(const TSharedRef&) const;
};
template<class ObjectType, ESPMode Mode>
class TSharedPtr
{
public:
	typedef ObjectType ElementType;
	TSharedPtr(TYPE_OF_NULLPTR = nullptr);
	template<class OtherType, std::enable_if_t<std::is_convertible_v<OtherType*, ObjectType*>, int> = 0> explicit TSharedPtr(OtherType* InObject);
	template<class OtherType, std::enable_if_t<std::is_convertible_v<OtherType*, ObjectType*>, int> = 0> TSharedPtr(TStubRawPtrProxy<OtherType> const& InRawPtrProxy);
	template<class OtherType, std::enable_if_t<std::is_convertible_v<OtherType*, ObjectType*>, int> = 0> TSharedPtr(TSharedPtr<OtherType, Mode> const& InSharedPtr);
	template<class OtherType, std::enable_if_t<std::is_convertible_v<OtherType*, ObjectType*>, int> = 0> TSharedPtr(TSharedRef<OtherType, Mode> const& InSharedRef);
	TSharedPtr(const TSharedPtr&); TSharedPtr(TSharedPtr&&); TSharedPtr& operator=(TYPE_OF_NULLPTR); TSharedPtr& operator=(const TSharedPtr&); TSharedPtr& operator=(TSharedPtr&&);
	TSharedRef<ObjectType, Mode> ToSharedRef() const; TWeakPtr<ObjectType, Mode> ToWeakPtr() const;
	ObjectType* Get() const; explicit operator bool() const; bool IsValid() const; ObjectType& operator*() const; ObjectType* operator->() const; void Reset(); int32 GetSharedReferenceCount() const; bool IsUnique() const;
	bool operator==(const TSharedPtr&) const; bool operator==(TYPE_OF_NULLPTR) const;
};
template<class ObjectType, ESPMode Mode>
class TWeakPtr
{
public:
	TWeakPtr(TYPE_OF_NULLPTR = nullptr);
	template<class OtherType, std::enable_if_t<std::is_convertible_v<OtherType*, ObjectType*>, int> = 0> TWeakPtr(TSharedPtr<OtherType, Mode> const& InSharedPtr);
	template<class OtherType, std::enable_if_t<std::is_convertible_v<OtherType*, ObjectType*>, int> = 0> TWeakPtr(TSharedRef<OtherType, Mode> const& InSharedRef);
	template<class OtherType, std::enable_if_t<std::is_convertible_v<OtherType*, ObjectType*>, int> = 0> TWeakPtr(TWeakPtr<OtherType, Mode> const& InWeakPtr);
	TWeakPtr(const TWeakPtr&); TWeakPtr& operator=(const TWeakPtr&);
	TSharedPtr<ObjectType, Mode> Pin() const; bool IsValid() const; void Reset(); bool HasSameObject(const void* InOtherPtr) const;
};
template<class T, ESPMode M> uint32 GetTypeHash(const TSharedPtr<T, M>&); template<class T, ESPMode M> uint32 GetTypeHash(const TSharedRef<T, M>&);
template<class ObjectType, ESPMode Mode = ESPMode::ThreadSafe>
class TSharedFromThis
{
public:
	TSharedRef<ObjectType, Mode> AsShared(); TSharedRef<ObjectType const, Mode> AsShared() const; TWeakPtr<ObjectType, Mode> AsWeak(); bool DoesSharedInstanceExist() const;
protected:
	template<class OtherType> static TSharedRef<OtherType, Mode> SharedThis(OtherType* ThisPtr); template<class OtherType> static TSharedRef<OtherType const, Mode> SharedThis(const OtherType* ThisPtr);
	TSharedFromThis() {} TSharedFromThis(TSharedFromThis const&) {} TSharedFromThis& operator=(TSharedFromThis const&) { return *this; } ~TSharedFromThis() {}
};
template<class ObjectType> TStubRawPtrProxy<ObjectType> MakeShareable(ObjectType* InObject);
template<class ObjectType, class DeleterType> TStubRawPtrProxy<ObjectType> MakeShareable(ObjectType* InObject, DeleterType&& InDeleter);
template<typename InObjectType, ESPMode InMode = ESPMode::ThreadSafe, typename... InArgTypes> TSharedRef<InObjectType, InMode> MakeShared(InArgTypes&&... Args) { if (false) { InObjectType* P = new InObjectType((InArgTypes&&)Args...); (void)P; } return UE::Stub::DeclValUnsafe<TSharedRef<InObjectType, InMode>>(); }
template<class To, class From, ESPMode Mode> TSharedPtr<To, Mode> StaticCastSharedPtr(TSharedPtr<From, Mode> const& InSharedPtr);
template<class To, class From, ESPMode Mode> TSharedRef<To, Mode> StaticCastSharedRef(TSharedRef<From, Mode> const& InSharedRef);
template<class To, class From, ESPMode Mode> TSharedPtr<To, Mode> ConstCastSharedPtr(TSharedPtr<From, Mode> const& InSharedPtr);

template<typename T> struct TDefaultDelete { void operator()(T* Ptr) const { delete Ptr; } };
template<typename T, typename Deleter = TDefaultDelete<T>>
class TUniquePtr
{
public:
	TUniquePtr(); TUniquePtr(TYPE_OF_NULLPTR); template<typename U, std::enable_if_t<std::is_convertible_v<U*, T*>, int> = 0> explicit TUniquePtr(U* InPtr);
	TUniquePtr(TUniquePtr&& Other); template<typename OtherT, typename OtherDeleter, std::enable_if_t<std::is_convertible_v<OtherT*, T*> && !std::is_same_v<OtherT, T>, int> = 0> TUniquePtr(TUniquePtr<OtherT, OtherDeleter>&& Other);
	TUniquePtr(const TUniquePtr&) = delete; TUniquePtr& operator=(const TUniquePtr&) = delete; TUniquePtr& operator=(TUniquePtr&& Other); TUniquePtr& operator=(TYPE_OF_NULLPTR);
	~TUniquePtr() { if (false) { Deleter()(Get()); } }
	bool IsValid() const; explicit operator bool() const; bool operator!() const; T* operator->() const; T& operator*() const; T* Get() const; T* Release(); void Reset(T* InPtr = nullptr);
	bool operator==(TYPE_OF_NULLPTR) const;
};
template<typename T, typename... TArgs> TUniquePtr<T> MakeUnique(TArgs&&... Args) { return TUniquePtr<T>(new T((TArgs&&)Args...)); }
template<typename T> class TRefCountPtr { public: TRefCountPtr(); TRefCountPtr(T*); T* operator->() const; T* GetReference() const; bool IsValid() const; void SafeRelease(); operator T*() const; };

// ── Functions ────────────────────────────────────────────────────────────
template<typename FuncType> class TFunctionRef;
template<typename Ret, typename... ParamTypes> class TFunctionRef<Ret(ParamTypes...)>
{
public:
	template<typename F, std::enable_if_t<!std::is_same_v<std::decay_t<F>, TFunctionRef> && std::is_invocable_r_v<Ret, F&, ParamTypes...>, int> = 0> TFunctionRef(F&& InFunc);
	Ret operator()(ParamTypes... Params) const;
};
template<typename FuncType> class TFunction;
template<typename Ret, typename... ParamTypes> class TFunction<Ret(ParamTypes...)>
{
public:
	TFunction(TYPE_OF_NULLPTR = nullptr);
	template<typename F, std::enable_if_t<!std::is_same_v<std::decay_t<F>, TFunction> && std::is_invocable_r_v<Ret, std::decay_t<F>&, ParamTypes...>, int> = 0> TFunction(F&& InFunc);
	TFunction(const TFunction&); TFunction(TFunction&&); TFunction& operator=(const TFunction&); TFunction& operator=(TFunction&&);
	Ret operator()(ParamTypes... Params) const; explicit operator bool() const; bool IsSet() const; void Reset(); bool operator==(TYPE_OF_NULLPTR) const;
};
template<typename FuncType> class TUniqueFunction;
template<typename Ret, typename... ParamTypes> class TUniqueFunction<Ret(ParamTypes...)>
{
public:
	TUniqueFunction(TYPE_OF_NULLPTR = nullptr);
	template<typename F, std::enable_if_t<!std::is_same_v<std::decay_t<F>, TUniqueFunction> && std::is_invocable_r_v<Ret, std::decay_t<F>&, ParamTypes...>, int> = 0> TUniqueFunction(F&& InFunc);
	TUniqueFunction(TUniqueFunction&&); TUniqueFunction& operator=(TUniqueFunction&&); TUniqueFunction(const TUniqueFunction&) = delete;
	Ret operator()(ParamTypes... Params) const; explicit operator bool() const; bool IsSet() const; void Reset();
};
template<typename Func, typename... A> decltype(auto) Invoke(Func&& F, A&&... Args) { return F((A&&)Args...); }

class FThreadSafeCounter { public: FThreadSafeCounter(); int32 Increment(); int32 Decrement(); int32 GetValue() const; int32 Set(int32); int32 Reset(); };
class FThreadSafeBool { public: FThreadSafeBool(bool = false); operator bool() const; bool AtomicSet(bool); bool operator=(bool); };
class FCriticalSection { public: void Lock(); bool TryLock(); void Unlock(); };
class FScopeLock { public: explicit FScopeLock(FCriticalSection*); ~FScopeLock(); void Unlock(); };
