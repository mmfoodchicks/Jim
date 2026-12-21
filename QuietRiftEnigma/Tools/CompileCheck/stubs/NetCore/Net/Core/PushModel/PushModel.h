#pragma once
#include "CoreMinimal.h"
#define MARK_PROPERTY_DIRTY_FROM_NAME(ClassName, PropertyName, Object) do { (void)sizeof(((ClassName*)0)->PropertyName); (void)(Object); } while (0)
