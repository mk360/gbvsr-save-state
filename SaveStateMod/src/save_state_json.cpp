#include "save_state_json.h"
#include <array>
#include <cstdint>
#include <cstring>
#include <format>
#include <fstream>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <nlohmann/json.hpp>
#include <DynamicOutput/DynamicOutput.hpp>
#include <vector>
#include <Unreal/UObjectGlobals.hpp>
#include <Unreal/UObject.hpp>
#include "core/battle.h"
#include <Unreal/UFunction.hpp>
#include <DynamicOutput/DynamicOutput.hpp>

using namespace RC;
using namespace RC::Unreal;

// UE 4.27: FVector is three floats.
struct FVectorF { float X, Y, Z; };

void print_pawn_locations()
{
    static UFunction* get_location = UObjectGlobals::StaticFindObject<UFunction*>(
        nullptr, nullptr, STR("/Script/Engine.Actor:K2_GetActorLocation"));
    if (!get_location)
    {
        Output::send(STR("[PawnPos] K2_GetActorLocation not found\n"));
        return;
    }

    std::vector<UObject*> pawns;
    UObjectGlobals::FindAllOf(STR("REDPawnPlayer"), pawns);

    for (UObject* pawn : pawns)
    {
        if (!pawn) continue;

        struct { FVectorF ReturnValue; } params{};   // layout of the function's parameters
        pawn->ProcessEvent(get_location, &params);

        Output::send(STR("[PawnPos] {} ({:p})  X={:.2f} Y={:.2f} Z={:.2f}\n"),
                     pawn->GetName(), static_cast<void*>(pawn),
                     params.ReturnValue.X, params.ReturnValue.Y, params.ReturnValue.Z);
    }
}

namespace
{
    using json = nlohmann::ordered_json; // keeps keys in insertion order, so the file stays readable

    constexpr const char* STATE_PATH = "test_state.json";
    constexpr int64_t STATE_VERSION = 1;
    constexpr int SIDE_COUNT = 2;
    constexpr int SKILL_COUNT = 8;
    constexpr int SKILL_FIELD_COUNT = 7;

    // Field order matches the Skill struct layout (+0x00 .. +0x18, one int32 each).
    constexpr std::array<const char*, SKILL_FIELD_COUNT> SKILL_FIELDS = {
        "id", "slot", "duration", "cooldown_remaining", "unk_10", "unk_14", "frames_since_use",
    };
    static_assert(sizeof(Skill) == SKILL_FIELD_COUNT * sizeof(int32_t));

    void log(std::string_view msg)
    {
        std::wstring wide(msg.begin(), msg.end()); // messages are ASCII only
        RC::Output::send(STR("[JsonState] {}\n"), wide);
    }

    // Reads an integer field; rejects missing keys, non-integers (incl. floats) and values outside int64.
    bool get_int(const json& obj, const char* key, int64_t& out, std::string& err, std::string_view where)
    {
        const auto it = obj.find(key);
        if (it == obj.end() || !it->is_number_integer())
        {
            err = std::format("{}: missing or non-integer \"{}\"", where, key);
            return false;
        }
        if (it->is_number_unsigned())
        {
            const auto u = it->get<uint64_t>();
            if (u > static_cast<uint64_t>(std::numeric_limits<int64_t>::max()))
            {
                err = std::format("{}: \"{}\" is out of range", where, key);
                return false;
            }
            out = static_cast<int64_t>(u);
        }
        else
        {
            out = it->get<int64_t>();
        }
        return true;
    }

    // Works with the FIELD properties: the getter returns TYPE&, so T is the field's real type.
    template <typename T>
    using storage_t = typename std::conditional_t<std::is_enum_v<T>, std::underlying_type<T>, std::type_identity<T>>::type;

    template <typename T>
    bool fits_in(const T&, int64_t value)
    {
        return std::in_range<storage_t<T>>(value);
    }

    template <typename T>
    void assign(T& dst, uint64_t value)
    {
        dst = static_cast<T>(static_cast<storage_t<T>>(value));
    }

