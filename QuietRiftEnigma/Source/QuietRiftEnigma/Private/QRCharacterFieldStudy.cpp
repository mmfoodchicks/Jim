#include "QRCharacter.h"
#include "QRCarcassSite.h"
#include "QRFieldStudy.h"
#include "QRFoodLore.h"
#include "QRHarvestableBase.h"
#include "QRWildlifeBase.h"
#include "QRWildlifeActor.h"
#include "QRHUD.h"
#include "QRCodexSubsystem.h"
#include "QRVeraSubsystem.h"
#include "QRSurvivalComponent.h"
#include "QRGameMode.h"
#include "QRMissionDirector.h"
#include "QRItemCatalog.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

namespace QRFieldStudy
{
	static const TCHAR* Notes(FName Id)
	{
		// Field observations follow the species classes and wildlife data table.
		static const TMap<FName, FString> Journal = {
			{TEXT("ANM_RidgebackGrazer"), TEXT("Watch the edges of a grazing herd. One startled grazer can send the entire group running. They often feed where woodland opens into grass.")},
			{TEXT("ANM_GlasshornRunner"), TEXT("Light passes through the horn almost without scattering. The clear material is useful for optics. A runner can spot movement across an open field and bolt in an instant.")},
			{TEXT("ANM_AshbackBoar"), TEXT("Ashbacks search burned ground and abandoned farms for food. They raid stores and may charge when startled. An injured boar usually retreats.")},
			{TEXT("ANM_HookjawStalker"), TEXT("The hookjaw moves quietly through dense cover. It follows before closing the distance. A change of direction may signal others in the pack.")},
			{TEXT("ANM_ThornhideDray"), TEXT("Small, quilled scavengers gather around carcasses. A group that scatters under pressure can regroup nearby.")},
			{TEXT("ANI_RIDGE_COURSER"), TEXT("Long legs carry the courser across uneven ground. It startles easily and can kick when crowded. Leave room behind it.")},
			{TEXT("ANI_PILLARBACK_HAULER"), TEXT("Minerals collect along the enormous back. A hauler is slow to panic, but a cornered animal can shake the ground with a single stamp.")},
			{TEXT("ANI_VAULTBACK_DRAY"), TEXT("A broad back and steady gait suit this large animal to carrying loads. It takes time to earn its trust. Sudden activity rarely rattles it.")},
			{TEXT("ANI_SHARDBACK_GRAZER"), TEXT("Ceramic plates follow the skull and spine. Despite the heavy shell, this grazer usually flees at the first sign of trouble.")},
			{TEXT("ANI_SILT_STRIDER"), TEXT("Tall, narrow legs keep the body well above shallow water. Watch the margins of pools for movement between the reeds.")},
			{TEXT("ANI_NESTWEAVER_DRIFTER"), TEXT("Thin membranes support a drifting body. A waxy material from its nests can serve as a sealant.")},
			{TEXT("PRD_FOGLEECH_SWARM"), TEXT("A cloud of tiny bodies gathers around sources of warmth. The swarm closes in when disturbed. Prolonged contact causes bleeding.")},
			{TEXT("PRD_IRONSTAG_STALKER"), TEXT("Heavy ferric antlers and a plated chest distinguish the ironstag. It defends its territory and rarely yields ground.")},
			{TEXT("PRD_SHELLMAW_AMBUSHER"), TEXT("A buried shellmaw can resemble a patch of stony ground. It stays still until movement comes within reach of its jaws.")},
			{TEXT("PRD_SUTURE_WISP"), TEXT("Look below the ribbon of tissue for four supporting legs. The wisp must close the distance before its filaments can bind prey.")},
			{TEXT("PRD_TRENCH_DIGGERS"), TEXT("A low body lets the digger disappear into shallow trenches. These animals work in packs. Watch for soil shifting beyond the first disturbance.")},
			{TEXT("PRD_VANE_RIPPERS"), TEXT("Fast-moving vanes give the flock a sharp, flickering outline. A disturbance can bring several individuals in at once.")},
			{TEXT("ANI_PILLARBACK_TITAN"), TEXT("A hauler grown to twice the bulk, with minerals along its back that glow. It lets people pass at a distance. Come close and it does not run: it stamps.")},
			{TEXT("PRD_SUTURE_WISP_PRIME"), TEXT("Taller and darker than the others. At night it notices movement from much farther off. Whoever is bound by its filaments should tear loose before anything else.")},
			{TEXT("PRD_VANE_RIPPERS_GALEPACK"), TEXT("Six to twelve that hunt as one. They come from both sides at the same time and bite harder from behind. A back against a rock takes that away from them.")},
			{TEXT("PRD_TRENCH_DIGGERS_SAPPER"), TEXT("A digger with a tooth collar as wide as a cartwheel. Timber walls hold it for half a minute, stone for longer. It stops when it is hurt, and it does not work in lamplight.")},
			{TEXT("ANI_RIDGE_COURSER_STORMLINE"), TEXT("Longer in the leg than any other courser. It runs in short bursts that nothing here can follow, then needs time to breathe. With patience it can be tamed.")},
			{TEXT("ANI_VAULTBACK_DRAY_BASTION"), TEXT("Plates like a bunker door cover head and shoulders. Little frightens it, and little hurries it. It carries more than any other dray once it trusts somebody.")},
			{TEXT("ANI_PEBBLE_SKITTER"), TEXT("Ten stilt legs fold under a body the size of a palm until it looks like one more pebble. The swarm lies still, then scatters all at once when somebody steps among it.")},
			{TEXT("ANI_GLEAM_LARVER"), TEXT("A glossy grub that grips the ground with three bone hooks. One sharp snap carries it clear, then it digs in. Step well back and it comes up again.")},
			{TEXT("ANI_BASIN_TREADER"), TEXT("Eight legs work like pistons under a wide disc. The herd is placid and walks one slow circuit.")},
			{TEXT("ANI_MILKBLADDER_HERDLING"), TEXT("A full bladder swings below the belly. Walk up without running and it stands still to be milked, about once a day. Mites on the hide stop the milk.")},
			{TEXT("ANI_BONE_LANTERN"), TEXT("A gas bladder on a thin bone frame, dark and nearly still by day. At night it glows a cold blue and drifts toward carrion. Several lights in one place can mark a carcass.")},
			{TEXT("ANI_LATCHFIN_MITE"), TEXT("Each mite is no bigger than a fingernail. A patch hops onto the nearest large grazer and holds on with sticky fins. Tame animals grow restless under it. One blow clears the patch.")},
			{TEXT("ANI_CRACKRUNNER"), TEXT("It crawls until something chases it, then curls into a hoop and rolls. The slope decides the race. Downhill it gets away, uphill it slows.")},
			{TEXT("ANI_TETHERBACK_PACKGRAZER"), TEXT("Ridges along the back hold a load steady. It is calmer than a dray and takes no rider. Once it trusts somebody it follows on a lead and carries a heavy pack.")},
			{TEXT("PRD_NEEDLE_MAW"), TEXT("A ring of needle tips marks the rim of a buried cone. It feels footsteps, not sight. Cross slowly in a crouch, or walk around it.")},
			{TEXT("PRD_DRIFT_STALKER"), TEXT("Vanes along the body catch the wind. It gains speed for as long as it runs straight and loses it in a turn. Its bite goes for the legs.")},
			{TEXT("PRD_GLASSJAW_CLUSTER"), TEXT("Small hinged jaws strung on one tendon cord. Chains that reach the same victim bite harder together. When about half the group is gone, the rest scatters.")},
			{TEXT("PRD_SILT_HOUNDS"), TEXT("Flat hunters that lie in the mud by the water with only their backs showing. One calls and the whole pack rises. They tire within seconds, so keep moving.")},
			{TEXT("ANM_PaleRafter"), TEXT("A cave glider with a pale flight membrane. Rafters visit exposed remains, circling above a feeding site before sweeping low. Watch where the glide ends.")},
			{TEXT("PRD_CARRION_CHOIR"), TEXT("The blue resonator sacs belong to a floating colony. Several deaths close together can draw the Choir. Other hunters may already be following the scent below.")},
			{TEXT("ANM_ColonyDog"), TEXT("A German Shepherd from the colony. Watch how it adjusts its pace to a moving companion and waits when they stop. Told to stay, it guards the spot. It goes for whatever hunts its person, and backs off when it is badly hurt.")}
		};
		const FString* Found = Journal.Find(Id);
		return Found ? **Found : TEXT("");
	}

