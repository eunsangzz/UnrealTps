#include "RPGPlayerState.h"
#include "RPGProgressionComponent.h"

ARPGPlayerState::ARPGPlayerState()
{
	Progression = CreateDefaultSubobject<URPGProgressionComponent>(TEXT("Progression"));
}
