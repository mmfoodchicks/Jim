#include "QRHUD.h"
#include "QRKeys.h"
#include "QRHitSide.h"
#include "Blueprint/UserWidget.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

namespace QRHudText
{
	// The engine's font is drawn in pixels: as it is at 720 lines, larger on
	// larger screens, and broken into lines before it runs off a small one.
	float ScaleFor(const UCanvas& On) { return FMath::Clamp(On.ClipY / 800.0f, 1.0f, 1.8f); }

	// Draws Text centred with its top at Top and a dark plate behind it. Returns the height of the plate.
	float DrawPlate(AHUD& Hud, const UCanvas& On, const FString& Text, UFont* Font, float Top, float Share,
		const FLinearColor& Ink, float Dark)
	{
		const float S = ScaleFor(On), Widest = On.ClipX * Share;
		float W = 0.0f, H = 0.0f;
		Hud.GetTextSize(Text, W, H, Font, S);
		TArray<FString> Lines;
		if (W <= Widest) Lines.Add(Text);
		else
		{
			W = 0.0f;
			TArray<FString> Words;
			Text.ParseIntoArray(Words, TEXT(" "));
			for (const FString& Word : Words)
			{
				const FString Longer = Lines.IsEmpty() ? Word : Lines.Last() + TEXT(" ") + Word;
				float LongerW = 0.0f, LongerH = 0.0f;
				Hud.GetTextSize(Longer, LongerW, LongerH, Font, S);
				if (Lines.IsEmpty()) Lines.Add(Word);
				else if (LongerW <= Widest) Lines.Last() = Longer;
				else Lines.Add(Word);
			}
			for (const FString& One : Lines)
			{
				float OneW = 0.0f, OneH = 0.0f;
				Hud.GetTextSize(One, OneW, OneH, Font, S);
				W = FMath::Max(W, OneW);
			}
		}
		const float Tall = H * Lines.Num();
		Hud.DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, Dark), (On.ClipX - W) * 0.5f - 12.0f * S, Top - 5.0f * S, W + 24.0f * S, Tall + 10.0f * S);
		for (int32 I = 0; I < Lines.Num(); ++I)
		{
			float OneW = 0.0f, OneH = 0.0f;
			Hud.GetTextSize(Lines[I], OneW, OneH, Font, S);
			Hud.DrawText(Lines[I], Ink, (On.ClipX - OneW) * 0.5f, Top + H * I, Font, S);
		}
		return Tall + 10.0f * S;
	}
}

AQRHUD::AQRHUD()
{
}

void AQRHUD::BeginPlay()
{
	Super::BeginPlay();

	// Create persistent HUD widgets
	SurvivalWidget     = CreateAndAddWidget(SurvivalWidgetClass, 10);
	CrosshairWidget    = CreateAndAddWidget(CrosshairWidgetClass, 5);
	RaidAlertWidget    = CreateAndAddWidget(RaidAlertWidgetClass, 20);

	// Create but don't add inventory/research/codex until toggled
	if (InventoryWidgetClass)
		InventoryWidget = CreateWidget<UUserWidget>(GetOwningPlayerController(), InventoryWidgetClass);
	if (ResearchWidgetClass)
		ResearchWidget = CreateWidget<UUserWidget>(GetOwningPlayerController(), ResearchWidgetClass);
	if (CodexWidgetClass)
		CodexWidget = CreateWidget<UUserWidget>(GetOwningPlayerController(), CodexWidgetClass);
	if (ColonyReportWidgetClass)
		ColonyReportWidget = CreateWidget<UUserWidget>(GetOwningPlayerController(), ColonyReportWidgetClass);

	if (RaidAlertWidget) RaidAlertWidget->SetVisibility(ESlateVisibility::Collapsed);
}

UUserWidget* AQRHUD::CreateAndAddWidget(TSubclassOf<UUserWidget> WidgetClass, int32 ZOrder)
{
	if (!WidgetClass || !GetOwningPlayerController()) return nullptr;
	UUserWidget* Widget = CreateWidget<UUserWidget>(GetOwningPlayerController(), WidgetClass);
	if (Widget) Widget->AddToViewport(ZOrder);
	return Widget;
}

void AQRHUD::ToggleInventory()
{
	if (!InventoryWidget) return;
	bInventoryOpen = !bInventoryOpen;

	if (bInventoryOpen)
	{
		InventoryWidget->AddToViewport(15);
		// Release mouse for inventory navigation
		if (APlayerController* PC = GetOwningPlayerController())
		{
			FInputModeGameAndUI Mode;
			PC->SetInputMode(Mode);
			PC->SetShowMouseCursor(true);
		}
	}
	else
	{
		InventoryWidget->RemoveFromParent();
		if (APlayerController* PC = GetOwningPlayerController())
		{
			PC->SetInputMode(FInputModeGameOnly());
			PC->SetShowMouseCursor(false);
		}
	}
}