	// Plants are examined up close: leaves, sap, what has been eating them.
	constexpr double PlantRange = 600.;

	// The plant in reach along the view, unless something else is in the way.
	static AActor* Plant(const UWorld& World, const FVector& Start, const FVector& Dir, const FHitResult& Seen, bool bSeen, const FCollisionQueryParams& Query)
	{
		FHitResult Hit;
		if (!World.LineTraceSingleByChannel(Hit,Start,Start+Dir*PlantRange,AQRHarvestableBase::InteractTraceChannel,Query)) return nullptr;
		auto* Found = Cast<AQRHarvestableBase>(Hit.GetActor());
		if (!Found || Found->bIsDepleted || (bSeen && Seen.GetActor()!=Found && Seen.Distance+50.<Hit.Distance)) return nullptr;
		const FString Species = Found->SpeciesId.ToString();   // ore and sticks are gathered the same way
		return Species.StartsWith(TEXT("PLT_")) || Species.StartsWith(TEXT("TRE_")) ? Found : nullptr;
	}

	static FString PlantNotes(const AQRHarvestableBase& Found)
	{
		FString Gives;
		for (const FQRHarvestYield& Yield : Found.HarvestYields)
		{
			const FString Name = FQRItemCatalog::DisplayNameOf(Yield.ItemId).ToString();
			if (!Yield.ItemId.IsNone() && !Gives.Contains(Name)) Gives += (Gives.IsEmpty() ? TEXT("") : TEXT(", ")) + Name;
		}
		const FString Habitat = StaticEnum<EQRBiomeType>()->GetDisplayNameTextByValue(int64(Found.PreferredBiome)).ToString();
		return Gives.IsEmpty() ? Habitat : FString::Printf(TEXT("%s\nGives    /    %s"),*Habitat,*Gives);
	}

