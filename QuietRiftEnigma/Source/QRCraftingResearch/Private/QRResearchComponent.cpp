#include "QRResearchComponent.h"
#include "QRInventoryComponent.h"
#include "Engine/DataTable.h"
#include "Net/UnrealNetwork.h"

UQRResearchComponent::UQRResearchComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 1.0f;
	SetIsReplicatedByDefault(true);
	StartUnlockedNodeIds.Add(FName(TEXT("RS_CAMP_T0")));
}

void UQRResearchComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UQRResearchComponent, TechNodeStates);
	DOREPLIFETIME(UQRResearchComponent, MicroResearchStates);
	DOREPLIFETIME(UQRResearchComponent, MicroResearchQueue);
	DOREPLIFETIME(UQRResearchComponent, ResearchPointsPerSecond);
	DOREPLIFETIME(UQRResearchComponent, KnownReferenceIds);
	DOREPLIFETIME(UQRResearchComponent, DiscoveredItemIds);
}

void UQRResearchComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetOwner() && !GetOwner()->HasAuthority()) BuildDefinitionsForClient();
}

void UQRResearchComponent::BuildDefinitionsForClient()
{
	// The host builds the tree in the game mode, which a guest does not
	// have. Without definitions a guest's Research Bench listed nothing,
	// the crafting list could not name the research a recipe needs, and
	// recipes gated only through a node's unlock list looked available.
	bool bHaveTable = false;
	TArray<UQRTechNode*> Nodes;
	MakeNodes(nullptr, Nodes, bHaveTable);
	IndexNodes(Nodes);
}

void UQRResearchComponent::OnRep_TechNodeStates(const TArray<FQRTechNodeRuntime>& Previous)
{
	if (Previous.Num() == 0) return;      // joining: nothing is news
	for (const FQRTechNodeRuntime& Now : TechNodeStates)
	{
		if (Now.State != EQRTechNodeState::Unlocked) continue;
		bool bWasUnlocked = false;
		for (const FQRTechNodeRuntime& Before : Previous)
		{
			if (Before.TechNodeId == Now.TechNodeId)
			{
				bWasUnlocked = Before.State == EQRTechNodeState::Unlocked;
				break;
			}
		}
		if (!bWasUnlocked) OnTechNodeUnlocked.Broadcast(Now.TechNodeId);
	}
}

void UQRResearchComponent::IndexNodes(const TArray<UQRTechNode*>& AllNodes)
{
	NodeDefinitions.Empty();
	RecipeNodeIndex.Reset();
	for (const UQRTechNode* Node : AllNodes)
	{
		if (!Node || Node->TechNodeId.IsNone()) continue;
		NodeDefinitions.Add(Node->TechNodeId, Node);
		for (const FName& RecipeId : Node->UnlockedRecipeIds)
		{
			if (!RecipeNodeIndex.Contains(RecipeId)) RecipeNodeIndex.Add(RecipeId, Node->TechNodeId);
		}
	}
}

void UQRResearchComponent::InitializeTechNodes(const TArray<UQRTechNode*>& AllNodes)
{
	IndexNodes(AllNodes);
	TechNodeStates.Empty();

	for (const UQRTechNode* Node : AllNodes)
	{
		if (!Node || Node->TechNodeId.IsNone()) continue;

		FQRTechNodeRuntime Runtime;
		Runtime.TechNodeId = Node->TechNodeId;
		Runtime.State      = Node->Prerequisites.IsEmpty() ? EQRTechNodeState::ResearchPending : EQRTechNodeState::Locked;
		TechNodeStates.Add(Runtime);
	}

	// Starting unlocks are set directly: ForceUnlockTechNode would store
	// FLT_MAX points into the save.
	for (const FName& Id : StartUnlockedNodeIds)
	{
		if (FQRTechNodeRuntime* RT = FindNodeRuntimeMutable(Id))
		{
			RT->State = EQRTechNodeState::Unlocked;
		}
	}
	RefreshNodeStates();
}

