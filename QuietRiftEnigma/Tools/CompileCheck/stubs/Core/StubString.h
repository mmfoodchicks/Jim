// Strings, names, text, printf-style format checking, logging.
#pragma once
#include "StubContainers.h"

// ── Compile-time format checking, like UE's validated format strings ─────
namespace UE::Stub
{
	enum class EArg { WStr, AStr, Ptr, Int4, Int8, Flt, Bad };
	template<typename T> consteval EArg ArgKind()
	{
		using D = std::decay_t<T>;
		if constexpr (std::is_same_v<D, const TCHAR*> || std::is_same_v<D, TCHAR*>) return EArg::WStr;
		else if constexpr (std::is_same_v<D, const char*> || std::is_same_v<D, char*> || std::is_same_v<D, const UTF8CHAR*>) return EArg::AStr;
		else if constexpr (std::is_pointer_v<D> || std::is_same_v<D, std::nullptr_t>) return EArg::Ptr;
		else if constexpr (std::is_floating_point_v<D>) return EArg::Flt;
		else if constexpr (std::is_enum_v<D>) return std::is_convertible_v<D, int64> ? (sizeof(D) == 8 ? EArg::Int8 : EArg::Int4) : EArg::Bad;
		else if constexpr (std::is_integral_v<D>) return sizeof(D) == 8 ? EArg::Int8 : EArg::Int4;
		else return EArg::Bad;
	}
	// Reaching any of these inside the consteval parser is the error message.
	void Format_has_more_specifiers_than_arguments();
	void Format_has_more_arguments_than_specifiers();
	void Format_s_needs_a_TCHAR_pointer_did_you_forget_the_star();
	void Format_hs_needs_a_char_pointer();
	void Format_d_needs_an_integer();
	void Format_lld_is_64_bit_argument_is_smaller();
	void Format_f_needs_a_float();
	void Format_c_needs_a_character();
	void Format_p_needs_a_pointer();
	void Format_star_width_needs_an_int32();
	void Format_argument_type_cannot_be_formatted();
	void Format_specifier_is_unknown();

	template<typename... Types>
	struct TFormat
	{
		const TCHAR* Text;
		template<size_t N> consteval TFormat(const TCHAR (&Fmt)[N]) : Text(Fmt)
		{
			const EArg Kinds[sizeof...(Types) + 1] = { ArgKind<Types>()..., EArg::Bad };
			const size_t Count = sizeof...(Types);
			for (size_t K = 0; K < Count; ++K) if (Kinds[K] == EArg::Bad) Format_argument_type_cannot_be_formatted();
			size_t Arg = 0;
			auto Next = [&]() -> EArg { if (Arg >= Count) Format_has_more_specifiers_than_arguments(); return Kinds[Arg++]; };
			for (size_t I = 0; I + 1 < N && Fmt[I]; ++I)
			{
				if (Fmt[I] != L'%') continue;
				++I;
				if (Fmt[I] == L'%') continue;
				while (Fmt[I] == L'-' || Fmt[I] == L'+' || Fmt[I] == L' ' || Fmt[I] == L'#' || Fmt[I] == L'0') ++I;
				if (Fmt[I] == L'*') { if (Next() != EArg::Int4) Format_star_width_needs_an_int32(); ++I; }
				while (Fmt[I] >= L'0' && Fmt[I] <= L'9') ++I;
				if (Fmt[I] == L'.')
				{
					++I;
					if (Fmt[I] == L'*') { if (Next() != EArg::Int4) Format_star_width_needs_an_int32(); ++I; }
					while (Fmt[I] >= L'0' && Fmt[I] <= L'9') ++I;
				}
				int Size = 0; bool bH = false, bL = false;
				if (Fmt[I] == L'l' && Fmt[I + 1] == L'l') { Size = 8; I += 2; }
				else if (Fmt[I] == L'I' && Fmt[I + 1] == L'6' && Fmt[I + 2] == L'4') { Size = 8; I += 3; }
				else if (Fmt[I] == L'z') { Size = 8; ++I; }
				else if (Fmt[I] == L'l') { bL = true; ++I; }
				else if (Fmt[I] == L'h') { bH = true; ++I; if (Fmt[I] == L'h') ++I; }
				const TCHAR C = Fmt[I];
				switch (C)
				{
				case L'd': case L'i': case L'u': case L'x': case L'X': case L'o':
				{
					const EArg A = Next();
					if (A != EArg::Int4 && A != EArg::Int8) Format_d_needs_an_integer();
					if (Size == 8 && A != EArg::Int8) Format_lld_is_64_bit_argument_is_smaller();   // the reverse passes: the calibration tree builds "%d" with an int64
					break;
				}
				case L'f': case L'F': case L'e': case L'E': case L'g': case L'G': case L'a': case L'A':
					if (Next() != EArg::Flt) Format_f_needs_a_float();
					break;
				case L's':
				{
					const EArg A = Next();
					if (bH ? A != EArg::AStr : A != EArg::WStr) bH ? Format_hs_needs_a_char_pointer() : Format_s_needs_a_TCHAR_pointer_did_you_forget_the_star();
					break;
				}
				case L'S': if (Next() != EArg::AStr) Format_hs_needs_a_char_pointer(); break;
				case L'c': case L'C': if (Next() != EArg::Int4) Format_c_needs_a_character(); break;
				case L'p': { const EArg A = Next(); if (A != EArg::Ptr && A != EArg::WStr && A != EArg::AStr) Format_p_needs_a_pointer(); break; }
				default: Format_specifier_is_unknown();
				}
			}
			if (Arg != Count) Format_has_more_arguments_than_specifiers();
		}
	};
	template<typename... Types> bool Logf(TFormat<std::type_identity_t<Types>...> Fmt, Types... Args);
}
template<typename... T> using TCheckedFormat = UE::Stub::TFormat<std::type_identity_t<T>...>;

