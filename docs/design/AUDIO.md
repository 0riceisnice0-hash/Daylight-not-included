# AUDIO interface note

Owner: AUDIO. Code: `Source/DNI/Audio/DNIAudioSubsystem.h/.cpp`. Sounds are made by `Art/audio/make_audio.py` (numpy/scipy) into `Art/audio/sfx|music/*.wav`
and imported to `/Game/Sounds` by `Art/audio/ue_import.py` (run by the level build). Sounds not imported yet are skipped quietly, so you can call any name now.

## How to call (`#include "Audio/DNIAudioSubsystem.h"`)
```cpp
UDNIAudioSubsystem::Sfx(this, "Place.Wood", GetActorLocation());          // one-shot in the world (null-safe, any UObject with a world)
UDNIAudioSubsystem::Sfx2D(this, "UI.Click");                              // no position
UDNIAudioSubsystem* A = UDNIAudioSubsystem::Get(this);                    // or hold it: A->PlaySfx(Name, Loc, Volume=1, Pitch=1) / PlaySfx2D
A->SetLoopEmitter("Belt.Loop", this, 1.f);   // BeginPlay: this actor now hums. Intensity 0..1 drives volume (and pitch for Generator.Hum). Call again to change.
A->ClearLoopEmitter("Belt.Loop", this);      // EndPlay / machine stopped
A->SetLoop2D("Beam.Hum", bInBeam);           // local-player loops: Beam.Hum, Mirror.Creak (intensity = turn speed), Water.Pour
A->PulseActivity(0.2f);  A->PlayMusic("Music.Lantern");  A->SetDuck(0.3f);   // rarely needed
```
- Names use dots. Underscore aliases exist for MACHINES (`Machine_PowerOn`, `Harvester_Grab`, ...).
- Loops: only the nearest few emitters of each loop are heard (Belt.Loop: 3 voices), so 200 belts cost 3 voices. Register every belt; do not worry.
- One-shots cap themselves: per-name voice limit and minimum interval, global cap, and far ones are dropped. Spam freely (drag-build ticks, belt items).
- Every call is logged (`LogDNIAudio ... PlaySfx Place.Wood played|skipped(...)`). Console `DNI.AudioStats` lists counts per name. `dni.AudioLog 0` quiets it.
- Volume sliders (SAVEPERF / UI): `UDNIAudioSubsystem::SetBusVolume(EDNIAudioBus::Master|Sfx|Music|Ambience, 0..1)` and `GetBusVolume(Bus)`.
  Applies live and is stored in GameUserSettings.ini `[DNI.Audio]` by itself. Defaults 1, 1, 0.55, 0.8.
- Tuning without code: `Content/Audio/sfx_overrides.json` (Volume, PitchVar, MaxVoices, MinInterval, MaxDistance, Assets per name).

## Names
**Building (BUILDER, PLAYER):** `Place.Wood|Stone|Metal|Soil|Belt|Glass|Machine`, `PickUp.<same>`, `Build.Tick` (each drag-build cell), `Build.Deny`, `Build.Rotate`, `Build.Undo`.
**Belts and money:** `Belt.Loop` (loop emitter), `Belt.ItemDrop` (item lands on a belt), `Sell.Coin` (each coin), `Order.Register` (new order), `Order.Done`, `Goal.Step`, `Goal.Complete`.
**Machines (MACHINES):** `Harvester.Whirr` (loop emitter, while working), `Harvester.Servo`, `Harvester.Grab`, `Harvester.Drop`, `Generator.Hum` (loop emitter, intensity = output fraction; pitch rises),
`Generator.PowerUp|PowerDown`, `Power.Link`, `Battery.Full`, `Sprinkler.Spray` (loop emitter while spraying), `Lift.Loop` (loop emitter), `Lift.Arrive`.
**Light (OPTICS, PLAYER):** `Mirror.Grab`, `Mirror.Set`, `Mirror.Creak` (Loop2D during aim mode, intensity = how fast you turn it), `Beam.Hum` (Loop2D while the player stands in a beam).
**Crops (CROPS):** `Plant.Seed`, `Plant.Wake`, `Plant.Grow`, `Plant.Ripe`, `Plant.Pick`, `Water.Pour` (Loop2D while watering), `Water.Fill` (refill at the spring).
**UI (UI, PROGRESSION):** `UI.Click`, `UI.Hover`, `UI.Open`, `UI.Close`, `UI.Buy`, `UI.Error`, `UI.Notify`.
**Home (HOME):** `Bed.Rest` (one-shot), `Cat.Purr` (loop emitter while petted or near), `Cat.Meow`.
**Player (PLAYER):** `Step.Stone|Wood|Grass|Soil`, `Player.Land`, `Player.Jump`.
**Automatic:** cave bed, drips, wind, resonance (`Amb.*`), music `Music.Hearth` (starts 4 s after the world begins), `Music.Lantern`. Music ducks as actions happen and its second layer fades in.

Existing code that calls `DNIArt::Sound("S_...")` directly keeps working; new code should use names.

## Adaptive behaviour (automatic, nothing to call)
- `GetFactorySize()` 0..1 comes from the loop emitters registered (about 60 belts, 0.12 per harvester, 0.10 per generator, 0.04 per sprinkler). Belt hum goes from 1 to 3 voices and gets louder as it grows; the music layer fades in with it; past 0.6 the music crossfades from Hearth to Lantern once.
- First minute is quiet: music starts at 8 s with a 12 s fade at half level, easing to full by 2 min; ambience bed ramps up over 90 s; wind waits for 40 s.
- The first `Plant.Wake` in a world is followed 0.35 s later by `Plant.FirstLight` (rising music-box chime). Callers do nothing extra.