int32 UQRResearchComponent::BuildTechTreeFromTable(UDataTable* Graph)
{
	bool bHaveTable = false;
	TArray<UQRTechNode*> Nodes;
	MakeNodes(Graph, Nodes, bHaveTable);
	InitializeTechNodes(Nodes);
	UE_LOG(LogTemp, Log, TEXT("[Research] Tech tree built from %s: %d nodes."),
		bHaveTable ? TEXT("DT_ResearchGraph") : TEXT("built-ins only"), Nodes.Num());
	return Nodes.Num();
}

void UQRResearchComponent::MakeNodes(UDataTable* Graph, TArray<UQRTechNode*>& Nodes, bool& bHaveTable)
{
	if (!Graph)
	{
		Graph = LoadObject<UDataTable>(nullptr,
			TEXT("/Game/QuietRift/Data/DT_ResearchGraph.DT_ResearchGraph"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	bHaveTable = Graph && Graph->GetRowStruct()
		&& Graph->GetRowStruct()->IsChildOf(FQRResearchGraphRow::StaticStruct());
	if (!bHaveTable)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Research] No DT_ResearchGraph (or wrong row struct). Run "
			"qr_import_datatables.py run(overwrite=True) in the editor; only the built-in "
			"primitive Field Notes are researchable until then."));
	}

	OwnedNodes.Reset();
	Nodes.Reset();
	if (bHaveTable) for (const TPair<FName, uint8*>& Pair : Graph->GetRowMap())
	{
		const FQRResearchGraphRow* Row = reinterpret_cast<const FQRResearchGraphRow*>(Pair.Value);
		if (!Row) continue;

		UQRTechNode* N = NewObject<UQRTechNode>(this, NAME_None, RF_Transient);
		N->TechNodeId             = Pair.Key;
		N->DisplayName            = Row->DisplayName.IsEmpty() ? FText::FromName(Pair.Key) : Row->DisplayName;
		N->Description            = Row->Description;
		N->Tier                   = Row->Tier;
		N->Family                 = Row->Family;
		N->Prerequisites          = Row->Prerequisites;
		N->RequiredReferenceIds   = Row->RequiredReferenceIds;
		N->ResearchPointsRequired = FMath::Max(0.0f, Row->ResearchPoints);
		N->UnlockedRecipeIds      = Row->UnlockedRecipeIds;
		N->UnlockedStationIds     = Row->UnlockedStationIds;
		N->RequiredDiscoveries    = Row->RequiredDiscoveries;

		// "ITEM:qty+ITEM:qty"
		TArray<FString> Parts;
		Row->SupplyCost.ParseIntoArray(Parts, TEXT("+"), /*CullEmpty*/ true);
		for (const FString& Part : Parts)
		{
			FString Id, Qty;
			FQRResearchSupply S;
			if (Part.Split(TEXT(":"), &Id, &Qty))
			{
				S.ItemId   = FName(*Id.TrimStartAndEnd());
				S.Quantity = FMath::Max(1, FCString::Atoi(*Qty));
			}
			else
			{
				S.ItemId = FName(*Part.TrimStartAndEnd());
			}
			if (!S.ItemId.IsNone()) N->SupplyCost.Add(S);
		}

		OwnedNodes.Add(N);
		Nodes.Add(N);
	}
	AppendBuiltinPrimitiveNodes(Nodes);
}