// ── Characters ───────────────────────────────────────────────────────────
struct FCString
{
	static int32 Strlen(const TCHAR*); static int32 Strcmp(const TCHAR*, const TCHAR*); static int32 Stricmp(const TCHAR*, const TCHAR*);
	static int32 Strncmp(const TCHAR*, const TCHAR*, SIZE_T); static int32 Strnicmp(const TCHAR*, const TCHAR*, SIZE_T);
	static const TCHAR* Strstr(const TCHAR*, const TCHAR*); static const TCHAR* Stristr(const TCHAR*, const TCHAR*); static const TCHAR* Strchr(const TCHAR*, TCHAR);
	static int32 Atoi(const TCHAR*); static int64 Atoi64(const TCHAR*); static float Atof(const TCHAR*); static double Atod(const TCHAR*); static bool ToBool(const TCHAR*); static bool IsNumeric(const TCHAR*);
	static TCHAR* Strncpy(TCHAR*, const TCHAR*, SIZE_T); static int32 Strtoi(const TCHAR*, TCHAR**, int32); static int64 Strtoi64(const TCHAR*, TCHAR**, int32); static uint64 Strtoui64(const TCHAR*, TCHAR**, int32);
	template<typename... T> static int32 Snprintf(TCHAR* Dest, SIZE_T DestSize, TCheckedFormat<T...> Fmt, T... Args);
};
struct FCStringAnsi { static int32 Strlen(const char*); static int32 Atoi(const char*); static double Atod(const char*); static int32 Strcmp(const char*, const char*); };
struct FChar
{
	static TCHAR ToUpper(TCHAR); static TCHAR ToLower(TCHAR); static bool IsUpper(TCHAR); static bool IsLower(TCHAR); static bool IsAlpha(TCHAR); static bool IsPunct(TCHAR);
	static bool IsAlnum(TCHAR); static bool IsDigit(TCHAR); static bool IsHexDigit(TCHAR); static bool IsWhitespace(TCHAR); static bool IsLinebreak(TCHAR); static bool IsControl(TCHAR); static bool IsUnderscore(TCHAR);
	static int32 ConvertCharDigitToInt(TCHAR);
};

namespace ESearchCase { enum Type { CaseSensitive, IgnoreCase }; }
namespace ESearchDir { enum Type { FromStart, FromEnd }; }
enum class EFindName : uint8 { FNAME_Find, FNAME_Add, FNAME_Replace_Not_Safe_For_Threading };
using enum EFindName;
enum class EName : uint32 { None = 0, ByteProperty, IntProperty, BoolProperty, FloatProperty, ObjectProperty, NameProperty };
#define NAME_None (::EName::None)

