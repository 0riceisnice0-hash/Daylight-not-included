# Generating images with the user's ChatGPT account

The user asked for ChatGPT image generation to be used for textures and references. It runs through OpenAI's Codex CLI and spends their allowance.

    sh tools/genimage.sh <output.png> "<description>" [reference.png]

- About a minute per image, roughly 1254 x 1254 RGB, no transparency. Hard limit of 40 images for the whole project; aim for 8 or fewer per role.
- Good for: rock and fabric base colour, concept sheets, poster and label art, icon painting. Pass a reference to keep a set consistent.
- Not good for: normal or ORM maps (derive those yourself), exact text (add real fonts), or guaranteed tiling. Check a 2x2 repeat and repair
  the seam before using one as a tiling texture.
- Never ask for an existing character, brand or a named artist's style. Describe what you want.
- Look at every image before using it, and record each one that ships in `Art/CREDITS.md` as "generated with ChatGPT (Codex CLI)", with its prompt.
- If it fails or hits a limit, carry on without it. Nothing may depend on this to build the game.
