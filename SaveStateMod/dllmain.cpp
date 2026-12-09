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

namespace raw_test
{
    constexpr std::size_t RAW_SIZE = 0xF100;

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
            if (just_pressed(VK_F1)) {
                raw_save(game_state);
                // coverage_report(game_state);
            }
            if (just_pressed(VK_F2)) {
                raw_load(game_state);
                // coverage_report(game_state);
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
		[](SignatureContainer &self) {},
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
        // Do not change this unless you want to target a UE4SS version
        // other than the one you're currently building with somehow.
        //ModIntendedSDKVersion = STR("2.6");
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