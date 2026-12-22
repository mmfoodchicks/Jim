#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
class UAnimMontage; class UAnimSequenceBase; struct FAnimSegment; struct FCompositeSection;
namespace EAnimLinkMethod { enum Type : int { Absolute, Relative, Proportional }; }
struct FAnimLinkableElement
{
	UE_STUB_STRUCT(FAnimLinkableElement)
	FAnimLinkableElement(); virtual ~FAnimLinkableElement();
	void ChangeLinkMethod(EAnimLinkMethod::Type NewLinkMethod); void ChangeSlotIndex(int32 NewSlotIndex); void Clear(); bool ConditionalRelink(); const UAnimMontage* GetLinkedMontage() const;
	const UAnimSequenceBase* GetLinkedSequence() const; EAnimLinkMethod::Type GetLinkMethod() const; int32 GetSegmentIndex() const; int32 GetSlotIndex() const; float GetTime(EAnimLinkMethod::Type ReferenceFrame) const;
	void Link(UAnimSequenceBase* AnimSequenceBase, float AbsTime, int32 InSlotIndex); void LinkMontage(UAnimMontage* Montage, float AbsMontageTime, int32 InSlotIndex);
	void LinkSequence(UAnimSequenceBase* Sequence, float AbsSequenceTime); void OnChanged(float NewMontageTime); void RefreshSegmentOnLoad(); void SetSegmentIndex(int32 NewSegmentIndex);
	virtual void SetTime(float NewTime, EAnimLinkMethod::Type ReferenceFrame); void Update();
protected:
	FAnimSegment* GetSegmentAtCurrentTime();
};
