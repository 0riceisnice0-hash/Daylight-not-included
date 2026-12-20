# User brief, 20 Dec 2026 23:41 (pasted, verbatim). Supersedes the snowy look and single-character parts of user_brief_valley.md.

# Daylight Not Included: two people, one patch of sun

I read the valley handover. The scale is right. Keep the real 1:1 terrain and the distance between the ridge and the yard. The new idea is that I play **both people**: one running the mirror station up top, one running the farm below. I can switch between them instead of spending half the game taking a cable car every time I want to move the light. It's two sides of one job, not two separate campaigns.

## First, leave me with a known working build

Start with the handover from 23:40. Identify the three leftover processes it named against their logs/PIDs. If they're still abandoned and definitely yours, stop only those and release only their stale locks after checking nothing else owns them. Don't kill my game, a live editor, or any unrelated job. If ownership isn't clear, leave it alone and tell me. Verify the checkout and compile the current valley head; the handover says 36bf24f was the last clean compile and 89affbc was interrupted, so don't assume the latter works. Don't rewrite Git history over the raw terrain files. Keep cave builds, archives, character source and saves untouched.

Use /Game/Maps/Valley for all acceptance tests. Make me a clearly named Valley launcher or standalone build when ready. Don't quietly repoint the cave launcher. Put the compile, actual map name and test evidence in the handover so a grey test map can't accidentally get signed off as the real valley.

## Make it a fictional summer valley

Keep the terrain and the shape of the settlement, but our town is fictional. It's green, not snowy. The premise is that the ridge gets direct sunlight and the town sits in deep mountain shade during the useful hours. We don't have to recreate the actual Rjukan calendar. Get that lighting from the terrain and the chosen sun path, not by making the town look like night.

The snow is authored, so take it out of the terrain paint rules, roofs and tree materials. Give me grass and rock on the sunny slopes, green trees actually planted in the ground, a river, and a believable shaded yard where I can see my hands and the crops. The sunlit ridge should be brighter, not a white glare disc. Finish **the farm yard and the mirror station** as two places worth looking at. Give each a good view of the other, even if that means a simple spotting scope at the ridge. Don't rebuild every grey block in town or shrink the map. Keep the real distance. The switch solves the commute.

## Make the switch part of the game

Give me two named, authored human characters instead of character creation. I'd start with siblings: one took on the plot below, the other got the old mirror station running. Keep the story small and funny for now. A few radio exchanges will do more than a big cutscene. "Can you move the sun left?" "Your left or mine?" The farmer can ask for light; the ridge operator can see the target marker and get a clear landing readout. Asking doesn't rotate the mirror for you. When we add choices later, make them actual jobs or priorities, like sending the next patch to our greenhouse or the square.

In solo, one action switches control. Start the player in the yard, let them mark the target, switch to the ridge, aim the collector, then switch back and stand in the light they just sent down. Make the first switch show how far apart they are, but keep repeat switches fast and skippable. Each character stays where you left them with their own position, view and held item. One shared farm, world and progression. Neither character magically waters, harvests, walks somewhere or spends anything while you're away.

**Switching itself does not fast-forward anything or award progress.** During normal play, already working things keep working: a watered, lit plant can grow, belts can run, and an aimed mirror holds its physical angle. The sun can move away from that angle over time. Early on I can ask the other person to keep it in range, but in solo that's a cue to switch, not free invisible labour. Buy tracking later so I don't have to babysit the ridge forever. For the first tutorial, give me a stable window to learn it; don't make me switch every 15 seconds or stand still for five minutes.

For co-op the clean version is one player at the ridge and one at the farm, both in the same world. They can talk and work at the same time, and swap roles by agreement if we add that. Don't make an extra pair of characters or duplicate two versions of the farm. Make the two roles transferable, but prove solo first. If co-op isn't implemented in this build, say so instead of adding a fake multiplayer button.

## Fix the real blocker before dressing it up

Right now the ridge collector hits its own terrace and the valley hasn't grown a single verified tomato. Fix **that** first. Check the real incoming and outgoing rays, the mount height and line of sight on the actual terrain. Fix the landing point without making beams ignore terrain. Verify there's an actual planted bed in the yard. Aim light at it, move the light off it and back on, and confirm the lit patch matches which plants get credit. Test that wet-but-unlit and lit-but-dry plants don't grow. The grey-map hand mirror and watering tests didn't prove this.

The first run I want: new game in the summer yard → water the bed → radio the ridge → switch → aim → switch back → see the light and grow/pick a tomato → sell it. Put the starter sale point within the yard or directly next to it; don't run the first belt 60 metres across the public square. Reuse the mount, splitter, generator, harvester and unpowered belts for the next milestone, but prove a newly grown tomato can be harvested, conveyed and sold on this map without debug money or hand-loading before calling automation done.

## What I want back

Use the existing five-agent setup if available: terrain/art, character switching/save, optics, farm/progression, and an independent critic. Keep the critic blunt and specific. Don't spin up a new team just to make filler. Lead integrates and owns the final acceptance run.

Give me a playable Windows Valley Preview once that first loop works. Include one uncut clip from the yard showing the switch up, aim, switch back and the same patch landing, plus normal player-height stills from both places. Test save and continue from each character, preserving both positions and the mirror angle. Tell me what was scripted, what a person actually played, and what didn't work. I don't want another set of comparisons between two looks for the same empty yard. I want to see someone on a mountain send sunlight to someone growing tomatoes at the bottom.
