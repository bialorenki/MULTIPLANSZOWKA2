#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSessionSettings.h"
#include "JumperGameInstance.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnJumperSessionResult, bool, bSuccess, const FString&, Message);

UCLASS()
class MULTIPLANSZOWKA_API UJumperGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	virtual void Shutdown() override;

	UFUNCTION(BlueprintCallable, Category="Jumper|Session")
	void HostArenaSession(int32 MaxPlayers = 4);

	UFUNCTION(BlueprintCallable, Category="Jumper|Session")
	void FindArenaSessions();

	UFUNCTION(BlueprintCallable, Category="Jumper|Session")
	void JoinArenaSessionByIndex(int32 ResultIndex);

	UFUNCTION(BlueprintCallable, Category="Jumper|Session")
	void LeaveArenaSession();

	UFUNCTION(BlueprintCallable, Category="Jumper|Session")
	void StartMatchFromLobby();

	UFUNCTION(BlueprintPure, Category="Jumper|Session")
	TArray<FString> GetFoundSessionLabels() const;

	UFUNCTION(BlueprintPure, Category="Jumper|Session")
	FString ConsumeLastNetworkError();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Jumper|Maps")
	FString LobbyMapPath = TEXT("/Game/Maps/L_Lobby");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Jumper|Maps")
	FString ArenaMapPath = TEXT("/Game/Maps/L_Arena02");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Jumper|Maps")
	FString MainMenuMapPath = TEXT("/Game/Maps/L_MainMenu");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Jumper|Session")
	FName SessionGameIdKey = TEXT("GAME_ID");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Jumper|Session")
	FString SessionGameIdValue = TEXT("SprezynoweSkoczki_2026_Grupa11");

	UPROPERTY(BlueprintAssignable, Category="Jumper|Session")
	FOnJumperSessionResult OnHostFinished;

	UPROPERTY(BlueprintAssignable, Category="Jumper|Session")
	FOnJumperSessionResult OnFindFinished;

	UPROPERTY(BlueprintAssignable, Category="Jumper|Session")
	FOnJumperSessionResult OnJoinFinished;

	UPROPERTY(BlueprintAssignable, Category="Jumper|Session")
	FOnJumperSessionResult OnNetworkFailure;

private:
	enum class EPendingDestroyAction : uint8
	{
		None,
		CreateSession,
		JoinSession,
		LeaveSession
	};

	bool InitializeSessionInterface();
	void CreateArenaSession();
	void JoinArenaSession(int32 ResultIndex);
	void OpenMainMenu();
	void SetNetworkErrorAndReturnToMenu(const FString& Message);

	void HandleCreateSessionComplete(FName SessionName, bool bWasSuccessful);
	void HandleDestroySessionComplete(FName SessionName, bool bWasSuccessful);
	void HandleFindSessionsComplete(bool bWasSuccessful);
	void HandleJoinSessionComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result);
	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString);

	IOnlineSessionPtr SessionInterface;
	TSharedPtr<FOnlineSessionSearch> CurrentSearch;
	TArray<FOnlineSessionSearchResult> CachedSearchResults;
	TArray<FString> CachedSessionLabels;
	FString LastNetworkError;
	int32 PendingMaxPlayers = 4;
	int32 PendingJoinIndex = INDEX_NONE;
	EPendingDestroyAction PendingDestroyAction = EPendingDestroyAction::None;

	FDelegateHandle CreateSessionCompleteHandle;
	FDelegateHandle DestroySessionCompleteHandle;
	FDelegateHandle FindSessionsCompleteHandle;
	FDelegateHandle JoinSessionCompleteHandle;
	FDelegateHandle NetworkFailureHandle;
	FDelegateHandle TravelFailureHandle;
};