void AQRHUD::ToggleResearch()
{
	if (!ResearchWidget) return;
	bResearchOpen = !bResearchOpen;

	if (bResearchOpen)
	{
		ResearchWidget->AddToViewport(16);
		if (APlayerController* PC = GetOwningPlayerController())
		{
			FInputModeGameAndUI Mode;
			PC->SetInputMode(Mode);
			PC->SetShowMouseCursor(true);
		}
	}
	else
	{
		ResearchWidget->RemoveFromParent();
		if (APlayerController* PC = GetOwningPlayerController())
		{
			PC->SetInputMode(FInputModeGameOnly());
			PC->SetShowMouseCursor(false);
		}
	}
}

void AQRHUD::ToggleCodex()
{
	if (!CodexWidget) return;
	bCodexOpen = !bCodexOpen;
	if (bCodexOpen) CodexWidget->AddToViewport(17);
	else CodexWidget->RemoveFromParent();
}

void AQRHUD::ShowRaidAlert(float ThreatScore)
{
	if (RaidAlertWidget) RaidAlertWidget->SetVisibility(ESlateVisibility::Visible);
}

void AQRHUD::HideRaidAlert()
{
	if (RaidAlertWidget) RaidAlertWidget->SetVisibility(ESlateVisibility::Collapsed);
}

void AQRHUD::ShowDebugOverlay(bool bShow)
{
	if (!DebugOverlayWidgetClass) return;
	// Debug overlay created on demand
	if (bShow && !DebugOverlayWidget)
	{
		DebugOverlayWidget = CreateAndAddWidget(DebugOverlayWidgetClass, 100);
	}
	else if (!bShow && DebugOverlayWidget)
	{
		DebugOverlayWidget->RemoveFromParent();
		DebugOverlayWidget = nullptr;
	}
}

void AQRHUD::ShowInteractionPrompt(FText ActionText, FText TargetName, bool bShowKey)
{
	if (!bShowKey)
	{
		InteractPrompt = QRKeys::Say(TargetName.IsEmpty() ? ActionText
			: FText::Format(NSLOCTEXT("QR", "PromptNoKey", "{0} {1}"), ActionText, TargetName));
		return;
	}
	InteractPrompt = QRKeys::Say(TargetName.IsEmpty()
		? FText::Format(NSLOCTEXT("QR", "PromptNoTarget", "[F] {0}"), ActionText)
		: FText::Format(NSLOCTEXT("QR", "PromptTarget", "[F] {0} {1}"), ActionText, TargetName));
}

void AQRHUD::HideInteractionPrompt()
{
	bGatherFocus=false;
	InteractPrompt = FText::GetEmpty();
}

void AQRHUD::PushNotification(FText Message, float Duration, bool bIsWarning)
{
	// The body used to be empty ("delegate to Blueprint") with no event for
	// a Blueprint to implement, so every toast in the game went nowhere.
	const UWorld* W = GetWorld();
	if (!W || Message.IsEmpty()) return;
	FQRHUDToast T;
	T.Text           = QRKeys::Say(Message.ToString());
	T.ExpireRealTime = W->GetRealTimeSeconds() + FMath::Max(0.5f, Duration);
	T.bWarning       = bIsWarning;
	Toasts.Add(MoveTemp(T));
	while (Toasts.Num() > FMath::Max(1, MaxToasts)) Toasts.RemoveAt(0);
}

