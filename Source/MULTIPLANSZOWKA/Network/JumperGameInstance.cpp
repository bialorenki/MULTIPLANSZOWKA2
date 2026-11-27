#include "JumperGameInstance.h"

#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Online/OnlineSessionNames.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemNames.h"
#include "Sound/SoundBase.h"
#include "UObject/UObjectGlobals.h"

void UJumperGameInstance::Init()
{
	Super::Init();

	MusicVolume = FMath::Clamp(DefaultMusicVolume, 0.f, 1.f);
	bMusicMuted = false;

	if (GEngine)
	{
		NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &UJumperGameInstance::HandleNetworkFailure);
		TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &UJumperGameInstance::HandleTravelFailure);
	}
	PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UJumperGameInstance::HandlePostLoadMap);
}

void UJumperGameInstance::Shutdown()
{
	if (PostLoadMapHandle.IsValid())
	{
		FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
		PostLoadMapHandle.Reset();
	}
	if (IsValid(MusicAudioComponent))
	{
		MusicAudioComponent->Stop();
		MusicAudioComponent = nullptr;
	}
	if (GEngine)
	{
		if (NetworkFailureHandle.IsValid())
		{
			GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
		}
		if (TravelFailureHandle.IsValid())
		{
			GEngine->OnTravelFailure().Remove(TravelFailureHandle);
		}
	}

	if (SessionInterface.IsValid())
	{
		if (CreateSessionCompleteHandle.IsValid())
		{
			SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteHandle);
		}
		if (DestroySessionCompleteHandle.IsValid())
		{
			SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteHandle);
		}
		if (FindSessionsCompleteHandle.IsValid())
		{
			SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteHandle);
		}
		if (JoinSessionCompleteHandle.IsValid())
		{
			SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteHandle);
		}
	}

	Super::Shutdown();
}

void UJumperGameInstance::HostArenaSession(int32 MaxPlayers)
{
	PendingMaxPlayers = FMath::Clamp(MaxPlayers, 2, 8);
	if (!InitializeSessionInterface())
	{
		OnHostFinished.Broadcast(false, TEXT("Nie można nawiązać połączenia z usługą Steam."));
		return;
	}

	if (SessionInterface->GetNamedSession(NAME_GameSession))
	{
		PendingDestroyAction = EPendingDestroyAction::CreateSession;
		if (DestroySessionCompleteHandle.IsValid())
		{
			SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteHandle);
		}
		DestroySessionCompleteHandle = SessionInterface->AddOnDestroySessionCompleteDelegate_Handle(
			FOnDestroySessionCompleteDelegate::CreateUObject(this, &UJumperGameInstance::HandleDestroySessionComplete));
		if (!SessionInterface->DestroySession(NAME_GameSession))
		{
			if (!DestroySessionCompleteHandle.IsValid())
			{
				return;
			}
			SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteHandle);
			DestroySessionCompleteHandle.Reset();
			PendingDestroyAction = EPendingDestroyAction::None;
			PendingJoinIndex = INDEX_NONE;
			OnHostFinished.Broadcast(false, TEXT("Nie udało się zamknąć poprzedniej sesji."));
		}
		return;
	}

	CreateArenaSession();
}

void UJumperGameInstance::CreateArenaSession()
{
	if (!SessionInterface.IsValid())
	{
		OnHostFinished.Broadcast(false, TEXT("Usługa sesji jest niedostępna."));
		return;
	}

	IOnlineSubsystem* Subsystem = IOnlineSubsystem::Get();
	FOnlineSessionSettings Settings;
	Settings.bUsesPresence = true;
	Settings.bUseLobbiesIfAvailable = true;
	Settings.bAllowJoinInProgress = true;
	Settings.bAllowJoinViaPresence = true;
	Settings.bShouldAdvertise = true;
	Settings.bIsLANMatch = Subsystem && Subsystem->GetSubsystemName() == NULL_SUBSYSTEM;
	Settings.NumPublicConnections = PendingMaxPlayers;
	Settings.Set(SessionGameIdKey, SessionGameIdValue, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);

	if (CreateSessionCompleteHandle.IsValid())
	{
		SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteHandle);
	}
	CreateSessionCompleteHandle = SessionInterface->AddOnCreateSessionCompleteDelegate_Handle(
		FOnCreateSessionCompleteDelegate::CreateUObject(this, &UJumperGameInstance::HandleCreateSessionComplete));

	if (!SessionInterface->CreateSession(0, NAME_GameSession, Settings))
	{
		if (!CreateSessionCompleteHandle.IsValid())
		{
			return;
		}
		SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteHandle);
		CreateSessionCompleteHandle.Reset();
		OnHostFinished.Broadcast(false, TEXT("Nie udało się rozpocząć tworzenia sesji Steam."));
	}
}

