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
