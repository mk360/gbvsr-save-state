#include <stdio.h>
#include <SigScanner/SinglePassSigScanner.hpp>
#include <polyhook2/Detour/x64Detour.hpp>
#include <Mod/CppUserModBase.hpp>

#include "src/game.h"
#include "src/dump.h"
#include "Windows.h"
#include "src/save_state_json.h"

static std::unique_ptr<PLH::x64Detour> update_battle_detour = nullptr;
static uint64_t update_battle_original;
static int g_dump_seq = 0;

#include <cstdint>
#include <cstring>
#include <string>
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

namespace pad_cmd
{
    constexpr uint16_t BTN_H    = 0x0040;
    constexpr uint16_t BTN_U    = 0x0080;
    constexpr uint16_t DIR_MASK = 0x000F;
    constexpr uint16_t DIR_DOWN = 0x0002;

    enum class Command { None, Save, Load };

    struct SideState
    {
        bool     combo_held  = false;
        uint16_t last_logged = 0xFFFF;
    };
    static SideState g_side[2];

    uint16_t latest_pad_input(int side)
    {
        static const uintptr_t mgr = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)) + 0x5A12DA0;
        auto* buf  = reinterpret_cast<const uint16_t*>(mgr + 0x768);
        int   head = *reinterpret_cast<const int*>(mgr + 0x7C0 + side * 4);
        return buf[side * 22 + (head + 21) % 22];
    }

    Command poll(int side)
    {
        constexpr uint16_t COMBO = BTN_H | BTN_U;
        if (COMBO == 0) return Command::None;

        const uint16_t in   = latest_pad_input(side);
        const bool     held = (in & COMBO) == COMBO;
        const bool     edge = held && !g_side[side].combo_held;
        g_side[side].combo_held = held;
        if (!edge) return Command::None;

        const uint16_t dir = in & DIR_MASK;
        if (dir == 0)               return Command::Save;
        if (dir == DIR_DOWN)        return Command::Load;
        return Command::None;
    }

    // Temporary: logs each new input value so you can read off the button bits.
    void log_changes(int side)
    {
        const uint16_t in = latest_pad_input(side);
        if (in != g_side[side].last_logged)
        {
            g_side[side].last_logged = in;
            RC::Output::send(STR("[pad] side {} input {:04X}\n"), side, in);
        }
    }
}

namespace raw_test
{
    constexpr std::size_t RAW_SIZE = 0x546A0;

    struct Side
    {
        void* chr = nullptr;
        int32_t character_id = -1;
        std::array<std::uint8_t, RAW_SIZE> bytes{};
    };

    bool valid = false;
    Side sides[2];

    std::wstring name_at(const std::uint8_t* p, std::size_t off)
    {
        const char* s = reinterpret_cast<const char*>(p + off);
        std::string n(s, strnlen(s, 32));
        return std::wstring(n.begin(), n.end());
    }

    void log_state(const wchar_t* label, int side, const std::uint8_t* p)
    {
        std::int32_t sprite_frame, sprite_index;
        std::memcpy(&sprite_frame, p + 0xFC0, 4);
        std::memcpy(&sprite_index, p + 0xFCC, 4);
        RC::Output::send(STR("[RawTest] {} p{}: action={} sprite={} sprite_index={} sprite_frame={}\n"),
                         label, side + 1, name_at(p, 0x4050), name_at(p, 0xFA0), sprite_index, sprite_frame);
    }
}

static void raw_save(AREDGameState_Battle* game_state)
{
    using namespace raw_test;
    for (int t = 0; t < 2; ++t)
    {
        auto* chr = game_state->battle->teams[t].main_player_object;
        if (!chr)
        {
            RC::Output::send(STR("[RawTest] save failed: side {} has no character\n"), t + 1);
            valid = false;
            return;
        }
        sides[t].chr = chr;
        sides[t].character_id = chr->character_id;
        std::memcpy(sides[t].bytes.data(), chr, RAW_SIZE);
        log_state(STR("saved "), t, sides[t].bytes.data());
    }
    valid = true;
}

static void raw_load(AREDGameState_Battle* game_state)
{
    using namespace raw_test;
    if (!valid)
    {
        RC::Output::send(STR("[RawTest] nothing saved\n"));
        return;
    }

    // Refuse unless both sides are the very same character objects as at save time.
    for (int t = 0; t < 2; ++t)
    {
        auto* chr = game_state->battle->teams[t].main_player_object;
        if (chr != sides[t].chr || chr->character_id != sides[t].character_id)
        {
            RC::Output::send(STR("[RawTest] load refused: side {} character changed since save\n"), t + 1);
            return;
        }
    }

    for (int t = 0; t < 2; ++t)
    {
        auto* chr = game_state->battle->teams[t].main_player_object;
        // log_state(STR("before"), t, reinterpret_cast<const std::uint8_t*>(chr));
        std::memcpy(chr, sides[t].bytes.data(), RAW_SIZE);
        // log_state(STR("loaded"), t, reinterpret_cast<const std::uint8_t*>(chr));
    }
}

void update_battle(AREDGameState_Battle *game_state, float delta_time)
{
    using UpdateBattle_sig = void (*)(AREDGameState_Battle *, float);
    ((UpdateBattle_sig)update_battle_original)(game_state, delta_time);

    if (is_allowed())
    {
        try {
            for (int side = 0; side < 2; ++side)
            {
                // pad_cmd::log_changes(side);                 // remove once the bits are known
                switch (pad_cmd::poll(side))
                {
                case pad_cmd::Command::Save:
                    raw_save(game_state);
                    break;
                case pad_cmd::Command::Load:
                    raw_load(game_state);
                    break;
                default: break;
                }
            }
        } catch (const std::exception& e)
        {
            std::string what = e.what();
            RC::Output::send(STR("[MyMod] exception: {}\n"), std::wstring(what.begin(), what.end()));
        }
	}
}

std::unique_ptr<PLH::x64Detour> setup_detour(uint64_t callback, uint64_t *trampoline, const char *signature)
{
	std::unique_ptr<PLH::x64Detour> detour = nullptr;

	SignatureContainer signature_container{
		{{signature}},
		[&](const SignatureContainer &self)
		{
			detour = std::make_unique<PLH::x64Detour>(
				(uint64_t)self.get_match_address(),
				callback,
				trampoline);
			detour->hook();
			return true;
		},
		[](SignatureContainer ) {},
	};
	SinglePassScanner::SignatureContainerMap signature_containers = {
		{ScanTarget::MainExe, {signature_container}},
	};
	SinglePassScanner::start_scan(signature_containers);

	return detour;
}

class SaveStateMod : public RC::CppUserModBase
{
public:
    SaveStateMod() : CppUserModBase()
    {
        ModName = STR("GBVSR Save State Mod");
        ModVersion = STR("0.1");
        ModDescription = STR("A mod implementing Save States in GBVSR");
        ModAuthors = STR("TonionTheOnion");
    }

    ~SaveStateMod() override
    {
    }
    void on_unreal_init() override
    {
        update_battle_detour = setup_detour((uint64_t)&update_battle, &update_battle_original, "40 56 57 41 54 41 55 48 83 EC 68 80 B9 ?? ?? 00 00 01 48 8B F1 44 0F 29 44 24");
    }
};

#define MY_AWESOME_MOD_API __declspec(dllexport)
extern "C"
{
    MY_AWESOME_MOD_API RC::CppUserModBase* start_mod()
    {
        return new SaveStateMod();
    }

    MY_AWESOME_MOD_API void uninstall_mod(RC::CppUserModBase* mod)
    {
        delete mod;
    }
}