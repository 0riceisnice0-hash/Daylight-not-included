# ENVART status (environment art + lighting, valley)

## Done and seen
- (nothing seen in a picture yet)

## Done, not yet seen
- ADNIValleyLook (Source/DNI/Valley/DNIValleyLook.*, landed): real solar sun for 59.88 N (DayOfYear 40, SolarHour 12.3), shadowed
  directional (VSM; far cascades to 8 km for Low), sky atmosphere from sea level (-290 m), real-time sky light with DFAO and a cold snow
  bounce, thin blue height fog (start 150 m, max opacity 0.55), histogram auto exposure EV 0.5..3 + local exposure, winter grade, glare.
  Authority for the sun: GetSunDirection(). CVars dni.Sun.Day, dni.Sun.Hour, dni.Look.Style (0 natural / 1 calm), dni.Look.ValleyEV.
- ADNIValleyHouse (landed): kit house actor, both looks loaded, swap by dni.Look.Style; paint palette in linear (FaluRed, Ochre, White,
  DarkStain, GreyGreen, PaleYellow) via custom primitive data.
- Art/valley/env/env_mats.py (+ env_run.py, tools/env_mats.sh): /Game/Valley/Env M_V_* from CC0 scans (Poly Haven), MPC_DNI_Valley.Calm.
- Art/valley/env/env_testmap.py: /Game/Maps/EnvTest look-dev stand-in (NOT real terrain, NOT the game map).
- House kit (Blender, Art/valley/env/houses.py) in progress (helper).

## Next
- Materials build green -> test map -> first pictures (street in shade, ridge in sun) -> tune exposure/fog.
- Beam patch brightness in valley units (with OPTICS), collector/belt/hut looks, forest scatter, two-look comparison on the real map.
