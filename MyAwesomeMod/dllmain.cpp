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

void dump_characters(AREDGameState_Battle *game_state)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::create_directories("cooldown_dumps", ec);   // relative to the game's working dir (normally ...\Binaries\Win64)

    const int seq = g_dump_seq++;
    for (int t = 0; t < 2; ++t)
    {
        auto* chr = game_state->battle->teams[t].main_player_object;
        if (!chr) continue;

        const std::string path =
            std::format("cooldown_dumps/{:03}_p{}_id{}.bin", seq, t + 1, chr->character_id);

        dump_memory(chr, 0x12000, path);   // <-- adjust the argument types to match your dump_memory signature

        RC::Output::send(STR("[CoolDump] seq={} p{} id={} addr={:p}\n"),
                         seq, t + 1, chr->character_id, static_cast<void*>(chr));
    }
}

void update_battle(AREDGameState_Battle *game_state, float delta_time)
{
    using UpdateBattle_sig = void (*)(AREDGameState_Battle *, float);
    ((UpdateBattle_sig)update_battle_original)(game_state, delta_time);

    if (is_allowed())
    {
        try {
            if (just_pressed(VK_F7))
            {
                printf("Character 1: %p\n", (void *)game_state->battle->teams[0].main_player_object);
                printf("Character 2: %p\n", (void *)game_state->battle->teams[1].main_player_object);
                print_pawn_locations();
                printf("Character IDs: %d and %d\n", game_state->battle->teams[0].main_player_object->character_id, game_state->battle->teams[1].main_player_object->character_id);
                for (int i = 0; i < 8; i++) {
                    printf("Cooldown #%d: %d frames remaining\n", i, game_state->battle->teams[0].main_player_object->skills[i].cooldown_remaining);
                }
                dump_characters(game_state);
                // save state
                // save_state(x);
            // }
            // if (just_pressed(VK_F8)) {
                // load_state(x);
                // load state
            // }
            }
            if (just_pressed(VK_F4)) {
                printf("dumping.... probably\n");
                save_state_json(game_state);
            }
            if (just_pressed(VK_F5)) load_state_json(game_state);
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

class MyAwesomeMod : public RC::CppUserModBase
{
public:
    MyAwesomeMod() : CppUserModBase()
    {
        ModName = STR("MyAwesomeMod");
        ModVersion = STR("1.0");
        ModDescription = STR("This is my awesome mod");
        ModAuthors = STR("UE4SS Team");
        // Do not change this unless you want to target a UE4SS version
        // other than the one you're currently building with somehow.
        //ModIntendedSDKVersion = STR("2.6");
        
        printf("What is Tonion cooking this time only God knows");
    }

    ~MyAwesomeMod() override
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
        return new MyAwesomeMod();
    }

    MY_AWESOME_MOD_API void uninstall_mod(RC::CppUserModBase* mod)
    {
        delete mod;
    }
}