template<typename CharType> class TStringView
{
public:
	constexpr TStringView() {} constexpr TStringView(const CharType* InData) {} constexpr TStringView(const CharType* InData, int32 InSize) {} TStringView(const FString&);
	const CharType* GetData() const; int32 Len() const; bool IsEmpty() const; const CharType& operator[](int32) const;
	TStringView Left(int32) const; TStringView Right(int32) const; TStringView Mid(int32, int32 = MAX_int32) const; TStringView LeftChop(int32) const; TStringView RightChop(int32) const; TStringView TrimStartAndEnd() const;
	bool StartsWith(TStringView, ESearchCase::Type = ESearchCase::IgnoreCase) const; bool EndsWith(TStringView, ESearchCase::Type = ESearchCase::IgnoreCase) const; bool Contains(TStringView, ESearchCase::Type = ESearchCase::IgnoreCase) const;
	bool Equals(TStringView, ESearchCase::Type = ESearchCase::CaseSensitive) const; int32 Find(TStringView, int32 = 0) const; bool FindChar(CharType, int32&) const; bool FindLastChar(CharType, int32&) const;
	const CharType* begin() const; const CharType* end() const;
};
typedef TStringView<TCHAR> FStringView; typedef TStringView<ANSICHAR> FAnsiStringView; typedef TStringView<UTF8CHAR> FUtf8StringView;
#define TEXTVIEW(str) FStringView(TEXT(str))

