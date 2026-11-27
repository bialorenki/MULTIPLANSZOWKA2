#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LobbyGameMode.generated.h"

UCLASS()
class MULTIPLANSZOWKA_API ALobbyGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ALobbyGameMode();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Lobby")
	bool bRequireAllReady = false;

	UFUNCTION(BlueprintCallable, Category="Lobby")
	bool AreAllPlayersReady() const;

	UFUNCTION(BlueprintCallable, Category="Lobby")
	void HostStartMatch();

private:
	bool bMatchStarting = false;
};
