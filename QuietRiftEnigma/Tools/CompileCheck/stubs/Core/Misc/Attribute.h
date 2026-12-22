#pragma once
#include "CoreMinimal.h"
template<typename ObjectType>
class TAttribute
{
public:
	typedef TDelegate<ObjectType()> FGetter;
	TAttribute(); TAttribute(const TAttribute&) = default; TAttribute(TAttribute&&) = default; TAttribute& operator=(const TAttribute&) = default; TAttribute& operator=(TAttribute&&) = default; ~TAttribute() = default;
	template<typename OtherType, std::enable_if_t<std::is_constructible_v<ObjectType, const OtherType&> && !std::is_same_v<OtherType, TAttribute>, int> = 0> TAttribute(const OtherType& InInitialValue);
	TAttribute(ObjectType&& InInitialValue);
	template<class SourceType> TAttribute(TSharedRef<SourceType> InUserObject, typename FGetter::template TConstMethodPtr<SourceType> InMethodPtr);
	template<class SourceType> TAttribute(SourceType* InUserObject, typename FGetter::template TConstMethodPtr<SourceType> InMethodPtr);
	static TAttribute Create(const FGetter& InGetter); static TAttribute Create(FGetter&& InGetter); static TAttribute Create(typename FGetter::template TFuncPtr<> InFuncPtr);
	template<typename LambdaType, typename... PayloadTypes> static TAttribute CreateLambda(LambdaType&& InCallable, PayloadTypes&&... InputPayload) { FGetter::CreateLambda((LambdaType&&)InCallable, (PayloadTypes&&)InputPayload...); return TAttribute(); }
	template<class SourceType> static TAttribute CreateSP(SourceType* InUserObject, typename FGetter::template TConstMethodPtr<SourceType> InMethodPtr); template<class SourceType> static TAttribute CreateRaw(const SourceType* InUserObject, typename FGetter::template TConstMethodPtr<SourceType> InMethodPtr); template<class SourceType> static TAttribute CreateUObject(const SourceType* InUserObject, typename FGetter::template TConstMethodPtr<SourceType> InMethodPtr);
	template<typename OtherType> void Set(const OtherType& InNewValue); void Set(ObjectType&& InNewValue); bool IsSet() const; const ObjectType& Get() const; const ObjectType& Get(const ObjectType& DefaultValue) const;
	void Bind(const FGetter& InGetter); void Bind(FGetter&& InGetter); void BindStatic(typename FGetter::template TFuncPtr<> InFuncPtr); template<typename LambdaType, typename... PayloadTypes> void BindLambda(LambdaType&& InCallable, PayloadTypes&&... InputPayload) { FGetter::CreateLambda((LambdaType&&)InCallable, (PayloadTypes&&)InputPayload...); } template<class SourceType> void BindRaw(SourceType* InUserObject, typename FGetter::template TConstMethodPtr<SourceType> InMethodPtr); template<class SourceType> void BindSP(SourceType* InUserObject, typename FGetter::template TConstMethodPtr<SourceType> InMethodPtr); template<class SourceType> void BindUObject(SourceType* InUserObject, typename FGetter::template TConstMethodPtr<SourceType> InMethodPtr); template<class SourceType> void BindUFunction(SourceType* InUserObject, const FName& InFunctionName);
	bool IsBound() const; const FGetter& GetBinding() const; bool IdenticalTo(const TAttribute& InOther) const;
private:
	ObjectType Value; bool bIsSet; FGetter Getter;
};