	static bool Remains(const AActor* Subject)
	{
		if (const auto* Animal = Cast<AQRWildlifeBase>(Subject)) return Animal->IsDead();
		if (const auto* Flyer = Cast<AQRScavengerFlight>(Subject)) return Flyer->IsDown();
		const auto* Legacy = Cast<AQRWildlifeActor>(Subject);
		return Legacy && Legacy->State==EQRWildlifeState::Dead;
	}
}

AActor* AQRCharacter::FindStudyTarget() const
{
	if (!GetWorld() || !FirstPersonCamera) return nullptr;
	const FVector Start = FirstPersonCamera->GetComponentLocation();
	const FVector Dir = FirstPersonCamera->GetForwardVector();
	FHitResult Hit;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(QRStudy),false,this);
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit,Start,Start+Dir*QRFieldStudy::Range,ECC_Visibility,Query);
	double Limit = bHit ? Hit.Distance : QRFieldStudy::Range;
	AActor* Target = bHit ? Hit.GetActor() : nullptr;
	if (!Cast<AQRWildlifeBase>(Target) && !Cast<AQRWildlifeActor>(Target) && !Cast<AQRScavengerFlight>(Target)) Target = nullptr;

	// The collisionless body is only eligible on the visible segment of the
	// ray. Pick the nearest remains when a second animal is behind them.
	auto CheckBody = [&](AActor* Body, const FBox& Bounds)
	{
		if (!Bounds.IsValid) return;
		double Enter = 0., Exit = Limit;
		for (int32 Axis=0; Axis<3; ++Axis)
			if (!QRFieldStudy::ClipAxis(Start[Axis],Dir[Axis],Bounds.Min[Axis],Bounds.Max[Axis],Enter,Exit)) return;
		if (Enter<Limit)
		{
			Limit = Enter;
			Target = Body;
		}
	};
	for (TActorIterator<AQRWildlifeBase> It(GetWorld()); It; ++It)
		if (It->IsDead() && !It->IsHidden()) CheckBody(*It,It->FieldStudyBounds());
	for (TActorIterator<AQRWildlifeActor> It(GetWorld()); It; ++It)
		if (It->State==EQRWildlifeState::Dead && !It->IsHidden()) CheckBody(*It,It->GetComponentsBoundingBox(true));
	for (TActorIterator<AQRScavengerFlight> It(GetWorld()); It; ++It)
		if (It->IsDown() && !It->IsHidden()) CheckBody(*It,It->GetComponentsBoundingBox(true));
	if (!Target) Target = QRFieldStudy::Plant(*GetWorld(),Start,Dir,Hit,bHit,Query);
	return IsValid(Target) && !Target->IsHidden() ? Target : nullptr;
}

