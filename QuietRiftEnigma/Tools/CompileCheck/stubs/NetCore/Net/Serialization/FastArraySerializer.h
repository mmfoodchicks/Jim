#pragma once
#include "UObject/UnrealType.h"
struct FFastArraySerializerItem { UE_STUB_STRUCT(FFastArraySerializerItem) FFastArraySerializerItem(); int32 ReplicationID; int32 ReplicationKey; }; struct FNetDeltaSerializeInfo { };
struct FFastArraySerializer { UE_STUB_STRUCT(FFastArraySerializer) FFastArraySerializer(); void MarkItemDirty(FFastArraySerializerItem& Item); void MarkArrayDirty(); template<typename Type, typename SerializerType> static bool FastArrayDeltaSerialize(TArray<Type>& Items, FNetDeltaSerializeInfo& Parms, SerializerType& ArraySerializer); };
