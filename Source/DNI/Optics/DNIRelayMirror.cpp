#include "Optics/DNIRelayMirror.h"

#define LOCTEXT_NAMESPACE "DNIRelayMirror"

ADNIRelayMirror::ADNIRelayMirror()
{
	Reflectivity = 0.9f;
	PivotHeight = MaxPivot;
	bIsSpatiallyLoaded = false;
}

FText ADNIRelayMirror::GetAimTitle() const
{
	return LOCTEXT("Title", "Rooftop relay");
}

#undef LOCTEXT_NAMESPACE