// ── FString ──────────────────────────────────────────────────────────────
class FString
{
public:
	typedef TCHAR ElementType;
	FString(); FString(const FString&); FString(FString&&); FString& operator=(const FString&); FString& operator=(FString&&);
	FString(const ANSICHAR* Str); FString(const WIDECHAR* Str); FString(const UTF8CHAR* Str);
	FString(int32 Len, const TCHAR* Str); explicit FString(FStringView Str);
	FString& operator=(const TCHAR* Str); FString& operator=(FStringView Str);
	TCHAR& operator[](int32 Index); const TCHAR& operator[](int32 Index) const;
	const TCHAR* operator*() const UE_LIFETIMEBOUND;
	TArray<TCHAR>& GetCharArray(); const TArray<TCHAR>& GetCharArray() const;
	void Empty(); void Empty(int32 Slack); bool IsEmpty() const; void Reset(int32 NewReservedSize = 0); void Shrink(); bool IsValidIndex(int32 Index) const; int32 Len() const; void Reserve(int32 CharacterCount);
	FString& Append(const TCHAR* Text, int32 Count); FString& Append(const TCHAR* Text); FString& Append(const FString& Text); FString& Append(FStringView); FString& AppendChar(TCHAR InChar); FString& AppendChars(const TCHAR*, int32); void AppendInt(int32 InNum);
	FString& operator+=(TCHAR InChar); FString& operator+=(const TCHAR* Str); FString& operator+=(const FString& Str); FString& operator+=(FStringView Str);
	void InsertAt(int32 Index, TCHAR Character); void InsertAt(int32 Index, const FString& Characters); void RemoveAt(int32 Index, int32 Count = 1, EAllowShrinking = EAllowShrinking::Default);
	bool RemoveFromStart(const TCHAR* InPrefix, ESearchCase::Type SearchCase = ESearchCase::IgnoreCase); bool RemoveFromStart(const FString& InPrefix, ESearchCase::Type SearchCase = ESearchCase::IgnoreCase);
	bool RemoveFromEnd(const TCHAR* InSuffix, ESearchCase::Type SearchCase = ESearchCase::IgnoreCase); bool RemoveFromEnd(const FString& InSuffix, ESearchCase::Type SearchCase = ESearchCase::IgnoreCase);
	FString& operator/=(const TCHAR* Str); FString& operator/=(const FString& Str);
	bool FindChar(TCHAR InChar, int32& Index) const; bool FindLastChar(TCHAR InChar, int32& Index) const; template<typename P> int32 FindLastCharByPredicate(P Predicate, int32 Count) const;
	int32 Find(const TCHAR* SubStr, ESearchCase::Type SearchCase = ESearchCase::IgnoreCase, ESearchDir::Type SearchDir = ESearchDir::FromStart, int32 StartPosition = INDEX_NONE) const;
	int32 Find(const FString& SubStr, ESearchCase::Type SearchCase = ESearchCase::IgnoreCase, ESearchDir::Type SearchDir = ESearchDir::FromStart, int32 StartPosition = INDEX_NONE) const;
	bool Contains(const TCHAR* SubStr, ESearchCase::Type SearchCase = ESearchCase::IgnoreCase, ESearchDir::Type SearchDir = ESearchDir::FromStart) const;
	bool Contains(const FString& SubStr, ESearchCase::Type SearchCase = ESearchCase::IgnoreCase, ESearchDir::Type SearchDir = ESearchDir::FromStart) const;
	bool Equals(const FString& Other, ESearchCase::Type SearchCase = ESearchCase::CaseSensitive) const; int32 Compare(const FString& Other, ESearchCase::Type SearchCase = ESearchCase::CaseSensitive) const;
	bool Split(const FString& InS, FString* LeftS, FString* RightS, ESearchCase::Type SearchCase, ESearchDir::Type SearchDir = ESearchDir::FromStart) const; bool Split(const FString& InS, FString* LeftS, FString* RightS) const;
	FString ToUpper() const &; FString ToUpper() &&; FString ToLower() const &; FString ToLower() &&; void ToUpperInline(); void ToLowerInline(); FString LeftPad(int32 ChCount) const; FString RightPad(int32 ChCount) const; bool IsNumeric() const;
	bool StartsWith(const TCHAR* InPrefix, ESearchCase::Type SearchCase = ESearchCase::IgnoreCase) const; bool StartsWith(const FString& InPrefix, ESearchCase::Type SearchCase = ESearchCase::IgnoreCase) const;
	bool EndsWith(const TCHAR* InSuffix, ESearchCase::Type SearchCase = ESearchCase::IgnoreCase) const; bool EndsWith(const FString& InSuffix, ESearchCase::Type SearchCase = ESearchCase::IgnoreCase) const;
	bool MatchesWildcard(const FString& Wildcard, ESearchCase::Type SearchCase = ESearchCase::IgnoreCase) const;
	void TrimStartAndEndInline(); FString TrimStartAndEnd() const &; FString TrimStartAndEnd() &&; void TrimStartInline(); FString TrimStart() const &; FString TrimStart() &&; void TrimEndInline(); FString TrimEnd() const &; FString TrimEnd() &&; FString TrimQuotes(bool* bQuotesRemoved = nullptr) const;
	int32 ParseIntoArray(TArray<FString>& OutArray, const TCHAR* pchDelim, bool InCullEmpty = true) const; int32 ParseIntoArrayWS(TArray<FString>& OutArray, const TCHAR* pchExtraDelim = nullptr, bool InCullEmpty = true) const;
	int32 ParseIntoArrayLines(TArray<FString>& OutArray, bool InCullEmpty = true) const; int32 ParseIntoArray(TArray<FString>& OutArray, const TCHAR* const* DelimArray, int32 NumDelims, bool InCullEmpty = true) const;
	FString Replace(const TCHAR* From, const TCHAR* To, ESearchCase::Type SearchCase = ESearchCase::IgnoreCase) const; int32 ReplaceInline(const TCHAR* SearchText, const TCHAR* ReplacementText, ESearchCase::Type SearchCase = ESearchCase::IgnoreCase); FString& ReplaceCharInline(TCHAR, TCHAR, ESearchCase::Type = ESearchCase::IgnoreCase);
	FString ReplaceCharWithEscapedChar(const TArray<TCHAR>* Chars = nullptr) const; FString Reverse() const; FString ReplaceQuotesWithEscapedQuotes() const; bool ToBool() const; bool GetBool() const;
	FString Left(int32 Count) const &; FString Left(int32 Count) &&; FString LeftChop(int32 Count) const &; FString LeftChop(int32 Count) &&; void LeftInline(int32 Count, EAllowShrinking = EAllowShrinking::Default); void LeftChopInline(int32 Count, EAllowShrinking = EAllowShrinking::Default);
	FString Right(int32 Count) const &; FString Right(int32 Count) &&; FString RightChop(int32 Count) const &; FString RightChop(int32 Count) &&; void RightInline(int32 Count, EAllowShrinking = EAllowShrinking::Default); void RightChopInline(int32 Count, EAllowShrinking = EAllowShrinking::Default);
	FString Mid(int32 Start, int32 Count) const &; FString Mid(int32 Start) const &; void MidInline(int32 Start, int32 Count = MAX_int32, EAllowShrinking = EAllowShrinking::Default);
	template<typename... T> static FString Printf(TCheckedFormat<T...> Fmt, T... Args); template<typename... T> FString& Appendf(TCheckedFormat<T...> Fmt, T... Args);
	static FString Format(const TCHAR* InFormatString, const TArray<struct FStringFormatArg>& InOrderedArguments);
	static FString Chr(TCHAR Ch); static FString ChrN(int32 NumCharacters, TCHAR Char); static FString FromInt(int32 Num); static FString SanitizeFloat(double InFloat, const int32 InMinFractionalDigits = 1); static FString FormatAsNumber(int32 InNumber);
	template<typename RangeType> static FString Join(const RangeType& Range, const TCHAR* Separator) { if (false) { FString S; for (const auto& E : Range) { S += E; } } return FString(); }
	template<typename RangeType, typename ProjectionType> static FString JoinBy(const RangeType& Range, const TCHAR* Separator, ProjectionType Proj);
	TCHAR* begin(); const TCHAR* begin() const; TCHAR* end(); const TCHAR* end() const;

