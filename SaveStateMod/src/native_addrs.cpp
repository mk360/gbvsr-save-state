#include "native_addrs.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

#include <cstdint>
#include <DynamicOutput/DynamicOutput.hpp>
#include <Unreal/UObjectGlobals.hpp>
#include <Unreal/UFunction.hpp>

using namespace RC;
using namespace RC::Unreal;

void print_native_addresses()
{
    const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    Output::send(STR("[NativeAddrs] module base = 0x{:X}\n"), base);

    // Add or remove UFunction paths here.
    const auto functions = {
        STR("/Script/RED.REDWidgetBattleHUD_AbilityGauge:UpdateGaugeValue"),
        STR("/Script/RED.REDWidgetBattleHUD_Top:UpdateAbilityGaugeValues"),
        STR("/Script/RED.REDWidgetBattleHUD_RPG:UpdateAbilityGaugeValues"),
        STR("/Script/RED.REDPawn:GetHitPointRate"),
        STR("/Script/RED.REDPawn:GetTensionRate"),
    };

    for (const auto* path : functions)
    {
        auto* fn = UObjectGlobals::StaticFindObject<UFunction*>(nullptr, nullptr, path);
        if (!fn)
        {
            Output::send(STR("[NativeAddrs] not found: {}\n"), path);
            continue;
        }

        const auto thunk = reinterpret_cast<std::uintptr_t>(fn->GetFunc());
        if (thunk == 0)
        {
            Output::send(STR("[NativeAddrs] {} has no native function\n"), path);
            continue;
        }

        Output::send(STR("[NativeAddrs] {}\n    thunk = 0x{:X}  (exe+0x{:X})\n"),
                     path, thunk, thunk - base);
    }
}