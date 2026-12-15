#include "Player/DNIGameMode.h"

#include "Player/DNICharacter.h"
#include "Player/DNIHUD.h"
#include "Player/DNIPlayerController.h"

ADNIGameMode::ADNIGameMode()
{
	DefaultPawnClass = ADNICharacter::StaticClass();
	PlayerControllerClass = ADNIPlayerController::StaticClass();
	HUDClass = ADNIHUD::StaticClass();
}