	friend FString operator+(const FString& Lhs, const FString& Rhs); friend FString operator+(FString&& Lhs, const FString& Rhs); friend FString operator+(const FString& Lhs, FString&& Rhs); friend FString operator+(FString&& Lhs, FString&& Rhs);
	friend FString operator+(const TCHAR* Lhs, const FString& Rhs); friend FString operator+(const TCHAR* Lhs, FString&& Rhs); friend FString operator+(const FString& Lhs, const TCHAR* Rhs); friend FString operator+(FString&& Lhs, const TCHAR* Rhs);
	friend FString operator+(const FString& Lhs, TCHAR Rhs); friend FString operator+(FString&& Lhs, TCHAR Rhs);
	friend FString operator/(const FString& Lhs, const FString& Rhs); friend FString operator/(const FString& Lhs, const TCHAR* Rhs); friend FString operator/(const TCHAR* Lhs, const FString& Rhs);
	friend bool operator==(const FString& Lhs, const FString& Rhs); friend bool operator==(const FString& Lhs, const TCHAR* Rhs); friend bool operator==(const TCHAR* Lhs, const FString& Rhs);
	friend bool operator!=(const FString& Lhs, const FString& Rhs); friend bool operator!=(const FString& Lhs, const TCHAR* Rhs); friend bool operator!=(const TCHAR* Lhs, const FString& Rhs);
	friend bool operator<(const FString& Lhs, const FString& Rhs); friend bool operator<=(const FString& Lhs, const FString& Rhs); friend bool operator>(const FString& Lhs, const FString& Rhs); friend bool operator>=(const FString& Lhs, const FString& Rhs);
	friend bool operator<(const FString& Lhs, const TCHAR* Rhs); friend bool operator>(const FString& Lhs, const TCHAR* Rhs);
};
uint32 GetTypeHash(const FString& S);
FArchive& operator<<(FArchive& Ar, FString& A);
struct FStringFormatArg { FStringFormatArg(int32); FStringFormatArg(float); FStringFormatArg(double); FStringFormatArg(FString); FStringFormatArg(const TCHAR*); };
typedef TMap<FString, FStringFormatArg> FStringFormatNamedArguments;
FString LexToString(int32); FString LexToString(int64); FString LexToString(uint32); FString LexToString(uint64); FString LexToString(float); FString LexToString(double); FString LexToString(bool); FString LexToString(const TCHAR*); FString LexToString(const FString&);
void LexFromString(int32& Out, const TCHAR*); void LexFromString(int64& Out, const TCHAR*); void LexFromString(float& Out, const TCHAR*); void LexFromString(double& Out, const TCHAR*); void LexFromString(bool& Out, const TCHAR*); void LexFromString(FString& Out, const TCHAR*);
template<typename T> bool LexTryParseString(T& OutValue, const TCHAR* Buffer);
class FStringBuilderBase { public: FStringBuilderBase& Append(const TCHAR*); FStringBuilderBase& Append(const FString&); FStringBuilderBase& AppendChar(TCHAR); const TCHAR* ToString() const; const TCHAR* operator*() const; int32 Len() const; void Reset(); template<typename... T> FStringBuilderBase& Appendf(TCheckedFormat<T...> Fmt, T... Args); };
template<int32 N> class TStringBuilder : public FStringBuilderBase {};
template<typename T> FStringBuilderBase& operator<<(FStringBuilderBase& Builder, const T& Value);

template<typename To, typename From> struct TStringConversionStub { TStringConversionStub(const From* Source); TStringConversionStub(const From* Source, int32 Len); const To* Get() const; int32 Length() const; };
class FTCHARToUTF8 : public TStringConversionStub<ANSICHAR, TCHAR> { public: explicit FTCHARToUTF8(const TCHAR* S); explicit FTCHARToUTF8(const FString& S); FTCHARToUTF8(const TCHAR* S, int32 Len); };
class FUTF8ToTCHAR : public TStringConversionStub<TCHAR, ANSICHAR> { public: explicit FUTF8ToTCHAR(const ANSICHAR* S); FUTF8ToTCHAR(const ANSICHAR* S, int32 Len); };
template<typename To, typename From> TStringConversionStub<To, From> StringCast(const From* Str); template<typename To, typename From> TStringConversionStub<To, From> StringCast(const From* Str, int32 Len);
#define TCHAR_TO_ANSI(str) (ANSICHAR*)StringCast<ANSICHAR>(static_cast<const TCHAR*>(str)).Get()
#define ANSI_TO_TCHAR(str) (TCHAR*)StringCast<TCHAR>(static_cast<const ANSICHAR*>(str)).Get()
#define TCHAR_TO_UTF8(str) (ANSICHAR*)FTCHARToUTF8((const TCHAR*)str).Get()
#define UTF8_TO_TCHAR(str) (TCHAR*)FUTF8ToTCHAR((const ANSICHAR*)str).Get()

