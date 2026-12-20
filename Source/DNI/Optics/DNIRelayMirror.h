// The rooftop relay: a tall mirror for passing a ridge beam on round roofs and down streets. Clean silvered glass (0.9, not the cave's tier
// upgrade), head 1.95 m up so it clears a roof ridge or parapet when bolted to a roof or terrace, and it never streams out. Otherwise a
// mirror: E to aim (the camera flies to it, the beam goes to the crosshair). FARM prices it and puts it in the build menu.
#pragma once

#include "Optics/DNIMirror.h"
#include "DNIRelayMirror.generated.h"

UCLASS()
class DNI_API ADNIRelayMirror : public ADNIMirror
{
	GENERATED_BODY()

public:
	ADNIRelayMirror();
	virtual FText GetAimTitle() const override;
};