void UJumperGameInstance::HandleCreateSessionComplete(FName SessionName, bool bWasSuccessful)
{
	if (SessionInterface.IsValid() && CreateSessionCompleteHandle.IsValid())
	{
		SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteHandle);
	}
	CreateSessionCompleteHandle.Reset();

	if (!bWasSuccessful)
	{
		OnHostFinished.Broadcast(false, TEXT("Nie udało się utworzyć lobby Steam."));
		return;
	}

	if (GetWorld())
	{
		UGameplayStatics::OpenLevel(GetWorld(), FName(*LobbyMapPath), true, TEXT("listen"));
		OnHostFinished.Broadcast(true, TEXT("Lobby zostało utworzone."));
	}
	else
	{
		OnHostFinished.Broadcast(false, TEXT("Nie można otworzyć mapy lobby."));
	}
}

void UJumperGameInstance::FindArenaSessions()
{
	CachedSearchResults.Reset();
	CachedSessionLabels.Reset();
	if (!InitializeSessionInterface())
	{
		OnFindFinished.Broadcast(false, TEXT("Nie można nawiązać połączenia z usługą Steam."));
		return;
	}

	IOnlineSubsystem* Subsystem = IOnlineSubsystem::Get();
	CurrentSearch = MakeShared<FOnlineSessionSearch>();
	CurrentSearch->MaxSearchResults = 50;
	CurrentSearch->bIsLanQuery = Subsystem && Subsystem->GetSubsystemName() == NULL_SUBSYSTEM;
	CurrentSearch->QuerySettings.Set(SEARCH_LOBBIES, true, EOnlineComparisonOp::Equals);
	CurrentSearch->QuerySettings.Set(SessionGameIdKey, SessionGameIdValue, EOnlineComparisonOp::Equals);

	if (FindSessionsCompleteHandle.IsValid())
	{
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteHandle);
	}
	FindSessionsCompleteHandle = SessionInterface->AddOnFindSessionsCompleteDelegate_Handle(
		FOnFindSessionsCompleteDelegate::CreateUObject(this, &UJumperGameInstance::HandleFindSessionsComplete));

	if (!SessionInterface->FindSessions(0, CurrentSearch.ToSharedRef()))
	{
		if (!FindSessionsCompleteHandle.IsValid())
		{
			return;
		}
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteHandle);
		FindSessionsCompleteHandle.Reset();
		CurrentSearch.Reset();
		OnFindFinished.Broadcast(false, TEXT("Nie udało się rozpocząć wyszukiwania lobby."));
	}
}

void UJumperGameInstance::HandleFindSessionsComplete(bool bWasSuccessful)
{
	if (SessionInterface.IsValid() && FindSessionsCompleteHandle.IsValid())
	{
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteHandle);
	}
	FindSessionsCompleteHandle.Reset();

	if (!bWasSuccessful || !CurrentSearch.IsValid())
	{
		CurrentSearch.Reset();
		OnFindFinished.Broadcast(false, TEXT("Wyszukiwanie lobby Steam nie powiodło się."));
		return;
	}

	for (const FOnlineSessionSearchResult& Result : CurrentSearch->SearchResults)
	{
		FString FoundGameId;
		if (!Result.Session.SessionSettings.Get(SessionGameIdKey, FoundGameId) || FoundGameId != SessionGameIdValue)
		{
			continue;
		}

		const int32 MaxPlayers = Result.Session.SessionSettings.NumPublicConnections;
		const int32 CurrentPlayers = MaxPlayers - Result.Session.NumOpenPublicConnections;
		const FString HostName = Result.Session.OwningUserName.IsEmpty() ? TEXT("Gracz") : Result.Session.OwningUserName;
		CachedSessionLabels.Add(FString::Printf(
			TEXT("%s (%d/%d) %dms"),
			*HostName,
			CurrentPlayers,
			MaxPlayers,
			Result.PingInMs));
		CachedSearchResults.Add(Result);
	}

	CurrentSearch.Reset();
	OnFindFinished.Broadcast(true, CachedSearchResults.IsEmpty()
		? TEXT("Nie znaleziono lobby dla tej gry.")
		: FString::Printf(TEXT("Znaleziono lobby: %d."), CachedSearchResults.Num()));
}

