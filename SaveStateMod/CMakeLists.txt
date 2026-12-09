set(TARGET SaveStateMod)

include(FetchContent)
FetchContent_Declare(nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(nlohmann_json)

add_library(${TARGET} SHARED
    dllmain.cpp
    src/game.cpp
    src/native_addrs.cpp
    src/core/battle.cpp
    src/dump.cpp
    src/save_state_json.cpp
)

target_include_directories(${TARGET} PRIVATE .)
target_link_libraries(${TARGET} PUBLIC UE4SS)
target_link_libraries(${TARGET} PRIVATE nlohmann_json::nlohmann_json)

# Copy the DLL to the game's mod directory after building (optional, adjust path as needed)
add_custom_command(TARGET ${TARGET} POST_BUILD
 COMMAND cmake -E copy $<TARGET_FILE:${TARGET}> "E:/SteamLibrary/steamapps/common/Granblue Fantasy Versus Rising/RED/Binaries/Win64/Mods/rich_presence/dlls"
)