// ── FName ────────────────────────────────────────────────────────────────
struct FNameEntryId { uint32 ToUnstableInt() const; bool operator==(FNameEntryId) const; explicit operator bool() const; };
class FName
{
public:
	FName(); FName(EName N); FName(EName N, int32 InNumber); FName(const FName&) = default; FName& operator=(const FName&) = default;
	FName(const WIDECHAR* Name, EFindName FindType = FNAME_Add); FName(const ANSICHAR* Name, EFindName FindType = FNAME_Add); FName(const TCHAR* Name, int32 InNumber); explicit FName(FStringView View, EFindName FindType = FNAME_Add); FName(const FName Other, const int32 InNumber); explicit FName(ENoInit);
	FNameEntryId GetComparisonIndex() const; FNameEntryId GetDisplayIndex() const; int32 GetNumber() const; void SetNumber(const int32 NewNumber); FString GetPlainNameString() const; FString ToString() const; void ToString(FString& Out) const; uint32 GetStringLength() const; void AppendString(FString& Out) const;
	bool IsEqual(const FName& Other, int32 CompareMethod = 0, const bool bCompareNumber = true) const; bool LexicalLess(const FName& Other) const; bool FastLess(const FName& Other) const; bool IsNone() const; bool IsValid() const; int32 Compare(const FName& Other) const; static FName CreateFromUnstable(uint32);
	bool operator==(FName Other) const; bool operator!=(FName Other) const; bool operator==(EName Ename) const; bool operator!=(EName Ename) const; bool operator==(const ANSICHAR* Str) const; bool operator==(const WIDECHAR* Str) const; bool operator!=(const WIDECHAR* Str) const;
};
uint32 GetTypeHash(FName Name);
uint32 GetTypeHash(FNameEntryId Id);
FArchive& operator<<(FArchive& Ar, FName& N);
FString LexToString(const FName& Name);
struct FNameLexicalLess { bool operator()(const FName& A, const FName& B) const; };
struct FNameFastLess { bool operator()(const FName& A, const FName& B) const; };
class FMinimalName { public: FMinimalName(); FMinimalName(EName); };
class FLazyName { public: FLazyName(); template<int N> FLazyName(const TCHAR (&Literal)[N]); operator FName() const; FName Resolve() const; };

