# The user's valley pivot brief (20 Dec 2026 ~22:45), verbatim. SOURCE OF TRUTH for the Valley build.

# Daylight Not Included: the valley pivot

I want to change the game, not do another pass on the cave. The new game is about a town at the bottom of a Norwegian valley that doesn’t get direct sun in winter. The mountains get sunlight. The town doesn’t. You build mirrors on the ridges and beam it down. You start by trying to grow a few tomatoes and end up building ridiculous infrastructure that can deliver daylight across the whole valley.

Rjukan actually does this: its mountainside mirrors are about 450 metres above the town square. That’s the inspiration and the scale I’m after. I don’t want a little mountain backdrop or a 100-metre level pretending to be an open world. I want to look up from the square, see the ridge I’m aiming from, then go up there and see what I’ve built below. The thing I want from Moon Sweepers is that feeling of starting tiny when there’s a stupid amount of space to grow into.

## Start from the actual project

Read CLAUDE.md, the latest HANDOVER.md, the current process and area status docs, and PLAYTEST.md. Verify the local checkout, tools and last playable package before assuming the docs are current. The old handovers disagree about the merge train, the runner map and whether belts need power. Check the code and current process instead of reviving the oldest instructions. The handover says some runner fixes were already done on 20 Dec; check before redoing them.

Stay in UE 5.9 and the existing C++ project. Work on a separate valley branch and map, with separate save slots. Don’t overwrite my saves, previous builds, Archive/v1, the original launcher, or Art/character_astra. Don’t add hosted CI. Use the project’s local compile, play and package workflow. Don’t close or grab focus from my running game. This brief replaces the cave direction, not the care we took with the project.

Keep what works: the light solver and mirror controls, planting, water, satisfying picking and regrowth, hotbar, build/undo, belts and the parts of the factory and save system that transfer. Keep the movement and camera fixes. Retire the cave level and its tutorial, ceiling crack, forced green boxes, lift-dependent progression and random decor from the new route. Don’t delete them from the archive. Update the project brief so the next agent doesn’t spend a day polishing the cave again.

## Build the actual valley first

Use real Rjukan elevation data at 1:1 horizontal and vertical scale across a multi-kilometre stretch, including the town floor, both slopes and the usable sunny ridgeline. Start with the real terrain and road/river relationships where permitted. Fictionalise the buildings and change local plots where the game needs them. Verify and record the exact dataset, commercial-use terms and attribution before committing it; don’t assume every free download or map layer is cleared for Steam. Use a replaceable stand-in if needed, label it honestly and don’t call it real terrain.

I don’t want every house built before I can play. Import the full landscape first. Finish one street, one market square or yard and one ridge installation. Make sure there’s real room for huge greenhouse blocks, long conveyor bridges, rows of mirrors and a proper factory yard later. Don’t flatten the whole valley to make the building grid work. Use terraces, foundations and a few big buildable stretches. Give me a quick way between the first ridge and town so the scale feels impressive rather than making every adjustment a commute.

## Make daylight the thing I’m building with

Start in the shaded town with the ridge visibly in sunlight. Give me a small plot, a watering can, seeds, a handheld mirror and one rusty ridge collector I can control from the yard. I aim the collector into the yard, then redirect that patch with the hand mirror onto the watered tomatoes. Make that first catch obvious and satisfying. Don’t make me hold perfectly still for five minutes. Aim for visible growth in seconds and a ripe first crop after roughly half a minute of good light; keep the control intuitive without making it auto-solve.

Sell the first crop at the market yard. That pays for a mount so I can leave the mirror running. Then let me add a rooftop relay, a splitter, a generator and harvester, and an unpowered belt to the sell chute. The generator powers the harvester, not the belt. The scale comes from what I can do next: build more collectors, route light round roofs, hold a patch in place as the sun moves, split a limited beam between growing and power, and eventually service whole streets or production yards. Save prisms and specialist crops until the basic loop is good. Sketch the bigger progression now, but don’t fill the build menu with untested machines.

The gameplay ray, visible beam and credited light must agree. Terrain and structures block light; keep readable plant occlusion too. Test a beam from the ridge hitting a receiver in town, a receiver redirecting it precisely, and an obstacle actually cutting it off. Test that long routes still work when the ridge is outside the nearest streamed area; don’t let streaming silently switch the sun off. Keep aim and the landing patch readable on Medium and High without relying on a giant glowing cone.

Solo gets the same progression and tools. Co-op should let one person adjust collection while another extends a rooftop route or the factory, without requiring someone to hold a mirror. Don’t divert this build into networking if the solo route isn’t working yet.

## What it should look like

Real geography and convincing materials, with some stylisation in the people, silhouettes and colour. The first look should be a winter-blue town in shade, sunny peaks above it, painted timber houses, then one moving patch of warm daylight hitting the street and turning a tomato bed vivid green. The town must still be readable without the beam. The mirrors should look like equipment bolted to the terrain, the belts like rubber moving over rollers, and the huts like somebody actually built them. No orange/yellow/teal toy trim on everything, no glowing shit added to make empty space look busy, no blinding white fog, and no weird dirty first-person hands. If the grip doesn’t look believable, hide the hand for now.

Use good existing or properly licensed assets where they get us there faster. Use procedural work where it helps with repetition and placement, not as an excuse to make every prop from primitives. Use image generation only if it actually solves an asset or reference problem; I’m not prescribing it. Compare the same street and ridge viewpoints under the same sun: one more naturalistic, one with calmer surfaces and slightly simplified shapes. Compare the actual scenes, not two gravel textures. My starting preference is realistic terrain and lighting with restrained stylisation elsewhere.

## Run five Opus agents and give me something I can play

One lead integrates. Use five Opus agents: **terrain and town layout; environment art and lighting; optics and controls; farming, factory and progression; independent critic and playtest.** Each can use one Sonnet helper and Haiku helpers as needed. Give each clear ownership. The critic doesn’t sign off their own work. I want them to be blunt about specific things that look cheap or play badly, and to say when something is genuinely sick. No one gets to call it good just because it compiled.

Deliver two separate proofs. **Visual:** show real player-height captures from the street and the ridge, plus an uncut clip of aiming the sunlight off the plants and back on. Include one close shot and one wide shot that actually sells the size. **Playable:** fresh save, first manual harvest and sale, mount purchased and placed, then a newly grown tomato picked by the powered harvester, carried flat → ramp → flat, deposited into the chute, and credited to the wallet, with no hand-loading. Block the generator and show that new harvesting stops while fruit already on the unpowered belt keeps moving. Test save/continue and jump/landing on the new map. Record which build/map/preset ran, actual performance at 1080p Medium and High on my machine if available, and whether it was scripted or played by a person. No debug money in the fresh-save proof.

Put a standalone Windows Valley Preview in a new Builds folder if it passes. If packaging or a proof fails, show the actual runnable state and what failed. Don’t pretend a Blender render, a contact sheet, a successful manual sale or a script on an old map proves the whole thing. I don’t need to wait for the valley to be finished. I need to play the first bit and look up at the ridge thinking: fuck, I could build something massive here.