    struct StagedCharacter
    {
        int64_t action_id = 0;
        int64_t slowdown_remaining = 0;
        int32_t position_x = 0;
        int32_t position_y = 0;
        int32_t meter = 0;
        int32_t hp = 0;
        int32_t gravity = 0;
        int32_t sprite_frame = 0;
        int32_t sprite_duration = 0;
        int32_t sprite_index = 0;
        char sprite_name[32]{};
        char action_name[32]{};
        std::array<int32_t, SKILL_COUNT * SKILL_FIELD_COUNT> skills{};
    };
} // namespace

// ==================================================================== save

bool save_state_json(AREDGameState_Battle* game_state)
{
    json root;
    root["version"] = STATE_VERSION;
    json characters = json::array();

    for (int t = 0; t < SIDE_COUNT; ++t)
    {
        auto* chr = game_state->battle->teams[t].main_player_object;
        if (!chr)
        {
            log(std::format("save failed: side {} has no character", t + 1));
            return false;
        }
        
        json c;
        c["side"] = t + 1;
        c["hp"] = chr->hp;
        c["meter"] = chr->meter;
        c["position_x"] = chr->get_position_x();
        c["position_y"] = chr->get_position_y();
        c["character_id"] = static_cast<int64_t>(chr->character_id);
        c["action_id"] = static_cast<int64_t>(chr->action_id);
        c["slowdown_remaining"] = static_cast<int64_t>(chr->slowdown_remaining);
        c["sprite_name"] = std::string(&chr->sprite_name[0], strnlen(&chr->sprite_name[0], 32));
        c["sprite_frame"] = chr->sprite_frame;
        c["sprite_index"] = chr->sprite_index;
        c["action_name"] = std::string(&chr->action_name[0], strnlen(&chr->action_name[0], 32));

        json skills = json::array();
        const auto* raw = reinterpret_cast<const uint8_t*>(&chr->skills[0]);
        for (int i = 0; i < SKILL_COUNT; ++i)
        {
            json sk;
            for (int f = 0; f < SKILL_FIELD_COUNT; ++f)
            {
                int32_t value;
                std::memcpy(&value, raw + (i * SKILL_FIELD_COUNT + f) * sizeof(int32_t), sizeof(value));
                sk[SKILL_FIELDS[f]] = value;
            }
            skills.push_back(std::move(sk));
        }
        c["skills"] = std::move(skills);
        characters.push_back(std::move(c));
    }
    root["characters"] = std::move(characters);

    const std::string out = root.dump(2) + "\n";

    std::ofstream file(STATE_PATH, std::ios::binary | std::ios::trunc);
    if (!file)
    {
        log(std::format("save failed: cannot open {} for writing", STATE_PATH));
        return false;
    }
    file.write(out.data(), static_cast<std::streamsize>(out.size()));
    if (!file)
    {
        log(std::format("save failed: error while writing {}", STATE_PATH));
        return false;
    }

    log(std::format("saved to {} ({} bytes)", STATE_PATH, out.size()));
    return true;
}

// ==================================================================== load

