#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Animation/AnimTypes.h"
struct FBlendedCurve; struct FBlendedHeapCurve; struct FBoneContainer; struct FSmartName; class USkeleton;
enum EAnimAssetCurveFlags : int { AACF_NONE = 0, AACF_DriveMorphTarget_DEPRECATED = 0x00000001, AACF_DriveAttribute_DEPRECATED = 0x00000002, AACF_Editable = 0x00000004, AACF_DriveMaterial_DEPRECATED = 0x00000008, AACF_Metadata = 0x00000010, AACF_DriveTrack = 0x00000020, AACF_Disabled = 0x00000040 };
enum class EAnimCurveType : uint8 { AttributeCurve, MaterialCurve, MorphTargetCurve, MaxAnimCurveType };
struct FAnimCurveParam { UE_STUB_STRUCT(FAnimCurveParam) UPROPERTY() FName Name; FAnimCurveParam(); FAnimCurveParam(FName InName); bool IsValid() const; bool IsValidToEvaluate() const; };
struct FAnimCurveBase
{
	UE_STUB_STRUCT(FAnimCurveBase)
	FAnimCurveBase(); FAnimCurveBase(FName InName, int32 InCurveTypeFlags);
	UPROPERTY() FLinearColor Color; UPROPERTY() FString Comment;
	static FLinearColor MakeColor(const FName& CurveName);
	FLinearColor GetColor() const; bool GetCurveTypeFlag(EAnimAssetCurveFlags InFlag) const; int32 GetCurveTypeFlags() const; FName GetName() const; void PostSerialize(const FArchive& Ar); void PostSerializeFixup(FArchive& Ar);
	bool Serialize(FArchive& Ar); void SetCurveTypeFlag(EAnimAssetCurveFlags InFlag, bool bValue); void SetCurveTypeFlags(int32 NewCurveTypeFlags); void SetName(FName InName); void ToggleCurveTypeFlag(EAnimAssetCurveFlags InFlag);
protected:
	FName CurveName; int32 CurveTypeFlags;
};