// ── FText ────────────────────────────────────────────────────────────────
enum ERoundingMode : int { HalfToEven, HalfFromZero, HalfToZero, FromZero, ToZero, ToNegativeInfinity, ToPositiveInfinity };
struct FNumberFormattingOptions
{
	FNumberFormattingOptions(); bool AlwaysSign; bool UseGrouping; ERoundingMode RoundingMode; int32 MinimumIntegralDigits; int32 MaximumIntegralDigits; int32 MinimumFractionalDigits; int32 MaximumFractionalDigits;
	FNumberFormattingOptions& SetAlwaysSign(bool); FNumberFormattingOptions& SetUseGrouping(bool); FNumberFormattingOptions& SetRoundingMode(ERoundingMode); FNumberFormattingOptions& SetMinimumIntegralDigits(int32); FNumberFormattingOptions& SetMaximumIntegralDigits(int32); FNumberFormattingOptions& SetMinimumFractionalDigits(int32); FNumberFormattingOptions& SetMaximumFractionalDigits(int32);
	static const FNumberFormattingOptions& DefaultWithGrouping(); static const FNumberFormattingOptions& DefaultNoGrouping();
};
enum class ETextGender : uint8 { Masculine, Feminine, Neuter };
enum class ETextComparisonLevel : uint8 { Default, First, Second, Third, Fourth, Fifth };
class FText;
struct FFormatArgumentValue { FFormatArgumentValue(int32); FFormatArgumentValue(uint32); FFormatArgumentValue(int64); FFormatArgumentValue(uint64); FFormatArgumentValue(float); FFormatArgumentValue(double); FFormatArgumentValue(const FText&); FFormatArgumentValue(FText&&); FFormatArgumentValue(ETextGender); };
typedef TMap<FString, FFormatArgumentValue> FFormatNamedArguments; typedef TArray<FFormatArgumentValue> FFormatOrderedArguments;
class FTextFormat { public: FTextFormat(); FTextFormat(const FText& InText); static FTextFormat FromString(const FString&); static FTextFormat FromString(FString&&); };
struct FDateTime; struct FTimespan;
class FText
{
public:
	FText(); FText(const FText&); FText(FText&&); FText& operator=(const FText&); FText& operator=(FText&&);
	static const FText& GetEmpty(); static FText FromStringTable(const FName InTableId, const FString& InKey);
	static FText AsNumber(float Val, const FNumberFormattingOptions* const Options = nullptr, const TSharedPtr<class FCulture>& TargetCulture = nullptr); static FText AsNumber(double Val, const FNumberFormattingOptions* const Options = nullptr, const TSharedPtr<class FCulture>& TargetCulture = nullptr);
	static FText AsNumber(int8 Val, const FNumberFormattingOptions* const Options = nullptr); static FText AsNumber(int16 Val, const FNumberFormattingOptions* const Options = nullptr); static FText AsNumber(int32 Val, const FNumberFormattingOptions* const Options = nullptr, const TSharedPtr<class FCulture>& TargetCulture = nullptr); static FText AsNumber(int64 Val, const FNumberFormattingOptions* const Options = nullptr, const TSharedPtr<class FCulture>& TargetCulture = nullptr);
	static FText AsNumber(uint8 Val, const FNumberFormattingOptions* const Options = nullptr); static FText AsNumber(uint16 Val, const FNumberFormattingOptions* const Options = nullptr); static FText AsNumber(uint32 Val, const FNumberFormattingOptions* const Options = nullptr); static FText AsNumber(uint64 Val, const FNumberFormattingOptions* const Options = nullptr); static FText AsNumber(long Val, const FNumberFormattingOptions* const Options = nullptr);
	static FText AsPercent(float Val, const FNumberFormattingOptions* const Options = nullptr); static FText AsPercent(double Val, const FNumberFormattingOptions* const Options = nullptr);
	static FText AsDate(const FDateTime&); static FText AsTime(const FDateTime&); static FText AsDateTime(const FDateTime&); static FText AsTimespan(const FTimespan&); static FText AsMemory(uint64 NumBytes);
	static FText FromName(const FName& Val); static FText FromString(const FString& String); static FText FromString(FString&& String); static FText FromStringView(FStringView); static FText AsCultureInvariant(const FString& String); static FText AsCultureInvariant(FText Text);
	template<typename... ArgTypes> static FText Format(FTextFormat Fmt, ArgTypes... Args) { if (false) { FFormatArgumentValue Values[] = { FFormatArgumentValue(0), FFormatArgumentValue(Args)... }; (void)Values; } return FText(); }
	static FText Format(FTextFormat Fmt, const FFormatNamedArguments& InArguments); static FText Format(FTextFormat Fmt, const FFormatOrderedArguments& InArguments); template<typename... TArguments> static FText FormatNamed(FTextFormat Fmt, TArguments&&... Args);
	static FText Join(const FText& Delimiter, const TArray<FText>& Args); static FText Join(const FText& Delimiter, const FFormatOrderedArguments& Args);
	const FString& ToString() const; FString BuildSourceString() const; bool IsEmpty() const; bool IsEmptyOrWhitespace() const; FText ToLower() const; FText ToUpper() const; static FText TrimPreceding(const FText&); static FText TrimTrailing(const FText&); static FText TrimPrecedingAndTrailing(const FText&);
	int32 CompareTo(const FText& Other, const ETextComparisonLevel ComparisonLevel = ETextComparisonLevel::Default) const; int32 CompareToCaseIgnored(const FText& Other) const; bool EqualTo(const FText& Other) const; bool EqualToCaseIgnored(const FText& Other) const; bool IdenticalTo(const FText& Other) const; bool IsNumeric() const; bool IsTransient() const; bool IsCultureInvariant() const; bool IsFromStringTable() const;
};
#define LOCTEXT(InKey, InTextLiteral) ::UE::Stub::Localized(TEXT(LOCTEXT_NAMESPACE), TEXT(InKey), TEXT(InTextLiteral))
#define NSLOCTEXT(InNamespace, InKey, InTextLiteral) ::UE::Stub::Localized(TEXT(InNamespace), TEXT(InKey), TEXT(InTextLiteral))
#define INVTEXT(InTextLiteral) ::UE::Stub::Localized(TEXT(""), TEXT(""), TEXT(InTextLiteral))
namespace UE::Stub { FText Localized(const TCHAR* Namespace, const TCHAR* Key, const TCHAR* Text); }
FString LexToString(const FText&);

