# AUDIO status (15 Dec, Beta 2)

## Done and verified
- Synthesis scripts run clean: `python Art/audio/make_sfx.py` (105 mono wavs in `Art/audio/sfx`) and `python Art/audio/make_music.py` (Hearth and Lantern, base + layer stems, stereo, in `Art/audio/music`).
  Checked by script: no NaN, no DC offset, loop seams within normal sample steps (belt, generator, harvester, purr, creak, pour, spray, ambience bed, music stems).
- `docs/design/AUDIO.md` has the API and every name. MACHINES was told the loop calls.

- Loudness pass done (`Art/audio/loudness_report.py`, results in `Art/audio/loudness_report.txt`): one-shots about -18 LUFS momentary (steps and build ticks -24), loops -26, ambience -26..-30, music base -23 / layer -26 integrated. Soft limiter keeps every peak under -0.3 dBFS. UI sounds low-passed at 7.5 kHz (0.00% energy above 8 kHz).
- Listening pack for a human: `Screenshots/_agents/AUDIO/listen/` (music_Hearth_x2.mp3, music_Lantern_x2.mp3 = base only then base+layer; highlights.mp3 with 29 effects and highlights.txt). Rebuild with `python Art/audio/make_listening_pack.py`.
- Added `Bed.Rest` (S_Bed_Rest) for HOME.
- Callers seen in Source: PLAYER (steps, jump, land, water fill), MACHINES (links), HOME (bed), CROPS (place soil, plants), BUILDER (DNIBuildable). OPTICS wired Mirror.Grab/Set, Mirror.Creak, Beam.Hum, Place.Glass (reported, compiling). UI was sent the exact calls (not wired yet).

## In the source, NOT yet verified
- `Source/DNI/Audio/DNIAudioSubsystem.h/.cpp` (world subsystem: PlaySfx, PlaySfx2D, shared loop emitters, Loop2D, music with activity ducking and a layer, ambience, bus volumes saved to GameUserSettings.ini, per-name stats, `DNI.AudioStats`).
  The last full compile failed in other agents' files (DNIHomeCritters, DNILens, DNIOpticsSubsystem), with no error reported in the Audio files, but that proves little: the build may have stopped before reaching them. Needs a green compile.
- `Art/audio/ue_import.py` (build_level already runs it). Not yet run in the editor.
- Nothing has been listened to (no audio device for me): the sounds are checked by numbers and design only. Needs a human ear.

- Level build 19:54 imported 110 sounds (log "ue_import (audio): 110 sounds imported"); in-game log shows the subsystem running with real assets: Amb.Drip x12, Amb.Wind x2, Amb.Resonance x1, music starts, Generator loops, no missing assets. Added aliases Planter_Plant, Planter_Load (CROPS/MACHINES used them).

## Next
1. Green compile, then level build (INTEGRATOR), then a playthrough with `-log` to read the `PlaySfx ... played|skipped` lines and `DNI.AudioStats`.
2. Ask callers to wire the names: BUILDER (Place/PickUp/Build.Tick/Belt.*/Sell.Coin), PLAYER (Step.*), CROPS (Plant.*, Water.*), UI (UI.*, bus sliders via SetBusVolume), HOME (Cat.*), OPTICS (Mirror.*, Beam.Hum).
3. Existing `DNIArt::Sound("S_Plant_*")` calls keep working.
4. Ear-tuning of levels via `Content/Audio/sfx_overrides.json` once someone has listened.
