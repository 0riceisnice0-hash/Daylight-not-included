# AUDIO status (handover, 16 Dec 00:00)

## Done and verified
- Code: `Source/DNI/Audio/DNIAudioSubsystem.h/.cpp`, merged in main (PR #5, d45e2c6, GREEN compile). World subsystem: PlaySfx / PlaySfx2D / static Sfx(), shared loop emitters (nearest few heard), Loop2D, music (Hearth, Lantern; base + layer), ambience (bed, drips, wind, resonance), bus volumes saved to GameUserSettings.ini `[DNI.Audio]`, per-name stats (`DNI.AudioStats`), log line per call.
- Adaptive: factory size (0..1) from loop emitters drives belt-hum voices/level, the music layer, and one Hearth->Lantern switch; quiet first minute; `Plant.FirstLight` chime after the first Plant.Wake of a world. Aliases for MACHINES/CROPS names (Planter_*, Harvester_*, UI_Click, ...).
- Sounds: `python Art/audio/make_sfx.py` (about 108 mono wavs) and `make_music.py` (4 stems), `dsp.py` shared; `loudness_report.py` -> `Art/audio/loudness_report.txt` (effects -18 LUFS, loops -26, ambience -26..-30, music -23/-26; UI low-passed at 7.5 kHz). Checked by script: no NaN/DC, loop seams fine.
- Import: `Art/audio/ue_import.py` ran in the 19:54 level build (110 sounds). In-game log at 19:45 and 19:55 showed ambience, music start and generator loops working with real assets, 0 missing.
- Listening pack: `Screenshots/_agents/AUDIO/listen/` (rebuild with `python Art/audio/make_listening_pack.py`).
- Callers wired by others: PLAYER, MACHINES, HOME, CROPS, BUILDER (helper), OPTICS (reported).

## NOT verified
- Nobody has listened to anything (no audio device here; tests run -nosound). Levels and character are judged by numbers only.
- `S_Plant_FirstLight` and `S_MirrorMotor_Turn` are not imported yet (need the next level build). The adaptive code has not been seen in a playthrough log.
- No log yet showing place / pick-up / step / coin / UI sounds in a real run.

## Next
1. Next INTEGRATOR level build, then read `LogDNIAudio PlaySfx ...` lines and `DNI.AudioStats` from the playthrough log; check for "unknown name" and "not imported" warnings.
2. Get UI wired (UI agent was sent the calls: UI.Click/Hover/Open/Close/Buy/Error/Notify, Goal.*, Order.*, SetBusVolume sliders). `DNIPlayerController` still plays S_Mirror_Grab/Set directly.
3. Have the user listen to the pack, then tune via `Content/Audio/sfx_overrides.json` (not staged for packaged builds yet) or the generator scripts. If synthesis sounds cheap, replace key sounds with CC0 samples recorded in Art/CREDITS.md.
4. Ship Source edits from `D:/DNI_wt/AUDIO` with `bash tools/pr.sh "..." --wait` and read the verdict text (not the exit code of a piped command).