void UQRResearchComponent::AppendBuiltinPrimitiveNodes(TArray<UQRTechNode*>& Nodes)
{
	// The primitive tier is learned by handling materials (Green Hell /
	// Vintage Story style "Field Notes"): no bench, no points. A row with
	// the same id in DT_ResearchGraph overrides the built-in.
	struct FBuiltin
	{
		const TCHAR* Id; const TCHAR* Name; const TCHAR* Desc;
		TArray<const TCHAR*> Prereqs;
		TArray<const TCHAR*> Discover;
		TArray<const TCHAR*> Recipes;
		TArray<const TCHAR*> Stations;
	};
	static const FBuiltin Builtins[] = {
		{ TEXT("TN_PRIM_CORDAGE"), TEXT("Cordage"),
		  TEXT("Twisted plant fiber holds a knot. Fiber into binding rope; a lashed club."),
		  {}, { TEXT("MAT_FIBER_BUNDLE") },
		  { TEXT("RC_HAND_BINDING_ROPE"), TEXT("RC_HAND_WOOD_CLUB"), TEXT("RC_HAND_FIBER_SLING"),
		    TEXT("RC_HAND_BANDAGE"), TEXT("RC_HAND_SPLINT") }, {} },
		{ TEXT("TN_PRIM_KNAPPING"), TEXT("Knapping"),
		  TEXT("Strike sparkstone with a hammerstone and it flakes to a razor edge."),
		  {}, { TEXT("MAT_STONE_CHUNK"), TEXT("MAT_SPARKSTONE_SHARD") },
		  { TEXT("RC_HAND_STONE_FLAKE") }, {} },
		{ TEXT("TN_PRIM_HAFTING"), TEXT("Hafting"),
		  TEXT("A stone head lashed to a stick: the axe, the pick and the spear."),
		  { TEXT("TN_PRIM_CORDAGE"), TEXT("TN_PRIM_KNAPPING") }, { TEXT("MAT_BRANCH") },
		  { TEXT("RC_HAND_STONE_AXE"), TEXT("RC_HAND_STONE_PICK"), TEXT("RC_HAND_STONE_SPEAR") }, {} },
		{ TEXT("TN_PRIM_FIRE"), TEXT("Firecraft"),
		  TEXT("Sparkstone, dry fiber and sticks make fire. Build a Cookfire to cook, boil water and keep the night back."),
		  {}, { TEXT("MAT_SPARKSTONE_SHARD"), TEXT("MAT_BRANCH"), TEXT("MAT_FIBER_BUNDLE") },
		  {}, { TEXT("Station.Cookfire") } },
	};

	TSet<FName> Have;
	for (const UQRTechNode* N : Nodes) if (N) Have.Add(N->TechNodeId);
	for (const FBuiltin& B : Builtins)
	{
		const FName Id(B.Id);
		if (Have.Contains(Id)) continue;
		UQRTechNode* N = NewObject<UQRTechNode>(this, NAME_None, RF_Transient);
		N->TechNodeId             = Id;
		N->DisplayName            = FText::FromString(B.Name);
		N->Description            = FText::FromString(B.Desc);
		N->Tier                   = EQRTechTier::T0_Primitive;
		N->Family                 = EQRResearchFamily::Materials;
		N->ResearchPointsRequired = 0.0f;
		for (const TCHAR* P : B.Prereqs)  N->Prerequisites.Add(FName(P));
		for (const TCHAR* D : B.Discover) N->RequiredDiscoveries.Add(FName(D));
		for (const TCHAR* R : B.Recipes)  N->UnlockedRecipeIds.Add(FName(R));
		for (const TCHAR* S : B.Stations) N->UnlockedStationIds.Add(FName(S));
		OwnedNodes.Add(N);
		Nodes.Add(N);
	}
}

bool UQRResearchComponent::AreDiscoveriesMet(const UQRTechNode* Node) const
{
	if (!Node) return false;
	for (const FName& Id : Node->RequiredDiscoveries)
	{
		if (GetCodexState(Id) < EQRCodexDiscoveryState::Observed) return false;
	}
	return true;
}

TArray<FName> UQRResearchComponent::GetMissingDiscoveries(FName NodeId) const
{
	TArray<FName> Out;
	if (const UQRTechNode* Node = GetNodeDefinition(NodeId))
	{
		for (const FName& Id : Node->RequiredDiscoveries)
		{
			if (GetCodexState(Id) < EQRCodexDiscoveryState::Observed) Out.Add(Id);
		}
	}
	return Out;
}

