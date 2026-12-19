#include "OmegaCombatHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "OmegaArsenal.h"
#include "OmegaCharacter.h"
#include "OmegaGameMode.h"

void AOmegaCombatHUD::DrawHUD()
{
	Super::DrawHUD();

	const APlayerController* Controller = GetOwningPlayerController();
	const AOmegaCharacter* Character = Controller ? Cast<AOmegaCharacter>(Controller->GetPawn()) : nullptr;
	const UOmegaArsenal* Arsenal = Character ? Character->GetArsenal() : nullptr;
	if (!Canvas || !Character || !Arsenal)
	{
		return;
	}

	const float Width = Canvas->ClipX;
	const float Height = Canvas->ClipY;
	const float Scale = FMath::Clamp(FMath::Min(Width / 1000.0f, Height / 700.0f), 0.62f, 1.5f);
	const float Margin = 24.0f * Scale;
	const float PanelY = Height - 102.0f * Scale;
	const FLinearColor Background(0.013f, 0.022f, 0.025f, 0.9f);
	const FLinearColor Ink(0.92f, 0.98f, 0.95f);
	const FLinearColor Muted(0.61f, 0.74f, 0.71f);
	const FLinearColor Teal(0.40f, 0.89f, 0.76f);
	const FLinearColor Amber(1.0f, 0.71f, 0.36f);
	UFont* SmallFont = GEngine->GetSmallFont();
	UFont* NumberFont = GEngine->GetMediumFont();

	const float Health = Character->GetHealth();
	const int32 Rounds = Arsenal->GetRounds();
	const int32 Reserve = Arsenal->GetReserve();
	const FLinearColor HealthColor = Health <= 25.0f ? Amber : Teal;
	const float AmmoX = Width - Margin - 237.0f * Scale;

	DrawRect(Background, Margin, PanelY, 134.0f * Scale, 76.0f * Scale);
	DrawText(TEXT("VITALS"), Muted, Margin + 12.0f * Scale, PanelY + 9.0f * Scale, SmallFont, Scale);
	DrawText(FString::FromInt(FMath::CeilToInt(Health)), Ink, Margin + 12.0f * Scale, PanelY + 25.0f * Scale, NumberFont, Scale);
	DrawRect(Muted * 0.35f, Margin + 12.0f * Scale, PanelY + 60.0f * Scale, 110.0f * Scale, 4.0f * Scale);
	DrawRect(HealthColor, Margin + 12.0f * Scale, PanelY + 60.0f * Scale,
		FMath::Clamp(Health / 100.0f, 0.0f, 1.0f) * 110.0f * Scale, 4.0f * Scale);

	const FString Weapon = FString::Printf(TEXT("%d  /  %s"), Arsenal->GetSlot() + 1, *Arsenal->GetWeaponName().ToString().ToUpper());
	const FString Ammo = FString::Printf(TEXT("%02d / %02d"), Rounds, Reserve);
	const TCHAR* AmmoHint = Arsenal->IsReloading() ? TEXT("RELOADING") : TEXT("1-3  SWITCH     R  RELOAD");
	if (!Arsenal->IsReloading() && Rounds == 0)
	{
		AmmoHint = Reserve > 0 ? TEXT("EMPTY   /   R TO RELOAD") : TEXT("OUT OF AMMO   /   1-3 SWITCH");
	}
	DrawRect(Background, AmmoX, PanelY, 237.0f * Scale, 76.0f * Scale);
	DrawText(Weapon, Muted, AmmoX + 12.0f * Scale, PanelY + 9.0f * Scale, SmallFont, Scale);
	DrawText(Ammo, Rounds == 0 ? Amber : Ink, AmmoX + 12.0f * Scale, PanelY + 25.0f * Scale, NumberFont, Scale);
	DrawText(AmmoHint, Arsenal->IsReloading() || Rounds == 0 ? Amber : Muted,
		AmmoX + 12.0f * Scale, PanelY + 56.0f * Scale, SmallFont, Scale);

	const float CenterX = Width * 0.5f;
	const float CenterY = Height * 0.5f;
	if (Health <= 0.0f)
	{
		const FString Message = TEXT("SIGNAL LOST  /  RESTARTING");
		float TextWidth = 0.0f;
		float TextHeight = 0.0f;
		GetTextSize(Message, TextWidth, TextHeight, NumberFont, Scale);
		const float Padding = 18.0f * Scale;
		DrawRect(Background, CenterX - TextWidth * 0.5f - Padding,
			CenterY - TextHeight * 0.5f - Padding, TextWidth + Padding * 2.0f, TextHeight + Padding * 2.0f);
		DrawText(Message, Amber, CenterX - TextWidth * 0.5f, CenterY - TextHeight * 0.5f, NumberFont, Scale);
		return;
	}

	const float ReticleRadius = 2.0f * Scale;
	DrawRect(FLinearColor::Black, CenterX - ReticleRadius, CenterY - ReticleRadius,
		ReticleRadius * 2.0f, ReticleRadius * 2.0f);
	DrawRect(Ink, CenterX - Scale, CenterY - Scale, Scale * 2.0f, Scale * 2.0f);
	if (Arsenal->HasRecentHit())
	{
		for (const float XSign : {-1.0f, 1.0f})
		{
			for (const float YSign : {-1.0f, 1.0f})
			{
				const FVector2D Start = FVector2D(CenterX, CenterY) + FVector2D(XSign, YSign) * (5.0f * Scale);
				const FVector2D End = FVector2D(CenterX, CenterY) + FVector2D(XSign, YSign) * (10.0f * Scale);
				DrawLine(Start.X, Start.Y, End.X, End.Y, FLinearColor::Black, 4.0f * Scale);
				DrawLine(Start.X, Start.Y, End.X, End.Y, Ink, 2.0f * Scale);
			}
		}
	}

	const AOmegaGameMode* GameMode = GetWorld()->GetAuthGameMode<AOmegaGameMode>();
	const int32 Remaining = GameMode ? GameMode->GetRemainingInfected() : -1;
	const FText Caption = GameMode ? GameMode->GetRadioCaption() : FText::GetEmpty();
	if (!Caption.IsEmpty())
	{
		const FString Line = Caption.ToString();
		float TextWidth = 0.0f;
		float TextHeight = 0.0f;
		GetTextSize(Line, TextWidth, TextHeight, SmallFont, Scale);
		const float Padding = 11.0f * Scale;
		const float CaptionY = PanelY - TextHeight - 35.0f * Scale;
		DrawRect(Background, CenterX - TextWidth * 0.5f - Padding, CaptionY - Padding,
			TextWidth + 2.0f * Padding, TextHeight + 2.0f * Padding);
		DrawText(Line, Ink, CenterX - TextWidth * 0.5f, CaptionY, SmallFont, Scale);
	}
	if (Remaining >= 0)
	{
		const FString Objective = Remaining == 0
			? FString(TEXT("SECTOR CLEAR"))
			: FString::Printf(TEXT("CLEAR THE FOUNDRY   /   %d INFECTED"), Remaining);
		float TextWidth = 0.0f;
		float TextHeight = 0.0f;
		GetTextSize(Objective, TextWidth, TextHeight, SmallFont, Scale);
		const float Padding = 10.0f * Scale;
		DrawRect(Background, CenterX - TextWidth * 0.5f - Padding, Margin,
			TextWidth + Padding * 2.0f, TextHeight + Padding * 2.0f);
		DrawText(Objective, Remaining == 0 ? Teal : Ink, CenterX - TextWidth * 0.5f, Margin + Padding, SmallFont, Scale);
	}
}
