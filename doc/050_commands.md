# Yamagi Quake II Commands

This list explains all commands added by Yamagi Quake II. All of the
original clients (Vanilla Quake II) commands are still in place.


* **cycleweap <weapons>**: Cycles through the given weapons. Can be used
  to bind several weapons on one key. The list is provided as a list of
  weapon classnames separated by whitespaces. A weapon in the list is
  skipped if it is not a valid weapon classname, you do not own it in
  your inventory or you do not have enough ammo to use it.
  By quickly tapping the bound key, you can navigate the list faster.

* **gamemode <mode>**: Provides a convenient way to switch the game mode
  between `coop`, `dm` and `sp` without having to set three cvars the
  correct way. `?` prints the current mode.

* **listentities <class>**: Lists the coordinates of all entities of a
  given class.  Possible classes are `ammo`, `items`, `keys`, `monsters`
  and `weapons`. Multiple classes can be given, they're separated by
  whitespaces. The special class `all` lists the coordinates of all
  entities.

* **listmaps**: Lists available maps for the player to load. Maps from
  loaded pak files will be listed first followed by maps placed in
  the current game's maps folder.

* **ogg <cmd>**: Controls OGG/Vobis music playback. Commands are:
  * **info**: Print informations about the current track.
  * **mute**: Mute playback.
  * **play <num>**: Play track number <num>.
  * **skip**: Depending on the the value of `ogg_shuffle` skip back to
    the start of the current track, replay the last track or skip to
    another random track.
  * **stop**: Stop playback.
  * **toggle**: Pause or unpause playback.

* **playermodels**: Lists available multiplayer models.

* **playdemo <demoname>**: Plays a Quake 1 NetQuake demo from the active
  game's `demos` directory or game root. For the bundled demos, launch
  with `-game rerelease/id1` and run `playdemo demo1`, `playdemo demo2`
  or `playdemo demo3`.

* **prefweap <weapons>**: Similar to the cycleweap command, this will
  select the first weapon available in the priority list given. Useful
  to set a "panic button". E.g. the following will select your best
  shotgun: `prefweap weapon_supershotgun weapon_shotgun`.

* **spawnentity classname x y z <angle_x angle_y angle_z> <flags>**:
  Spawn new entity of `classname` at `x y z` coordinates.

* **spawnonstart classname**: Spawn new entity of `classname` at start point.

* **teleport <x y z>**: Teleports the player to the given coordinates.

* **viewpos**: Show player position.

* **vstr**: Inserts the current value of a variable as command text.

* **set** / **seta** / **setu** / **sets**: set cvar valu with different flags.

* **listlights**: Show lights style and dlights list.

## Jabot

* **autopilot start [destination]**: Take control of the current
  single-player client and follow loaded JABot navigation to a reachable
  exit, fighting visible hostile monsters along the way. Only active
  `trigger_once` and `trigger_multiple` exits, including those connected
  through trigger relays, are supported. If no exit can be walked into,
  the bot presses a button and rides the lift it operates into the exit,
  or presses the button of a closed door which is in the way. Only
  buttons activated by touch are supported, and a navigation node must be
  near enough to walk straight into the button. Shootable buttons, doors
  opened by triggers, keys and other objectives are not solved. If the
  previous map is unknown and multiple destinations are reachable,
  specify the destination map explicitly.
  Navigation files must use JABot's format and be present in the game
  directory's `navigation/` folder. The autopilot stops on failure or
  after a level transition.

* **autopilot stop**: Stop the autopilot and return control to the player.

* **sv makenodes**: Start creating a navigation file from scratch.

* **sv editnodes**: Modify the loaded navigation file.

* **sv savenodes**: Save nodes file

  Outside deathmatch, walking and swimming monsters that are patrolling or
  chasing also extend the navigation graph (flying ones don't), including
  an already loaded one.
  They only start once the graph has at least one node. The additions are
  stored by `sv savenodes` and when a level or game is saved. Node storage
  grows as needed; links remain limited to 16 per node. Navigation files with
  more than 2048 nodes cannot be loaded by older builds.

* **sv addbot <team> <name> <skin>**: Spawn a bot (consult ACEbot readme,
  it's just the same thing)

* **sv removebot <name>**: Remove a bot ("all" removes every bot in the map).