FName UQRResearchComponent::FindRecipeNode(FName RecipeId) const
{
	const FName* Found = RecipeNodeIndex.Find(RecipeId);
	return Found ? *Found : NAME_None;
}

void UQRResearchComponent::NotifyItemDiscovered(FName ItemId)
{
	if (ItemId.IsNone()) return;
	if (GetCodexState(ItemId) >= EQRCodexDiscoveryState::Observed) return;
	AdvanceCodexState(ItemId, EQRCodexDiscoveryState::Observed);
}

void UQRResearchComponent::RestoreNodeStates(const TArray<FQRTechNodeRuntime>& Saved)
{
	for (const FQRTechNodeRuntime& S : Saved)
	{
		if (S.TechNodeId.IsNone()) continue;
		if (FQRTechNodeRuntime* RT = FindNodeRuntimeMutable(S.TechNodeId))
		{
			*RT = S;
		}
		else
		{
			// A node the current tree doesn't define (renamed or removed
			// data): keep it so a later data fix can still read it.
			TechNodeStates.Add(S);
		}
	}
	// Starting unlocks hold even for saves made before they existed.
	for (const FName& Id : StartUnlockedNodeIds)
	{
		if (FQRTechNodeRuntime* RT = FindNodeRuntimeMutable(Id))
		{
			RT->State = EQRTechNodeState::Unlocked;
		}
	}
	RefreshNodeStates();
}

const UQRTechNode* UQRResearchComponent::GetNodeDefinition(FName NodeId) const
{
	const UQRTechNode* const* Found = NodeDefinitions.Find(NodeId);
	return Found ? *Found : nullptr;
}

const FQRTechNodeRuntime* UQRResearchComponent::FindNodeRuntime(FName NodeId) const
{
	for (const FQRTechNodeRuntime& RT : TechNodeStates)
	{
		if (RT.TechNodeId == NodeId) return &RT;
	}
	return nullptr;
}

FQRTechNodeRuntime* UQRResearchComponent::FindNodeRuntimeMutable(FName NodeId)
{
	for (FQRTechNodeRuntime& RT : TechNodeStates)
	{
		if (RT.TechNodeId == NodeId) return &RT;
	}
	return nullptr;
}

bool UQRResearchComponent::GetNodeFamily(FName NodeId, EQRResearchFamily& OutFamily) const
{
	if (const UQRTechNode* Node = GetNodeDefinition(NodeId))
	{
		OutFamily = Node->Family;
		return true;
	}
	return false;
}

EQRTechNodeState UQRResearchComponent::GetTechNodeState(FName NodeId) const
{
	const FQRTechNodeRuntime* RT = FindNodeRuntime(NodeId);
	return RT ? RT->State : EQRTechNodeState::Locked;
}

bool UQRResearchComponent::IsTechUnlocked(FName NodeId) const
{
	return GetTechNodeState(NodeId) == EQRTechNodeState::Unlocked;
}

TArray<FName> UQRResearchComponent::GetMissingReferences(FName NodeId) const
{
	TArray<FName> Out;
	const UQRTechNode* Node = GetNodeDefinition(NodeId);
	const FQRTechNodeRuntime* RT = FindNodeRuntime(NodeId);
	if (!Node || !RT) return Out;
	for (const FName& Ref : Node->GetAllReferenceIds())
	{
		const bool bLegacyDelivered = RT->bRefComponentDelivered && Ref == Node->RequiredReferenceComponentId;
		if (!bLegacyDelivered && !IsReferenceKnown(Ref)) Out.Add(Ref);
	}
	return Out;
}

bool UQRResearchComponent::AreReferencesMet(const UQRTechNode* Node, const FQRTechNodeRuntime& Runtime) const
{
	for (const FName& Ref : Node->GetAllReferenceIds())
	{
		const bool bLegacyDelivered = Runtime.bRefComponentDelivered && Ref == Node->RequiredReferenceComponentId;
		if (!bLegacyDelivered && !IsReferenceKnown(Ref)) return false;
	}
	return true;
}

