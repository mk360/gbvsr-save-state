## GBVSR Save State Mod
A mod that implements save states in GBVSR's Training Mode.

## How to install it
- Download the zip from the [releases page](https://github.com/mk360/gbvsr-save-state/releases)
- Extract it at the location where your `GBVSR-Win64-Shipping.exe` is.
- Profit.

## Controls
Make sure to disable Taunts beforehand.
- Press the Taunt input to save a state (H+U).
- Load the state with Down+H+U.
That's it.

## Known issues
- Saving a state during an entity spawn (fireball, Luminiera, traps) will make the related skills unusable (you can use the technical input to "unstick" the specials).
- Saving a state during a cinematic then reloading it will cause cutscenes to overlap and break character poses.
- Bravery Points aren't properly restored.

## Potential conflict with the Frame Meter mod
- Because this mod uses a more recent version of the UE4SS framework used to power both mods, the Frame Meter mod might not work as well. Please back up all its files before trying this mod out.

## To do
- Add a UI notification to report the save/load success/failure.

## Credits
- [agersant](https://github.com/agersant)'s work has proven invaluable to this mod. It gave me a stepping stone to stand on while I researched deeper on how to build a save state.
