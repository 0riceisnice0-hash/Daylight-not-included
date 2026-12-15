# Art credits

Only the fonts listed under "Fonts" were downloaded. Apart from the images listed under "Generated images" every mesh and texture is made by
the scripts in `Art/scripts`, `Art/cave` and `Art/character`:
meshes with Blender 4.1 and numpy, textures painted procedurally in numpy (`textures.py`).

Lettering on the sign, bed label, crate, barrel, soil bags and mirror uses Blender's built-in text font, converted to mesh.
The papers on the notice board, and all words on screen, use the fonts below.

Rebuild everything: `Art/scripts/all.sh` in Git Bash (Blender at `D:\blender\blender.exe`).

## Generated images

- `textures/T_Cavern_M.png`, `textures/T_Cavern_N.png`: from `cave/ref/rock_neutral.png`, generated with ChatGPT (Codex CLI), then evened out,
  contrast raised and seams blended by `cave/rock_texture.py`. Prompt: "Seamless tileable texture of stylised hand-painted cave rock seen straight
  on, for a 3D game. Broad chiselled planes and soft facets of different sizes, a few thin shallow cracks, gentle painterly brush strokes. Neutral
  mid grey only, no colour, no layers or bands, no moss, no specks or gravel. Very even flat lighting with low contrast, no cast shadows, no
  highlights, no vignette. Fills the whole square edge to edge; left edge matches right edge and top matches bottom. No text."
- `textures/T_Earth_BC.png`: from `cave/ref/earth.png`, generated with ChatGPT (Codex CLI), then evened out and seams blended by `cave/earth_texture.py`.
  Prompt: "Seamless tileable texture of packed cave earth seen straight from above, stylised and hand-painted for a 3D game. Warm mid brown trodden
  soil with soft broad patches of slightly darker damp earth and slightly paler dry dust, a few shallow scuffs and a very few small flat stones half
  buried and nearly the same brown as the soil. Calm and quiet, low contrast, no white pebbles, no dots, no grass, no roots. Very even flat lighting,
  no cast shadows, no vignette. Fills the whole square edge to edge; left edge matches right edge and top matches bottom. No text."
- `export/character/papers/T_Paper_Listing.png`: the photograph on it is `character/ref/listing_photo.png`, generated with ChatGPT (Codex CLI), cropped;
  everything else on the sheet is drawn by `character/paper.py`. Prompt: "A faded, slightly overexposed 1950s estate agent's photograph, black and
  white with a warm sepia cast, landscape format subject filling the square frame: the inside of a large empty rocky cave, with one narrow crack in the
  ceiling letting in a single thin shaft of daylight on bare earth. A cheap garden chair and a small potted plant have been placed in the patch of light
  to make it look inviting. Deadpan, badly framed, flash falloff at the edges. No people, no text, no border."
- `character/ref/farmer_concept_1.png`: generated with ChatGPT (Codex CLI) as a reference for the farmer. Not shipped in the game.

## Fonts

Downloaded from the Google Fonts repository (github.com/google/fonts), all under the SIL Open Font License 1.1. The files are in `Content/Fonts`,
renamed, with each licence text beside them, and ship with the game.

- Barlow Condensed Medium and Bold: `Barlow-*.ttf`, licence `Barlow-OFL.txt`. Labels and body text.
- Saira Stencil One: `Stencil.ttf`, `Stencil-OFL.txt`. Titles.
- Courier Prime Regular and Bold: `Typed*.ttf`, `Typed-OFL.txt`. Mrs Finch.
- Kalam: `Neat.ttf`, `Neat-OFL.txt`. Dot.
- Gochi Hand: `Scrawl.ttf`, `Scrawl-OFL.txt`. Pim.

## Factory (Art/factory)
Nothing downloaded. Meshes: `factory.py` (Blender). Belt rubber textures: `textures.py` (numpy). All sounds: `sounds.py`, synthesised in numpy,
no samples. Lettering again uses Blender's built-in font, converted to mesh. Rebuild: `Art/factory/all.sh`. Shape previews: `preview.py`.

Plant, water and mirror sounds (`Art/tools/sounds/S_*.wav`): `Art/tools/sounds.py`, synthesised in numpy. Nothing recorded, nothing downloaded.

## Beta 2 audio (`Art/audio/`)
Nothing downloaded or recorded. Every new sound effect, the cave ambience and both music loops (Hearth, Lantern) are synthesised and composed
in Python with numpy and scipy: `Art/audio/dsp.py`, `make_sfx.py`, `make_music.py`. Output wavs are in `Art/audio/sfx` and `Art/audio/music`, imported by `ue_import.py`.
The Beta 1 sounds (`S_Plant_*`, `S_Water_Fill`, `S_Mirror_Grab/Set`, `S_Fac_*`) are untouched and still made by `Art/tools/sounds.py` and `Art/factory/sounds.py`.