void UQRResearchComponent::LearnReference(FName ReferenceId)
{
	if (ReferenceId.IsNone() || KnownReferenceIds.Contains(ReferenceId)) return;
	KnownReferenceIds.Add(ReferenceId);
	RefreshNodeStates();
}

bool UQRResearchComponent::DeliverReferenceComponent(FName ReferenceComponentId)
{
	// Legacy entry point: delivering a part now teaches it to the colony.
	bool bNeeded = false;
	for (const FQRTechNodeRuntime& RT : TechNodeStates)
	{
		const UQRTechNode* Node = GetNodeDefinition(RT.TechNodeId);
		if (Node && RT.State != EQRTechNodeState::Unlocked
			&& Node->GetAllReferenceIds().Contains(ReferenceComponentId))
		{
			bNeeded = true;
			break;
		}
	}
	LearnReference(ReferenceComponentId);
	return bNeeded;
}

bool UQRResearchComponent::MarkSupplyPaid(FName NodeId)
{
	FQRTechNodeRuntime* RT = FindNodeRuntimeMutable(NodeId);
	if (!RT || RT->bSupplyPaid) return false;
	RT->bSupplyPaid = true;
	TryUnlockNode(*RT);
	return true;
}

bool UQRResearchComponent::CanTakePoints(FName NodeId) const
{
	const FQRTechNodeRuntime* RT = FindNodeRuntime(NodeId);
	const UQRTechNode* Node = GetNodeDefinition(NodeId);
	if (!RT || !Node) return false;
	if (RT->State != EQRTechNodeState::ResearchPending) return false;
	if (Node->SupplyCost.Num() > 0 && !RT->bSupplyPaid) return false;
	return Node->ResearchPointsRequired <= 0.0f
		|| RT->AccumulatedResearchPoints < Node->ResearchPointsRequired;
}

bool UQRResearchComponent::AddPointsToNode(FName NodeId, float Points)
{
	if (Points <= 0.0f || !CanTakePoints(NodeId)) return false;
	FQRTechNodeRuntime* RT = FindNodeRuntimeMutable(NodeId);
	if (!RT) return false;
	RT->AccumulatedResearchPoints += Points;
	TryUnlockNode(*RT);
	return true;
}

void UQRResearchComponent::AddResearchPoints(float Points, EQRResearchFamily Family)
{
	// Passive family points reach every pending node of the family that
	// is free or already paid for -- an unpaid project never finishes
	// itself from background points.
	for (FQRTechNodeRuntime& RT : TechNodeStates)
	{
		if (RT.State != EQRTechNodeState::ResearchPending) continue;

		const UQRTechNode* Node = GetNodeDefinition(RT.TechNodeId);
		if (!Node || Node->Family != Family) continue;
		if (Node->SupplyCost.Num() > 0 && !RT.bSupplyPaid) continue;

		RT.AccumulatedResearchPoints += Points;
		TryUnlockNode(RT);
	}
}

void UQRResearchComponent::TryUnlockNode(FQRTechNodeRuntime& Runtime)
{
	const UQRTechNode* Node = GetNodeDefinition(Runtime.TechNodeId);
	if (!Node || Runtime.State == EQRTechNodeState::Unlocked) return;

	// Check prerequisites
	if (!ArePrerequisitesMet(Node)) return;

	// Supply cost must be paid before the project counts.
	if (Node->SupplyCost.Num() > 0 && !Runtime.bSupplyPaid) return;

	// Field Notes: every required item must have been handled.
	if (!AreDiscoveriesMet(Node)) return;

	// Check research progress
	if (Node->ResearchPointsRequired > 0.0f && Runtime.AccumulatedResearchPoints < Node->ResearchPointsRequired)
		return;

	// Check reference components
	if (!AreReferencesMet(Node, Runtime))
	{
		Runtime.State = EQRTechNodeState::AwaitingRefComp;
		return;
	}

	// All conditions met — unlock!
	Runtime.State = EQRTechNodeState::Unlocked;
	OnTechNodeUnlocked.Broadcast(Runtime.TechNodeId);

	// Unlock children that were waiting on this
	for (FQRTechNodeRuntime& OtherRT : TechNodeStates)
	{
		if (OtherRT.State == EQRTechNodeState::Locked)
		{
			const UQRTechNode* Other = GetNodeDefinition(OtherRT.TechNodeId);
			if (Other && ArePrerequisitesMet(Other))
				OtherRT.State = EQRTechNodeState::ResearchPending;
		}
	}
}