void UJumperGameInstance::JoinArenaSessionByIndex(int32 ResultIndex)
{
	if (!CachedSearchResults.IsValidIndex(ResultIndex))
	{
		OnJoinFinished.Broadcast(false, TEXT("Wybrane lobby jest już niedostępne."));
		return;
	}
	if (!InitializeSessionInterface())
	{
		OnJoinFinished.Broadcast(false, TEXT("Nie można nawiązać połączenia z usługą Steam."));
		return;
	}

	if (SessionInterface->GetNamedSession(NAME_GameSession))
	{
		PendingDestroyAction = EPendingDestroyAction::JoinSession;
		PendingJoinIndex = ResultIndex;
		if (DestroySessionCompleteHandle.IsValid())
		{
			SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteHandle);
		}
		DestroySessionCompleteHandle = SessionInterface->AddOnDestroySessionCompleteDelegate_Handle(
			FOnDestroySessionCompleteDelegate::CreateUObject(this, &UJumperGameInstance::HandleDestroySessionComplete));
		if (!SessionInterface->DestroySession(NAME_GameSession))
		{
			if (!DestroySessionCompleteHandle.IsValid())
			{
				return;
			}
			SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteHandle);
			DestroySessionCompleteHandle.Reset();
			PendingDestroyAction = EPendingDestroyAction::None;
			PendingJoinIndex = INDEX_NONE;
			OnJoinFinished.Broadcast(false, TEXT("Nie udało się zamknąć poprzedniej sesji."));
		}
		return;
	}

	JoinArenaSession(ResultIndex);
}

void UJumperGameInstance::JoinArenaSession(int32 ResultIndex)
{
	if (!SessionInterface.IsValid() || !CachedSearchResults.IsValidIndex(ResultIndex))
	{
		OnJoinFinished.Broadcast(false, TEXT("Wybrane lobby jest już niedostępne."));
		return;
	}

	if (JoinSessionCompleteHandle.IsValid())
	{
		SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteHandle);
	}
	JoinSessionCompleteHandle = SessionInterface->AddOnJoinSessionCompleteDelegate_Handle(
		FOnJoinSessionCompleteDelegate::CreateUObject(this, &UJumperGameInstance::HandleJoinSessionComplete));
	if (!SessionInterface->JoinSession(0, NAME_GameSession, CachedSearchResults[ResultIndex]))
	{
		if (!JoinSessionCompleteHandle.IsValid())
		{
			return;
		}
		SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteHandle);
		JoinSessionCompleteHandle.Reset();
		OnJoinFinished.Broadcast(false, TEXT("Nie udało się dołączyć do lobby."));
	}
}

void UJumperGameInstance::HandleJoinSessionComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result)
{
	if (SessionInterface.IsValid() && JoinSessionCompleteHandle.IsValid())
	{
		SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteHandle);
	}
	JoinSessionCompleteHandle.Reset();

	if (Result != EOnJoinSessionCompleteResult::Success || !SessionInterface.IsValid())
	{
		OnJoinFinished.Broadcast(false, TEXT("Dołączenie do lobby Steam nie powiodło się."));
		return;
	}

	FString ConnectURL;
	if (!SessionInterface->GetResolvedConnectString(NAME_GameSession, ConnectURL))
	{
		OnJoinFinished.Broadcast(false, TEXT("Nie udało się ustalić adresu hosta."));
		return;
	}

	APlayerController* PlayerController = UGameplayStatics::GetPlayerController(this, 0);
	if (!PlayerController)
	{
		OnJoinFinished.Broadcast(false, TEXT("Nie znaleziono lokalnego gracza."));
		return;
	}

	PlayerController->ClientTravel(ConnectURL, TRAVEL_Absolute);
	OnJoinFinished.Broadcast(true, TEXT("Dołączanie do lobby."));
}

