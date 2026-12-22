#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "Engine/EngineTypes.h"
#include "NiagaraComponentPoolMethodEnum.h"
#include "NiagaraTickBehaviorEnum.h"
class UNiagaraSystem; class UNiagaraComponent; class UNiagaraDataInterface; class UNiagaraEffectType; class UNiagaraParameterCollection; class UNiagaraParameterCollectionInstance; struct FNiagaraVariable; struct FNiagaraTypeDefinition;
enum class ENiagaraExecutionState : uint32 { Active, Inactive, InactiveClear, Complete, Disabled, Num };
enum class ENiagaraAgeUpdateMode : uint8 { TickDeltaTime, DesiredAge, DesiredAgeNoSeek };
enum class ENiagaraCullProxyMode : uint8 { None, Instanced_Rendered };
enum class ENiagaraOcclusionQueryMode : uint8 { Default, AlwaysEnabled, AlwaysDisabled };
enum class ENiagaraScalabilityState : uint32 {  };
