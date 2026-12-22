#pragma once
#include "CoreTypes.h"
class FRenderCommandFence
{
public:
	enum class ESyncDepth { RenderThread, RHIThread, Swapchain }; FRenderCommandFence(); ~FRenderCommandFence(); void BeginFence(ESyncDepth SyncDepth = ESyncDepth::RenderThread); void Wait(bool bProcessGameThreadTasks = false) const; bool IsFenceComplete() const;
};
