#pragma once
#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "StubStats.h"
class UGameInstance;
DECLARE_DELEGATE(FTimerDelegate)
DECLARE_DYNAMIC_DELEGATE(FTimerDynamicDelegate)
struct FTimerManagerTimerParameters { bool bLoop = false; bool bMaxOncePerFrame = false; float FirstDelay = -1.f; };
class FTimerManager : public FNoncopyable
{
public:
	explicit FTimerManager(UGameInstance* GameInstance = nullptr); virtual ~FTimerManager(); void Tick(float DeltaTime); TStatId GetStatId() const; virtual void OnCrash();
	template<class UserClass> void SetTimer(FTimerHandle& InOutHandle, UserClass* InObj, std::type_identity_t<typename FTimerDelegate::TMethodPtr<UserClass>> InTimerMethod, float InRate, bool InbLoop = false, float InFirstDelay = -1.f);
	template<class UserClass> void SetTimer(FTimerHandle& InOutHandle, UserClass* InObj, std::type_identity_t<typename FTimerDelegate::TConstMethodPtr<UserClass>> InTimerMethod, float InRate, bool InbLoop = false, float InFirstDelay = -1.f);
	template<class UserClass> void SetTimer(FTimerHandle& InOutHandle, UserClass* InObj, std::type_identity_t<typename FTimerDelegate::TMethodPtr<UserClass>> InTimerMethod, float InRate, const FTimerManagerTimerParameters& InTimerParameters);
	template<class UserClass> void SetTimer(FTimerHandle& InOutHandle, UserClass* InObj, std::type_identity_t<typename FTimerDelegate::TConstMethodPtr<UserClass>> InTimerMethod, float InRate, const FTimerManagerTimerParameters& InTimerParameters);
	void SetTimer(FTimerHandle& InOutHandle, FTimerDelegate const& InDelegate, float InRate, bool InbLoop, float InFirstDelay = -1.f); void SetTimer(FTimerHandle& InOutHandle, FTimerDelegate const& InDelegate, float InRate, const FTimerManagerTimerParameters& InTimerParameters);
	void SetTimer(FTimerHandle& InOutHandle, FTimerDynamicDelegate const& InDynDelegate, float InRate, bool InbLoop, float InFirstDelay = -1.f); void SetTimer(FTimerHandle& InOutHandle, FTimerDynamicDelegate const& InDynDelegate, float InRate, const FTimerManagerTimerParameters& InTimerParameters);
	void SetTimer(FTimerHandle& InOutHandle, TFunction<void(void)>&& Callback, float InRate, bool InbLoop, float InFirstDelay = -1.f); void SetTimer(FTimerHandle& InOutHandle, TFunction<void(void)>&& Callback, float InRate, const FTimerManagerTimerParameters& InTimerParameters);
	void SetTimer(FTimerHandle& InOutHandle, float InRate, bool InbLoop, float InFirstDelay = -1.f); void SetTimer(FTimerHandle& InOutHandle, float InRate, const FTimerManagerTimerParameters& InTimerParameters);
	template<class UserClass> FTimerHandle SetTimerForNextTick(UserClass* inObj, std::type_identity_t<typename FTimerDelegate::TMethodPtr<UserClass>> inTimerMethod); template<class UserClass> FTimerHandle SetTimerForNextTick(UserClass* inObj, std::type_identity_t<typename FTimerDelegate::TConstMethodPtr<UserClass>> inTimerMethod); FTimerHandle SetTimerForNextTick(FTimerDelegate const& InDelegate); FTimerHandle SetTimerForNextTick(FTimerDynamicDelegate const& InDynDelegate); FTimerHandle SetTimerForNextTick(TFunction<void(void)>&& Callback);
	void ClearTimer(FTimerHandle& InHandle); void ClearAllTimersForObject(void const* Object); void PauseTimer(FTimerHandle InHandle); void UnPauseTimer(FTimerHandle InHandle); float GetTimerRate(FTimerHandle InHandle) const; bool IsTimerActive(FTimerHandle InHandle) const; bool IsTimerPaused(FTimerHandle InHandle) const; bool IsTimerPending(FTimerHandle InHandle) const; bool TimerExists(FTimerHandle InHandle) const; float GetTimerElapsed(FTimerHandle InHandle) const; float GetTimerRemaining(FTimerHandle InHandle) const; bool HasBeenTickedThisFrame() const; FTimerHandle K2_FindDynamicTimerHandle(FTimerDynamicDelegate InDynamicDelegate) const; void ListTimers() const;
private:
	double InternalTime; uint64 LastTickedFrame; UGameInstance* OwningGameInstance; FTimerHandle CurrentlyExecutingTimer;
};