void UQRResearchComponent::RefreshNodeStates()
{
	bool bChanged = true;
	for (int32 Pass = 0; bChanged && Pass < 64; ++Pass)
	{
		bChanged = false;
		for (FQRTechNodeRuntime& RT : TechNodeStates)
		{
			if (RT.State == EQRTechNodeState::Unlocked) continue;
			const UQRTechNode* Node = GetNodeDefinition(RT.TechNodeId);
			if (!Node) continue;
			if (RT.State == EQRTechNodeState::Locked)
			{
				if (!ArePrerequisitesMet(Node)) continue;
				RT.State = EQRTechNodeState::ResearchPending;
				bChanged = true;
			}
			const EQRTechNodeState Before = RT.State;
			TryUnlockNode(RT);
			if (RT.State != Before) bChanged = true;
		}
	}
}

bool UQRResearchComponent::ArePrerequisitesMet(const UQRTechNode* Node) const
{
	for (const FName& Prereq : Node->Prerequisites)
	{
		if (!IsTechUnlocked(Prereq)) return false;
	}
	return true;
}

bool UQRResearchComponent::QueueMicroResearch(FName MicroResearchId, UQRInventoryComponent* CostSource)
{
	auto* DefPtr = MicroResearchDefinitions.Find(MicroResearchId);
	if (!DefPtr || !(*DefPtr)) return false;

	// Already queued: refuse BEFORE charging — the old order consumed the
	// cost items and then the Contains() check silently skipped the add,
	// eating the payment for nothing.
	if (MicroResearchQueue.Contains(MicroResearchId)) return false;

	// Check stack cap
	int32 Stacks = GetMicroResearchStacks(MicroResearchId);
	if (Stacks >= (*DefPtr)->MaxStacks) return false;

	// Verify cost items exist
	for (const FName& ItemId : (*DefPtr)->RequiredItemIds)
	{
		if (!CostSource || !CostSource->HasItem(ItemId, 1)) return false;
	}

	// Consume cost
	for (const FName& ItemId : (*DefPtr)->RequiredItemIds)
	{
		CostSource->TryRemoveItem(ItemId, 1);
	}

	MicroResearchQueue.Add(MicroResearchId);

	OnResearchQueued.Broadcast(MicroResearchId);
	return true;
}

int32 UQRResearchComponent::GetMicroResearchStacks(FName MicroResearchId) const
{
	for (const FQRMicroResearchRuntime& RT : MicroResearchStates)
	{
		if (RT.MicroResearchId == MicroResearchId) return RT.CompletedStacks;
	}
	return 0;
}

float UQRResearchComponent::GetMicroResearchMultiplier(FName MicroResearchId) const
{
	auto* DefPtr = MicroResearchDefinitions.Find(MicroResearchId);
	if (!DefPtr) return 1.0f;

	for (const FQRMicroResearchRuntime& RT : MicroResearchStates)
	{
		if (RT.MicroResearchId == MicroResearchId)
			return RT.GetCurrentMultiplier((*DefPtr)->FactorPerStack);
	}
	return 1.0f;
}

