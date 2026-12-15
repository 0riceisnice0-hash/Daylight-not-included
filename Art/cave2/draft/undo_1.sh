#!/bin/sh
# Puts back the files as they were before stage 1 (sun, glare, beams).
cd "$(dirname "$0")/../../.." && cp Art/cave2/draft/before_1/DNI* Source/DNI/Optics/ && cp Art/cave2/draft/before_1/materials_light.py tools/ && touch Source/DNI/Optics/DNIBeamVisuals.* Source/DNI/Optics/DNILightingRig.* && echo "stage 1 undone"
