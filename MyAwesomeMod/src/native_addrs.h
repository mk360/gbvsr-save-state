#pragma once

// Logs the module base and, for each listed UFunction, its native exec-thunk
// address and exe-relative offset. Call after Unreal is initialized
// (e.g. from on_unreal_init, or a hotkey).
void print_native_addresses();