bool load_state_json(AREDGameState_Battle* game_state)
{
    std::ifstream file(STATE_PATH, std::ios::binary);
    if (!file)
    {
        log(std::format("load failed: cannot open {}", STATE_PATH));
        return false;
    }

    json root;
    try
    {
        root = json::parse(file);
    }
    catch (const json::parse_error& e)
    {
        log(std::string("load failed: invalid JSON: ") + e.what());
        return false;
    }

    if (!root.is_object())
    {
        log("load failed: top level is not an object");
        return false;
    }

    std::string err;
    int64_t version = 0;
    if (!get_int(root, "version", version, err, "root"))
    {
        log("load failed: " + err);
        return false;
    }
    if (version != STATE_VERSION)
    {
        log(std::format("load failed: unsupported version {} (expected {})", version, STATE_VERSION));
        return false;
    }

    const auto characters = root.find("characters");
    if (characters == root.end() || !characters->is_array() || characters->size() != SIDE_COUNT)
    {
        log(std::format("load failed: \"characters\" must be an array of {} entries", SIDE_COUNT));
        return false;
    }

    // ---- validate everything and stage the values; nothing is written until all checks pass
    std::array<StagedCharacter, SIDE_COUNT> staged{};

    for (int t = 0; t < SIDE_COUNT; ++t)
    {
        const std::string where = std::format("characters[{}]", t);
        const json& c = (*characters)[t];
        if (!c.is_object())
        {
            log("load failed: " + where + " is not an object");
            return false;
        }

        auto* chr = game_state->battle->teams[t].main_player_object;
        if (!chr)
        {
            log(std::format("load failed: side {} has no character", t + 1));
            return false;
        }

        int64_t side = 0, character_id = 0;
        auto& s = staged[t];
        if (!get_int(c, "side", side, err, where) ||
            !get_int(c, "character_id", character_id, err, where) ||
            !get_int(c, "action_id", s.action_id, err, where) ||
            !get_int(c, "slowdown_remaining", s.slowdown_remaining, err, where)
            // !get_int(c, "position_x", s.position_x, err, where) ||
            // !get_int(c, "position_y", s.position_y, err, where)
        )
        {
            log("load failed: " + err);
            return false;
        }

        if (side != t + 1)
        {
            log(std::format("load failed: {} has side {} (expected {})", where, side, t + 1));
            return false;
        }
        if (character_id != static_cast<int64_t>(chr->character_id))
        {
            log(std::format("load failed: side {} character changed (file id {}, current id {})",
                            t + 1, character_id, static_cast<int64_t>(chr->character_id)));
            return false;
        }
        if (!fits_in(chr->action_id, s.action_id) || !fits_in(chr->slowdown_remaining, s.slowdown_remaining))
        {
            log("load failed: " + where + ": action_id or slowdown_remaining out of range for its field type");
            return false;
        }

        const auto skills = c.find("skills");
        const int32_t position_x = c.at("position_x");
        const int32_t position_y = c.at("position_y");
        const int32_t meter = c.at("meter");
        s.position_x = position_x;
        s.position_y = position_y;
        s.hp = c.at("hp");
        memset(s.sprite_name, 0, sizeof(s.sprite_name));
        const std::string& sprite_name = c.find("sprite_name")->get_ref<const std::string&>();
        memcpy(s.sprite_name, sprite_name.data(), sprite_name.size());
         const std::string& action_name = c.find("action_name")->get_ref<const std::string&>();
        memcpy(s.action_name, action_name.data(), action_name.size());
        s.meter = meter;
        if (skills == c.end() || !skills->is_array() || skills->size() != SKILL_COUNT)
        {
            log(std::format("load failed: {}.skills must be an array of {} entries", where, SKILL_COUNT));
            return false;
        }

        for (int i = 0; i < SKILL_COUNT; ++i)
        {
            const std::string skill_where = std::format("{}.skills[{}]", where, i);
            const json& sk = (*skills)[i];
            if (!sk.is_object())
            {
                log("load failed: " + skill_where + " is not an object");
                return false;
            }
            for (int f = 0; f < SKILL_FIELD_COUNT; ++f)
            {
                int64_t value = 0;
                if (!get_int(sk, SKILL_FIELDS[f], value, err, skill_where))
                {
                    log("load failed: " + err);
                    return false;
                }
                if (!std::in_range<int32_t>(value))
                {
                    log(std::format("load failed: {}.{} = {} does not fit in int32", skill_where, SKILL_FIELDS[f], value));
                    return false;
                }
                s.skills[i * SKILL_FIELD_COUNT + f] = static_cast<int32_t>(value);
            }
        }
    }

    // ---- write
    for (int t = 0; t < SIDE_COUNT; ++t)
    {
        auto* chr = game_state->battle->teams[t].main_player_object;
        const auto& s = staged[t];

        assign(chr->action_id, s.action_id);
        assign(chr->slowdown_remaining, s.slowdown_remaining);
        std::memcpy(&chr->skills[0], s.skills.data(), sizeof(s.skills));
        printf("loaded position x: %d\n", s.position_x);
        printf("loaded position y: %d\n", s.position_y);
        assign(chr->offfset_x, s.position_x);
        assign(chr->offfset_y, s.position_y);
        assign(chr->meter, s.meter);
        assign(chr->hp, s.hp);
        assign(chr->sprite_index, s.sprite_index);
        assign(chr->sprite_frame, s.sprite_frame);
    }

    log(std::format("loaded from {}", STATE_PATH));
    return true;
}