void UQRResearchComponent::AdvanceCodexState(FName Id, EQRCodexDiscoveryState NewState)
{
	EQRCodexDiscoveryState* Existing = CodexStates.Find(Id);
	const bool bCrossedObserved = (!Existing || *Existing < EQRCodexDiscoveryState::Observed)
		&& NewState >= EQRCodexDiscoveryState::Observed;
	if (!Existing || *Existing < NewState)
		CodexStates.Add(Id, NewState);
	if (NewState >= EQRCodexDiscoveryState::Observed) DiscoveredItemIds.AddUnique(Id);
	// A first sighting can complete a Field Notes node.
	if (bCrossedObserved && TechNodeStates.Num() > 0)
	{
		RefreshNodeStates();
	}
}

EQRCodexDiscoveryState UQRResearchComponent::GetCodexState(FName Id) const
{
	const EQRCodexDiscoveryState* Found = CodexStates.Find(Id);
	if (Found) return *Found;
	// A guest has no codex map, only the replicated list of handled items.
	return DiscoveredItemIds.Contains(Id) ? EQRCodexDiscoveryState::Observed
		: EQRCodexDiscoveryState::Undiscovered;
}

void UQRResearchComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!GetOwner()->HasAuthority()) return;

	// Mirror handled items for guests. Checked here, once a second, and not
	// in AdvanceCodexState: a loaded save writes the map directly.
	if (MirroredCodexCount != CodexStates.Num())
	{
		MirroredCodexCount = CodexStates.Num();
		for (const TPair<FName, EQRCodexDiscoveryState>& Pair : CodexStates)
		{
			if (Pair.Value >= EQRCodexDiscoveryState::Observed) DiscoveredItemIds.AddUnique(Pair.Key);
		}
	}

	TickResearchQueue(DeltaTime);
}

void UQRResearchComponent::TickResearchQueue(float DeltaTime)
{
	if (MicroResearchQueue.IsEmpty()) return;

	const FName CurrentId = MicroResearchQueue[0];
	auto* DefPtr = MicroResearchDefinitions.Find(CurrentId);
	if (!DefPtr || !(*DefPtr))
	{
		MicroResearchQueue.RemoveAt(0);
		return;
	}

	// Find or create runtime entry
	FQRMicroResearchRuntime* RT = nullptr;
	for (FQRMicroResearchRuntime& Entry : MicroResearchStates)
	{
		if (Entry.MicroResearchId == CurrentId) { RT = &Entry; break; }
	}
	if (!RT)
	{
		FQRMicroResearchRuntime NewRT;
		NewRT.MicroResearchId = CurrentId;
		MicroResearchStates.Add(NewRT);
		RT = &MicroResearchStates.Last();
	}

	RT->AccumulatedPoints += ResearchPointsPerSecond * DeltaTime;

	if (RT->AccumulatedPoints >= (*DefPtr)->PointsPerStack)
	{
		RT->AccumulatedPoints -= (*DefPtr)->PointsPerStack;
		RT->CompletedStacks   = FMath::Min(RT->CompletedStacks + 1, (*DefPtr)->MaxStacks);
		OnMicroResearchStacked.Broadcast(CurrentId, RT->CompletedStacks);

		// One queued (and paid-for) run grants ONE stack. Leaving the
		// entry queued until MaxStacks let a single payment buy every
		// remaining stack in the family.
		MicroResearchQueue.RemoveAt(0);
	}
}


void UQRResearchComponent::ForceUnlockTechNode(FName NodeId)
{
	// Cheat path: set the state directly. Supply and reference gates
	// would block TryUnlockNode, and FLT_MAX points used to land in saves.
	if (FQRTechNodeRuntime* RT = FindNodeRuntimeMutable(NodeId))
	{
		if (RT->State == EQRTechNodeState::Unlocked) return;
		RT->State = EQRTechNodeState::Unlocked;
	}
	else
	{
		// Node not in the tree — add a minimal runtime and mark unlocked
		FQRTechNodeRuntime New;
		New.TechNodeId = NodeId;
		New.State      = EQRTechNodeState::Unlocked;
		TechNodeStates.Add(New);
	}
	OnTechNodeUnlocked.Broadcast(NodeId);
	RefreshNodeStates();
}