void UJumperGameInstance::LeaveArenaSession()
{
	if (!InitializeSessionInterface() || !SessionInterface->GetNamedSession(NAME_GameSession))
	{
		OpenMainMenu();
		return;
	}

	PendingDestroyAction = EPendingDestroyAction::LeaveSession;
	if (DestroySessionCompleteHandle.IsValid())
	{
		SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteHandle);
	}
	DestroySessionCompleteHandle = SessionInterface->AddOnDestroySessionCompleteDelegate_Handle(
		FOnDestroySessionCompleteDelegate::CreateUObject(this, &UJumperGameInstance::HandleDestroySessionComplete));
	if (!SessionInterface->DestroySession(NAME_GameSession))
	{
		SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteHandle);
		DestroySessionCompleteHandle.Reset();
		PendingDestroyAction = EPendingDestroyAction::None;
		SetNetworkErrorAndReturnToMenu(TEXT("Nie udało się zamknąć lobby przed powrotem do menu."));
	}
}

void UJumperGameInstance::HandleDestroySessionComplete(FName SessionName, bool bWasSuccessful)
{
	if (SessionInterface.IsValid() && DestroySessionCompleteHandle.IsValid())
	{
		SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteHandle);
	}
	DestroySessionCompleteHandle.Reset();

	const EPendingDestroyAction CompletedAction = PendingDestroyAction;
	PendingDestroyAction = EPendingDestroyAction::None;
	if (CompletedAction == EPendingDestroyAction::CreateSession)
	{
		if (bWasSuccessful)
		{
			CreateArenaSession();
		}
		else
		{
			OnHostFinished.Broadcast(false, TEXT("Nie udało się zamknąć poprzedniej sesji."));
		}
	}
	else if (CompletedAction == EPendingDestroyAction::LeaveSession)
	{
		if (!bWasSuccessful)
		{
			LastNetworkError = TEXT("Nie udało się poprawnie zamknąć lobby.");
			OnNetworkFailure.Broadcast(false, LastNetworkError);
		}
		OpenMainMenu();
	}
	else if (CompletedAction == EPendingDestroyAction::JoinSession)
	{
		const int32 JoinIndex = PendingJoinIndex;
		PendingJoinIndex = INDEX_NONE;
		if (bWasSuccessful)
		{
			JoinArenaSession(JoinIndex);
		}
		else
		{
			OnJoinFinished.Broadcast(false, TEXT("Nie udało się zamknąć poprzedniej sesji."));
		}
	}
}

void UJumperGameInstance::StartMatchFromLobby()
{
	UWorld* World = GetWorld();
	if (!World || !World->GetAuthGameMode())
	{
		OnNetworkFailure.Broadcast(false, TEXT("Tylko host może rozpocząć mecz."));
		return;
	}

	World->ServerTravel(ArenaMapPath + TEXT("?listen"));
}

TArray<FString> UJumperGameInstance::GetFoundSessionLabels() const
{
	return CachedSessionLabels;
}

FString UJumperGameInstance::ConsumeLastNetworkError()
{
	FString Error = LastNetworkError;
	LastNetworkError.Reset();
	return Error;
}

bool UJumperGameInstance::InitializeSessionInterface()
{
	IOnlineSubsystem* Subsystem = IOnlineSubsystem::Get();
	if (!Subsystem)
	{
		SessionInterface.Reset();
		return false;
	}

	SessionInterface = Subsystem->GetSessionInterface();
	return SessionInterface.IsValid();
}

void UJumperGameInstance::OpenMainMenu()
{
	if (GetWorld())
	{
		UGameplayStatics::OpenLevel(GetWorld(), FName(*MainMenuMapPath));
	}
}

void UJumperGameInstance::SetNetworkErrorAndReturnToMenu(const FString& Message)
{
	LastNetworkError = Message;
	OnNetworkFailure.Broadcast(false, LastNetworkError);
	if (SessionInterface.IsValid() && SessionInterface->GetNamedSession(NAME_GameSession))
	{
		PendingDestroyAction = EPendingDestroyAction::None;
		PendingJoinIndex = INDEX_NONE;
		SessionInterface->DestroySession(NAME_GameSession);
	}
	OpenMainMenu();
}

