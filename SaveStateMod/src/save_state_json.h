#pragma once

// PLACEHOLDER: replace with the header that defines AREDGameState_Battle,
// the character struct (character_id, action_id, slowdown_remaining) and its `skills` ARRAY_FIELD.
#include <type_traits>
#include "game.h"

// F9: writes both characters' known fields to test_state.json (game's working dir).
// F10: reads test_state.json, validates everything, then writes it back to memory.
// Both must be called on the game thread (e.g. from the update_battle detour) and only in training mode.
bool save_state_json(AREDGameState_Battle* game_state);
bool load_state_json(AREDGameState_Battle* game_state);
void print_pawn_locations();