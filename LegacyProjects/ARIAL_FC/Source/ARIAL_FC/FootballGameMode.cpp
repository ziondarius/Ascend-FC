#include "FootballGameMode.h"
#include "FootballHUD.h"
#include "FootballPlayer.h"

AFootballGameMode::AFootballGameMode()
{
    DefaultPawnClass = AFootballPlayer::StaticClass();
    HUDClass = AFootballHUD::StaticClass();
}