void AQRCharacter::BeginFieldStudy()
{
	if (!IsLocallyControlled() || GetTopOpenModal() || IsHeldForWorldBuild() || (Survival && Survival->bIsDead)) return;
	StudyPoll = 0.f;
	bStudying = true;
	TickFieldStudy(0.f);
}

void AQRCharacter::EndFieldStudy()
{
	bStudying = false;
	StudyTarget.Reset();
	if (auto* PC = Cast<APlayerController>(GetController()))
		if (auto* HUD = Cast<AQRHUD>(PC->GetHUD())) HUD->SetStudyReadout(FString(),0.f);
}

void AQRCharacter::TickFieldStudy(float DeltaSeconds)
{
	auto* PC = Cast<APlayerController>(GetController());
	if (!PC || !IsLocallyControlled() || GetTopOpenModal() || IsHeldForWorldBuild() || (Survival && Survival->bIsDead))
	{
		EndFieldStudy();
		return;
	}
	StudyPoll -= DeltaSeconds;
	if (StudyPoll>0.f) return;
	StudyPoll = .075f;
	AQRHUD* HUD = Cast<AQRHUD>(PC->GetHUD());
	AActor* Subject = FindStudyTarget();
	if (!Subject)
	{
		StudyTarget.Reset();
		if (HUD) HUD->SetStudyReadout(TEXT("Aim at wildlife or remains within 35 m, or a plant within 6 m"),0.f);
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (StudyTarget.Get()!=Subject)
	{
		StudyTarget = Subject;
		StudyStarted = Now;
	}
	const float Fraction = float(QRFieldStudy::Progress(Now-StudyStarted));
	if (HUD)
	{
		const bool bRemains=QRFieldStudy::Remains(Subject);
		const auto* Site=bRemains ? AQRCarcassSite::ForBody(Subject) : nullptr;
		FString Caption=bRemains ? TEXT("Examining remains") : TEXT("Observing wildlife");
		if (Site) Caption=Site->Readout();
		else if (const auto* Growing = Cast<AQRHarvestableBase>(Subject)) Caption = TEXT("Examining  /  ")+Growing->DisplayName.ToString();
		else if (const auto* Live = Cast<AQRWildlifeBase>(Subject); Live && !bRemains)
		{
			const FString Activity = StaticEnum<EQRWildlifeAIState>()->GetDisplayNameTextByValue(int64(Live->AIState)).ToString();
			Caption = (Live->bJuvenile ? FString(TEXT("Juvenile")) : Live->SpeciesDisplayName.ToString())
				+ TEXT("  /  ") + Activity;
		}
		HUD->SetStudyReadout(Caption,Fraction);
	}
	if (Fraction>=1.f)
	{
		EndFieldStudy();
		LogFieldStudy(Subject);
	}
}

void AQRCharacter::LogFieldStudy(AActor* Subject)
{
	auto* Journal = GetWorld()->GetSubsystem<UQRCodexSubsystem>();
	if (!Journal || !IsValid(Subject)) return;
	FName Id;
	FText Name;
	FString Details;
	if (const auto* Animal = Cast<AQRWildlifeBase>(Subject))
	{
		Id = Animal->SpeciesId;
		Name = Animal->SpeciesDisplayName;
		const FString RoleText = StaticEnum<EQRWildlifeBehaviorRole>()->GetDisplayNameTextByValue(int64(Animal->BehaviorRole)).ToString();
		const FString Habitat = StaticEnum<EQRBiomeType>()->GetDisplayNameTextByValue(int64(Animal->PreferredBiome)).ToString();
		// A species entry can outlive this sighting. Keep adult measurements
		// consistent whether a calf or an adult was encountered first.
		Details = FString::Printf(TEXT("%s    /    %s\nAdult    /    %.1f m long    /    %.1f kg\n\n%s"),
			*RoleText,*Habitat,Animal->BodyLengthMeters,Animal->MassKg,QRFieldStudy::Notes(Id));
	}
	else if (const auto* Flyer=Cast<AQRScavengerFlight>(Subject))
	{
		Id=Flyer->Species();
		Name=Flyer->Label();
		Details=QRFieldStudy::Notes(Id);
	}
	else if (const auto* Legacy = Cast<AQRWildlifeActor>(Subject))
	{
		Id = Legacy->ItemId;
		Name = FQRItemCatalog::DisplayNameOf(Id);
		Details = Legacy->bIsPredator ? TEXT("Predator. Stalks moving prey at close range.") : TEXT("Prey. Flees when approached.");
		const FString Notes = QRFieldStudy::Notes(Id);
		if (!Notes.IsEmpty()) Details += FString(TEXT("\n\n"))+Notes;
	}
	const auto* Growing = Cast<AQRHarvestableBase>(Subject);
	if (Growing)
	{
		Id = Growing->SpeciesId;
		Name = Growing->DisplayName;
		Details = QRFieldStudy::PlantNotes(*Growing);
	}
	if (Id.IsNone()) return;
	// The journal is each player's own; what can be eaten, all people share.
	UQRFoodLore::Ask(this,UQRFoodLore::Study,nullptr,Subject);
	if (Name.IsEmpty()) Name = FText::FromName(Id);
	const bool bDeadSubject = QRFieldStudy::Remains(Subject);
	const bool bKnown = Journal->GetEntry(Id).State>=EQRCodexDiscoveryState::Known;
	const auto* Site=bDeadSubject ? AQRCarcassSite::ForBody(Subject) : nullptr;
	if (Site) Details+=FString(TEXT("\n\n"))+Site->Evidence();
	if (Growing) Journal->RecordFlora(Id,Name,FText::FromString(Details));
	else Journal->RecordFauna(Id,Name,FText::FromString(Details),Site!=nullptr);
	LastStudyId = Id;
	// Local voice line only; no reward or research comes from it.
	if (auto* Vera = UQRVeraSubsystem::ForController(GetController())) Vera->NotifyStudyCompleted(Id,!bKnown);
	if (auto* GM = GetWorld()->GetAuthGameMode<AQRGameMode>())
	{
		if (bKnown && GM->MissionDirector) GM->MissionDirector->ReportRepeatStudy(Id);
		if (!GM->bCreativeMode && !Growing) GM->CompleteMission(TEXT("FIELD_FIRST_SPECIES"));
	}
	NotifyHUD(FText::FromString(FString::Printf(TEXT("%s    /    %s    /    K  Field journal"),
		*Name.ToString(),bDeadSubject ? TEXT("Remains studied") : Growing ? TEXT("Plant examined") : TEXT("Observed alive"))));
}
