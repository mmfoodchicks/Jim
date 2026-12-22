#pragma once
#include "CoreMinimal.h"
typedef struct tagRECT RECT;   // from the Windows headers
namespace EMouseCursor { enum Type : int { None, Default, TextEditBeam, ResizeLeftRight, ResizeUpDown, ResizeSouthEast, ResizeSouthWest, CardinalCross, Crosshairs, Hand, GrabHand, GrabHandClosed, SlashedCircle, EyeDropper, Custom, TotalCursorCount }; }
class ICursor
{
public:
	virtual void* CreateCursorFromFile(const FString& InPathToCursorWithoutExtension, FVector2D HotSpot); virtual bool IsCreateCursorFromRGBABufferSupported() const; virtual void* CreateCursorFromRGBABuffer(const FColor* Pixels, int32 Width, int32 Height, FVector2D InHotSpot);
	virtual FVector2D GetPosition() const = 0; virtual void SetPosition(const int32 X, const int32 Y) = 0; virtual void SetType(const EMouseCursor::Type InNewCursor) = 0; virtual EMouseCursor::Type GetType() const = 0; virtual void GetSize(int32& Width, int32& Height) const = 0; virtual void Show(bool bShow) = 0; virtual void Lock(const RECT* const Bounds) = 0; virtual void SetTypeShape(EMouseCursor::Type InCursorType, void* CursorHandle) = 0;
	virtual ~ICursor() {}
};
