# New maps: what they need

An analysis, no feature yet. Question: can this port have floors that are not
on the disc, and what does each one cost? Answer: yes. Nothing in the engine
ties a floor to the disc's files beyond the pieces listed here, and all of them
are plain data. The work is a small file format, a loader that puts that data
into the managers, an exporter from a 3D editor, and then the maps themselves.

## What a floor is made of

| Piece | Read by | For a new map |
|---|---|---|
| Picture: meshes, textures, lights, fog | scene graph (`scene_graph.hpp`), `LIGHTCTRL` | An `.obj` or `.glb` with pictures, drawn as `GeometryData` + `FormImage`, like the models of the Ember Crypt |
| Collision: a list of triangles with a kind (floor, wall, players' limit) | `HitLandManager`, `CollisionWorld` | The same file: objects named `floor_*`, `wall_*`, `limit_*`. About 500 to 3000 triangles a floor |
| Camera boxes: where the camera may go in each room | `CameraManager` (`beCameraBoxData`) | One box a room, with height and angle |
| Player points: arrival by entry number | `PLAYERPOINT` | Four places and a heading for each entry |
| Generators: place, start and refill rule, wave, drops | `GeneraterManager` | A table, as `expeditions.cpp` has today |
| Doors, buttons, chests, pads, recorders, gates | models `g_*` with their hit scripts | Models of the disc, placed anew. A model that the host stage lacks comes with the donor loader (`load_donor_families`) |
| Floor fields that start something ("mats") | Lua 4 scripts of the stage | C++ functions, as the own dungeons do now, or a small list "field, action" |
| Minimap | `j_map` picture and the recorder's flag | Drawn from the floor triangles by the port |
| Music, sound | names of the disc's songs | Any song of the disc; new songs need a player for own files |
| Flags: opened chests, beaten bosses | `Engine::flags` | A range of its own, put aside like the own dungeons' |

## How it would work

1. **Host stage.** Every stage also brings the tables, the HUD, the player's
   scripts and sounds. A new map loads a small stage of the disc as its host,
   does not draw the host's room and takes its collision away. The port then
   adds its own room. The Ember Crypt and the further dungeons already do the
   two hardest parts of this: enemies of other stages and state that is put
   aside and comes back.
2. **Map file.** `maps/<name>/map.json` (rooms, points, waves, doors, fields,
   light, song) beside `map.glb` or `.obj`. Read once, checked strictly, and
   refused with a message rather than half loaded.
3. **Determinism.** Collision is simulation: on LAN every machine needs the
   same bytes. The map's hash joins the LAN handshake, and save states keep
   the map's name and hash. Picture and light stay presentation.
4. **Editor.** Blender is enough: a template file with the naming rules and
   the game's scale (a player is about 10 units high, a corridor 40 wide, a
   hall 160), and one export script. No editor of our own is needed.

## Steps and risk

| Step | Result | Risk |
|---|---|---|
| 1. One test room: own collision and mesh over a host stage | A room to walk in, offline | Medium: the host's collision must go completely, and falling out must be caught |
| 2. Cameras, points, waves, a boss from the file | A playable dungeon, on Agumon's list | Low: the same calls as `expeditions.cpp` |
| 3. Doors, buttons, chests, Heal Pad, gate home | A dungeon with a way through | Medium: their scripts expect the stage's own names and numbers |
| 4. LAN, save states, minimap | Complete | Low to medium |
| 5. Blender template and export script, a guide | Others can make maps | Low |
| 6. Outdoor areas and lobbies with people and talks | More than dungeons | High: scenes, talks and shops are scripts of their stages |

Steps 1 and 2 decide everything; they should be one small prototype.

## Between "same floor" and "new floor"

These need no map file and already make a known floor feel new. They are good
to mix with real new maps:

- parts of a floor, with walls in the doorways (the Ember Crypt);
- the same floor in the other direction, or mirrored: mirroring needs the
  mesh, the collision and every place turned, which the steps above give;
- other textures for walls and floor (recolouring by hue works for scenery
  as it does for `foe_looks.cpp`), light, fog and music;
- floors in a row: a run of three or more with one reward at the end;
- rooms of several floors joined to a new layout, which needs step 1.

## Who makes what

- **Programming:** steps 1 to 5.
- **Art:** each map needs a mesh with textures and a separate, simpler
  collision mesh. Low-poly work: the disc's floors have few thousand triangles
  and 64 to 256 pixel textures. Packs with a free licence (CC0) fit this style
  and may be shipped with the port; models from other commercial games may not.
- **Design:** the plan of rooms, waves and rewards, one page a dungeon.
