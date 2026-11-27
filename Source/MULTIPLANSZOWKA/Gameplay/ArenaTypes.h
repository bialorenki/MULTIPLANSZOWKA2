#pragma once

#include "CoreMinimal.h"
#include "ArenaTypes.generated.h"

UENUM(BlueprintType)
enum class EArenaRoundPhase : uint8
{
	WaitingForPlayers,
	PreRound,
	InRound,
	PostRound,
	MatchOver
};

UENUM(BlueprintType)
enum class EJumpPowerUpType : uint8
{
	TurboOrb		UMETA(DisplayName="Turbo Orb (100% Energia)"),
	Shield			UMETA(DisplayName="Kask / Tarcza"),
	ShockwaveSlam	UMETA(DisplayName="Shockwave Slam"),
	SuperSpring		UMETA(DisplayName="Super Sprezyna")
};