// ── Logging ──────────────────────────────────────────────────────────────
namespace ELogVerbosity { enum Type : uint8 { NoLogging = 0, Fatal, Error, Warning, Display, Log, Verbose, VeryVerbose, All = VeryVerbose, NumVerbosity, VerbosityMask = 0xf, SetColor = 0x40, BreakOnLog = 0x80 }; }
struct FLogCategoryBase { FLogCategoryBase(const TCHAR*, ELogVerbosity::Type, ELogVerbosity::Type); void SetVerbosity(ELogVerbosity::Type); bool IsSuppressed(ELogVerbosity::Type) const; FName GetCategoryName() const; };
template<ELogVerbosity::Type InDefaultVerbosity, ELogVerbosity::Type InCompileTimeVerbosity> struct FLogCategory : public FLogCategoryBase { FLogCategory(const TCHAR* N) : FLogCategoryBase(N, InDefaultVerbosity, InCompileTimeVerbosity) {} };
#define DECLARE_LOG_CATEGORY_EXTERN(CategoryName, DefaultVerbosity, CompileTimeVerbosity) extern struct FLogCategory##CategoryName : public FLogCategory<ELogVerbosity::DefaultVerbosity, ELogVerbosity::CompileTimeVerbosity> { FLogCategory##CategoryName() : FLogCategory(TEXT(#CategoryName)) {} } CategoryName
#define DEFINE_LOG_CATEGORY(CategoryName) FLogCategory##CategoryName CategoryName;
#define DEFINE_LOG_CATEGORY_STATIC(CategoryName, DefaultVerbosity, CompileTimeVerbosity) static struct FLogCategory##CategoryName : public FLogCategory<ELogVerbosity::DefaultVerbosity, ELogVerbosity::CompileTimeVerbosity> { FLogCategory##CategoryName() : FLogCategory(TEXT(#CategoryName)) {} } CategoryName;
#define DECLARE_LOG_CATEGORY_CLASS(CategoryName, DefaultVerbosity, CompileTimeVerbosity) DEFINE_LOG_CATEGORY_STATIC(CategoryName, DefaultVerbosity, CompileTimeVerbosity)
#define DEFINE_LOG_CATEGORY_CLASS(Class, CategoryName) Class::FLogCategory##CategoryName Class::CategoryName;
DECLARE_LOG_CATEGORY_EXTERN(LogTemp, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogCore, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogInit, Log, All);
DECLARE_LOG_CATEGORY_EXTERN(LogLoad, Log, All);
namespace UE::Stub { inline void LogCategoryCheck(const FLogCategoryBase&, ELogVerbosity::Type) {} }
// 5.7's macros end in a block: "if (A) UE_LOG(...); else" does not build (C2181, seen 2026-12-23).
#define UE_LOG(CategoryName, Verbosity, Format, ...) { ::UE::Stub::LogCategoryCheck(CategoryName, ELogVerbosity::Verbosity); ::UE::Stub::Logf(Format, ##__VA_ARGS__); }
#define UE_CLOG(Condition, CategoryName, Verbosity, Format, ...) { if (Condition) { UE_LOG(CategoryName, Verbosity, Format, ##__VA_ARGS__); } }
#define UE_LOGFMT(CategoryName, Verbosity, Format, ...) do { ::UE::Stub::LogCategoryCheck(CategoryName, ELogVerbosity::Verbosity); } while (0)
#define UE_SUPPRESS(LogCategory, Verbosity, ExecuteIfUnsuppressed) { if (!LogCategory.IsSuppressed(ELogVerbosity::Verbosity)) { ExecuteIfUnsuppressed; } }

class FOutputDevice { public: virtual ~FOutputDevice(); virtual void Serialize(const TCHAR* V, ELogVerbosity::Type Verbosity, const FName& Category) = 0; virtual void Flush(); virtual void TearDown(); void Log(const TCHAR* S); void Log(const FString& S); void Log(const FText& S); template<typename... T> void Logf(TCheckedFormat<T...> Fmt, T... Args); template<typename... T> void Logf(ELogVerbosity::Type Verbosity, TCheckedFormat<T...> Fmt, T... Args); };