void UJumperGameInstance::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	if (World && World != GetWorld())
	{
		return;
	}
	if (NetDriver && NetDriver->NetDriverName != NAME_GameNetDriver)
	{
		return;
	}

	const FString Message = ErrorString.IsEmpty()
		? TEXT("Wystąpił błąd połączenia sieciowego.")
		: FString::Printf(TEXT("Wystąpił błąd połączenia sieciowego: %s"), *ErrorString);
	SetNetworkErrorAndReturnToMenu(Message);
}

void UJumperGameInstance::HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString)
{
	if (World && World != GetWorld())
	{
		return;
	}

	const FString Message = ErrorString.IsEmpty()
		? TEXT("Nie udało się przejść do kolejnej mapy.")
		: FString::Printf(TEXT("Nie udało się przejść do kolejnej mapy: %s"), *ErrorString);
	SetNetworkErrorAndReturnToMenu(Message);
}

void UJumperGameInstance::HandlePostLoadMap(UWorld* LoadedWorld)
{
	if (!LoadedWorld || LoadedWorld->GetGameInstance() != this)
	{
		return;
	}
	EnsureBackgroundMusicPlaying(LoadedWorld);
}

void UJumperGameInstance::EnsureBackgroundMusicPlaying(UWorld* InWorld)
{
	UWorld* World = InWorld ? InWorld : GetWorld();
	if (!World || !World->IsGameWorld() || World->GetGameInstance() != this || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (!BackgroundMusic)
	{
		return;
	}

	if (!IsValid(MusicAudioComponent))
	{
		const float InitialVolume = bMusicMuted ? 0.01f : FMath::Max(0.01f, MusicVolume);
		MusicAudioComponent = UGameplayStatics::SpawnSound2D(
			World,
			BackgroundMusic,
			InitialVolume,
			1.f,
			0.f,
			nullptr,
			/*bPersistAcrossLevelTransition=*/true,
			/*bAutoDestroy=*/false);

		if (IsValid(MusicAudioComponent))
		{
			MusicAudioComponent->bIsUISound = true;
		}
	}

	ApplyMusicAudioState();
}

void UJumperGameInstance::SetMusicVolume(float NewVolume)
{
	MusicVolume = FMath::Clamp(NewVolume, 0.f, 1.f);
	bMusicMuted = (MusicVolume <= KINDA_SMALL_NUMBER);

	if (!IsValid(MusicAudioComponent) && !bMusicMuted)
	{
		EnsureBackgroundMusicPlaying();
	}
	else
	{
		ApplyMusicAudioState();
	}
	OnMusicSettingsChanged.Broadcast(MusicVolume, bMusicMuted);
}

void UJumperGameInstance::AdjustMusicVolume(float Delta)
{
	const float BaseVolume = (bMusicMuted && MusicVolume <= KINDA_SMALL_NUMBER) ? 0.f : MusicVolume;
	const float Target = FMath::RoundToFloat(FMath::Clamp(BaseVolume + Delta, 0.f, 1.f) * 20.f) / 20.f;
	SetMusicVolume(Target);
}

void UJumperGameInstance::ToggleMusicMute()
{
	bMusicMuted = !bMusicMuted;
	if (!bMusicMuted && MusicVolume <= KINDA_SMALL_NUMBER)
	{
		MusicVolume = FMath::Max(0.1f, DefaultMusicVolume);
	}

	if (!IsValid(MusicAudioComponent) && !bMusicMuted)
	{
		EnsureBackgroundMusicPlaying();
	}
	else
	{
		ApplyMusicAudioState();
	}
	OnMusicSettingsChanged.Broadcast(MusicVolume, bMusicMuted);
}

void UJumperGameInstance::ApplyMusicAudioState()
{
	if (!IsValid(MusicAudioComponent))
	{
		return;
	}

	const bool bShouldPause = bMusicMuted || MusicVolume <= KINDA_SMALL_NUMBER;
	MusicAudioComponent->SetPaused(bShouldPause);
	if (!bShouldPause)
	{
		MusicAudioComponent->SetVolumeMultiplier(MusicVolume);
		if (!MusicAudioComponent->IsPlaying())
		{
			MusicAudioComponent->Play();
		}
	}
}