void AQRHUD::DrawReticle()
{
	if (!bDrawNativeReticle || !bReticle || CrosshairWidget) return;
	const float S=FMath::Clamp(Canvas->ClipY/1080.f,.75f,2.f), Thin=2.f*S;
	const float CX=Canvas->ClipX*.5f, CY=Canvas->ClipY*.5f;
	// Pale with a dark rim, so it reads on snow and at night alike.
	auto Mark=[&](float X, float Y, float W, float H)
	{
		DrawRect(FLinearColor(0.f,0.f,0.f,.45f),X-S,Y-S,W+2.f*S,H+2.f*S);
		DrawRect(FLinearColor(1.f,1.f,1.f,.85f),X,Y,W,H);
	};
	if (bReticleRedDot)
	{
		const float Glow=7.f*S, Core=3.f*S;
		DrawRect(FLinearColor(1.f,.04f,.02f,.22f),CX-Glow*.5f,CY-Glow*.5f,Glow,Glow);
		DrawRect(FLinearColor(1.f,.10f,.06f,.95f),CX-Core*.5f,CY-Core*.5f,Core,Core);
		return;
	}
	if (ReticleSpread<0.f)
	{
		Mark(CX-Thin*.5f,CY-Thin*.5f,Thin,Thin);
		return;
	}
	// As far apart on screen as the shot can wander at this field of view.
	const float Fov=PlayerOwner && PlayerOwner->PlayerCameraManager ? PlayerOwner->PlayerCameraManager->GetFOVAngle() : 90.f;
	const float Open=FMath::Tan(FMath::DegreesToRadians(ReticleSpread))/FMath::Max(FMath::Tan(FMath::DegreesToRadians(Fov*.5f)),.05f);
	const float Gap=FMath::Clamp(Open*Canvas->ClipX*.5f,4.f*S,90.f*S), Long=7.f*S;
	Mark(CX-Gap-Long,CY-Thin*.5f,Long,Thin);
	Mark(CX+Gap,CY-Thin*.5f,Long,Thin);
	Mark(CX-Thin*.5f,CY-Gap-Long,Thin,Long);
	Mark(CX-Thin*.5f,CY+Gap,Thin,Long);
}

void AQRHUD::NoteHit(const FVector& From, float Amount)
{
	const UWorld* World=GetWorld();
	if (!World || Amount<=0.f) return;
	const FVector Me=PlayerOwner && PlayerOwner->GetPawn() ? PlayerOwner->GetPawn()->GetActorLocation() : From;
	const double Now=World->GetTimeSeconds();
	const float Weight=float(QRHitSide::Weight(Amount));
	// Another blow from the same side refreshes the mark that is there.
	for (FHitMark& Mark : HitMarks)
		if (QRHitSide::SameSide(Mark.From.X-Me.X,Mark.From.Y-Me.Y,From.X-Me.X,From.Y-Me.Y))
		{
			Mark={From,Now,FMath::Max(Weight,Mark.Weight)};
			return;
		}
	if (HitMarks.Num()>=QRHitSide::Most) HitMarks.RemoveAt(0);
	HitMarks.Add({From,Now,Weight});
}

void AQRHUD::DrawHitMarks()
{
	const UWorld* World=GetWorld();
	const APawn* Me=PlayerOwner ? PlayerOwner->GetPawn() : nullptr;
	if (!World || HitMarks.IsEmpty()) return;
	const double Now=World->GetTimeSeconds();
	HitMarks.RemoveAll([Now](const FHitMark& Mark) { return QRHitSide::Fade(Now-Mark.At)<=0.0; });
	if (!Me || !PlayerOwner->PlayerCameraManager) return;
	const double Yaw=PlayerOwner->PlayerCameraManager->GetCameraRotation().Yaw;
	const float CX=Canvas->ClipX*.5f, CY=Canvas->ClipY*.5f, Radius=Canvas->ClipY*float(QRHitSide::RadiusShare);
	const float S=FMath::Clamp(Canvas->ClipY/1080.f,.75f,2.f);
	for (const FHitMark& Mark : HitMarks)
	{
		const FVector To=Mark.From-Me->GetActorLocation();
		const double Side=QRHitSide::BearingDeg(To.X,To.Y,Yaw), Wide=QRHitSide::HalfWidthDeg(Mark.Weight);
		const float Seen=float(QRHitSide::Fade(Now-Mark.At));
		constexpr int32 Pieces=9;
		// Thick in the middle and thin at both ends, dark underneath so it reads on snow.
		for (int32 Pass=0; Pass<2; ++Pass)
			for (int32 I=0; I<Pieces; ++I)
			{
				const double A=FMath::DegreesToRadians(Side-Wide+2.0*Wide*I/Pieces), B=FMath::DegreesToRadians(Side-Wide+2.0*Wide*(I+1)/Pieces);
				const float Bulge=1.f-FMath::Abs((I+.5f)/Pieces*2.f-1.f);
				const float Thick=(2.f+(4.f+5.f*Mark.Weight)*Bulge)*S+(Pass==0 ? 3.f*S : 0.f);
				DrawLine(CX+float(FMath::Sin(A))*Radius,CY-float(FMath::Cos(A))*Radius,CX+float(FMath::Sin(B))*Radius,CY-float(FMath::Cos(B))*Radius,
					Pass==0 ? FLinearColor(0.f,0.f,0.f,.30f*Seen) : FLinearColor(.86f,.10f,.05f,.80f*Seen),Thick);
			}
	}
}

void AQRHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas) return;

	UFont* Font = GEngine ? GEngine->GetMediumFont() : nullptr;

	DrawReticle();
	DrawHitMarks();

	// Interact prompt, just under the crosshair.
	if (!BuildLabel.IsEmpty())
	{
		const float S=FMath::Clamp(FMath::Min(Canvas->ClipX/1024.f,Canvas->ClipY/640.f),.68f,1.55f);
		const float Width=FMath::Min(444.f*S,Canvas->ClipX*.92f);
		const float X=(Canvas->ClipX-Width)*.5f, Y=Canvas->ClipY*.58f;
		const FLinearColor Accent=bBuildReady ? FLinearColor(.27f,.94f,.80f) : FLinearColor(1.f,.53f,.30f);
		const FLinearColor White(.91f,.96f,1.f), Muted(.67f,.79f,.86f);
		DrawRect(FLinearColor(.009f,.022f,.038f,.93f),X,Y,Width,98*S);
		DrawRect(Accent,X,Y,3*S,98*S);
		DrawRect(FLinearColor(.12f,.22f,.28f,.8f),X+12*S,Y+71*S,Width-24*S,S);
		auto Line=[&](const FString& Text, float Top, float Scale, FLinearColor Color)
		{
			float W=0,H=0;
			GetTextSize(Text,W,H,Font,Scale*S);
			const float Fit=FMath::Min(1.f,(Width-28*S)/FMath::Max(W,1.f));
			DrawText(Text,Color,X+14*S,Y+Top*S,Font,Scale*S*Fit);
		};
		Line(FString(bBuildReady ? TEXT("READY    /    ") : TEXT("BLOCKED    /    "))+BuildLabel,6,1.03f,White);
		Line(BuildStatus,29,.95f,Accent);
		Line(BuildCost,50,.88f,Muted);
		Line(TEXT("LMB Place    R Rotate    B Plans    F Dismantle    G Exit"),77,.85f,White);
	}
	else if (bDrawNativePrompt && !StudyLabel.IsEmpty())
	{
		float TW = 0, TH = 0;
		const float S = QRHudText::ScaleFor(*Canvas);
		GetTextSize(StudyLabel,TW,TH,Font,S);
		const float W = FMath::Max(220.f*S,TW+28.f);
		const float X = (Canvas->ClipX-W)*.5f, Y = Canvas->ClipY*.5f+36.f;
		DrawRect(FLinearColor(.008f,.016f,.030f,.88f),X,Y,W,TH+22.f);
		DrawText(StudyLabel,FLinearColor(.81f,.88f,.96f),(Canvas->ClipX-TW)*.5f,Y+6.f,Font,S);
		DrawRect(FLinearColor(.025f,.155f,.18f),X,Y+TH+17.f,W,4.f);
		if (StudyProgress>0.f) DrawRect(FLinearColor(.32f,.84f,.84f),X,Y+TH+17.f,W*StudyProgress,4.f);
	}
	else if (bDrawNativePrompt && !InteractPrompt.IsEmpty())
	{
		if (bGatherFocus)
		{
			const float CX=Canvas->ClipX*.5f, CY=Canvas->ClipY*.5f;
			const FLinearColor Tint(.96f,.77f,.39f,.88f);
			for (float X : {-1.f,1.f})
			for (float Y : {-1.f,1.f})
			{
				DrawLine(CX+X*13,CY+Y*13,CX+X*8,CY+Y*13,Tint,1.4f);
				DrawLine(CX+X*13,CY+Y*13,CX+X*13,CY+Y*8,Tint,1.4f);
			}
		}
		QRHudText::DrawPlate(*this, *Canvas, InteractPrompt.ToString(), Font, Canvas->ClipY * 0.5f + 36.0f * QRHudText::ScaleFor(*Canvas),
			0.8f, FLinearColor(1.0f, 0.95f, 0.75f), 0.45f);
	}

	if (!bDrawNativeToasts || Toasts.Num() == 0) return;

	const UWorld* W = GetWorld();
	const double Now = W ? W->GetRealTimeSeconds() : 0.0;
	Toasts.RemoveAll([Now](const FQRHUDToast& T) { return T.ExpireRealTime <= Now; });

	float Y = Canvas->ClipY * 0.16f;
	for (const FQRHUDToast& T : Toasts)
	{
		Y += 6.0f + QRHudText::DrawPlate(*this, *Canvas, T.Text, Font, Y, 0.41f,
			T.bWarning ? FLinearColor(1.0f, 0.55f, 0.35f) : FLinearColor(0.92f, 0.96f, 1.0f), 0.5f);
	}
}
