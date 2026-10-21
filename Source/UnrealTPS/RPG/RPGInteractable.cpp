#include "RPGInteractable.h"
bool IRPGInteractable::CanInteract_Implementation(APawn* Interactor) const { return Interactor != nullptr; }
void IRPGInteractable::Interact_Implementation(APawn* Interactor) {}
FString IRPGInteractable::GetInteractionText_Implementation(APawn* Interactor) const { return TEXT("[F] 상호작용"); }
