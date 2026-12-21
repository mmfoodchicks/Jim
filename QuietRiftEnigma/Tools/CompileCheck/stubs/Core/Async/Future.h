#pragma once
#include "CoreMinimal.h"
template<typename ResultType> class TFuture { public: TFuture(); TFuture(TFuture&&); TFuture& operator=(TFuture&&); TFuture(const TFuture&) = delete; TFuture& operator=(const TFuture&) = delete; bool IsReady() const; bool IsValid() const; void Wait() const; bool WaitFor(const FTimespan& Duration) const; ResultType Get() const; ResultType Consume(); void Reset(); template<typename Func> auto Then(Func Continuation); template<typename Func> auto Next(Func Continuation); };
template<> class TFuture<void> { public: TFuture(); TFuture(TFuture&&); TFuture& operator=(TFuture&&); bool IsReady() const; bool IsValid() const; void Wait() const; bool WaitFor(const FTimespan& Duration) const; void Get() const; void Reset(); };
template<typename ResultType> class TSharedFuture { public: TSharedFuture(); bool IsReady() const; bool IsValid() const; const ResultType& Get() const; };
template<typename ResultType> class TPromise { public: TPromise(); TPromise(TPromise&&); TFuture<ResultType> GetFuture(); void SetValue(const ResultType& Result); void SetValue(ResultType&& Result); };
template<> class TPromise<void> { public: TPromise(); TFuture<void> GetFuture(); void SetValue(); };
