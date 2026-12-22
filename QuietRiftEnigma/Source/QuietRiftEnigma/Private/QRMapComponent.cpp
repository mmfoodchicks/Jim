#include "QRMapComponent.h"
#include "QRMapDirector.h"
#include "QRCartographyBoard.h"
#include "QRCharacter.h"
#include "QRNPCColonist.h"
#include "QRSurvivalComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace QRMapWire
{
	// Two parts a second: about 8 KB/s while a guest catches up, and never
	// near the size a replicated array may have.
	constexpr std::size_t BlocksPerPart = 60;
	constexpr double BoardReachCm = 500.0;
}

UQRMapComponent::UQRMapComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UQRMapComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UQRMapComponent, Marks, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UQRMapComponent, Page, COND_OwnerOnly);
}

UQRMapComponent* UQRMapComponent::For(const AQRCharacter* Whose)
{
	return Whose ? Whose->FindComponentByClass<UQRMapComponent>() : nullptr;
}

AQRCharacter* UQRMapComponent::Player() const { return Cast<AQRCharacter>(GetOwner()); }

bool UQRMapComponent::IsRemote() const
{
	const AQRCharacter* Mine = Player();
	return Mine && Mine->HasAuthority() && !Mine->IsLocallyControlled();
}

void UQRMapComponent::BeginPlay()
{
	Super::BeginPlay();
	// A guest asks for the ground once its own pawn is really its own: before
	// that a message to the host has no line to travel on.
	if (GetOwner() && !GetOwner()->HasAuthority() && GetWorld())
		GetWorld()->GetTimerManager().SetTimer(HelloTimer,this,&UQRMapComponent::SayHello,1.0f,true,0.2f);
}

void UQRMapComponent::SayHello()
{
	const AQRCharacter* Mine = Player();
	if (bHeard || !Mine || !GetWorld()) { if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(HelloTimer); return; }
	if (Mine->IsLocallyControlled()) Server_Hello();
}

void UQRMapComponent::Server_Hello_Implementation()
{
	if (bGuestReady) return;   // asked twice, the answer is on its way
	bGuestReady = true;
	OweAll();
}

const QRMap::FGround& UQRMapComponent::GetGround() const
{
	if (GetOwner() && GetOwner()->HasAuthority())
		if (UQRMapDirector* Keeper = UQRMapDirector::Get(this)) return Keeper->SheetOf(Player()).Ground;
	return Copy;
}

// ── Host side ───────────────────────────────────────────────────────────

void UQRMapComponent::Owe(const std::vector<QRMap::FBlockKey>& Changed)
{
	if (Changed.empty()) return;
	++GroundRev;
	if (!IsRemote()) return;
	for (const QRMap::FBlockKey Key : Changed)
		if (std::find(Pending.begin(),Pending.end(),Key)==Pending.end()) Pending.push_back(Key);
}

void UQRMapComponent::OweAll()
{
	++GroundRev;
	UQRMapDirector* Keeper = UQRMapDirector::Get(this);
	if (!Keeper || !IsRemote()) return;
	Pending = Keeper->SheetOf(Player()).Ground.Keys();
	bStartFresh = true;
}

void UQRMapComponent::Pump()
{
	UQRMapDirector* Keeper = UQRMapDirector::Get(this);
	if (!Keeper || !bGuestReady || !IsRemote() || (Pending.empty() && !bStartFresh)) return;
	const std::size_t Take = std::min(Pending.size(),QRMapWire::BlocksPerPart);
	const std::vector<QRMap::FBlockKey> Part(Pending.end()-std::ptrdiff_t(Take),Pending.end());
	Pending.resize(Pending.size()-Take);
	std::vector<std::uint8_t> Bytes;
	Keeper->SheetOf(Player()).Ground.Pack(Part,Bytes);
	TArray<uint8> Packed;
	Packed.Append(Bytes.data(),int32(Bytes.size()));
	Client_Ground(bStartFresh,Packed);
	bStartFresh = false;
}

void UQRMapComponent::SetMarks(const TArray<FQRMapMark>& Now)
{
	Marks = Now;
	++MarksRev;
}

void UQRMapComponent::SetPage(const FQRBoardPage& Now)
{
	Page = Now;
	++MarksRev;
}

bool UQRMapComponent::AtBoard() const
{
	const AQRCharacter* Mine = Player();
	const AQRCartographyBoard* Table = OpenBoard.Get();
	return Mine && Table && !(Mine->Survival && Mine->Survival->bIsDead) &&
		FVector::DistSquared(Mine->GetActorLocation(),Table->GetActorLocation())<FMath::Square(QRMapWire::BoardReachCm);
}

// ── What the screen asks ────────────────────────────────────────────────

void UQRMapComponent::Server_Pin_Implementation(uint8 Kind, float Xm, float Ym)
{
	if (UQRMapDirector* Keeper = UQRMapDirector::Get(this)) Client_Answer(Keeper->PlacePin(Player(),Kind,Xm,Ym));
}

void UQRMapComponent::Server_RubOut_Implementation(int32 Id)
{
	if (UQRMapDirector* Keeper = UQRMapDirector::Get(this)) Client_Answer(Keeper->RubOut(Player(),Id));
}

void UQRMapComponent::Server_PinReport_Implementation(int32 ReportId)
{
	if (UQRMapDirector* Keeper = UQRMapDirector::Get(this)) Client_Answer(Keeper->PinReport(Player(),ReportId));
}

void UQRMapComponent::Server_ScoutsGoOut_Implementation(bool bGo)
{
	if (UQRMapDirector* Keeper = UQRMapDirector::Get(this)) Keeper->SetScoutsGoOut(Player(),bGo);
}

void UQRMapComponent::Server_SendScout_Implementation(AQRNPCColonist* Who, int32 PinId)
{
	if (UQRMapDirector* Keeper = UQRMapDirector::Get(this)) Client_Answer(Keeper->SendScout(Player(),Who,PinId));
}

void UQRMapComponent::Server_LeaveBoard_Implementation()
{
	OpenBoard.Reset();
}

// ── What comes back ─────────────────────────────────────────────────────

void UQRMapComponent::OnRep_Marks()
{
	++MarksRev;
}

void UQRMapComponent::Client_Ground_Implementation(bool bFresh, const TArray<uint8>& Packed)
{
	bHeard = true;
	if (bFresh) Copy.Clear();
	if (!Copy.Unpack(Packed.GetData(),std::size_t(Packed.Num())))
		UE_LOG(LogTemp,Warning,TEXT("[QR] A part of the map from the host could not be read (%d bytes)"),Packed.Num());
	++GroundRev;
}

void UQRMapComponent::Client_Answer_Implementation(const FString& Said)
{
	OnAnswer.Broadcast(Said);
}

void UQRMapComponent::Client_ShowBoard_Implementation(AQRCartographyBoard* Table)
{
	if (AQRCharacter* Mine = Player()) Mine->OpenMap(Table);
}
