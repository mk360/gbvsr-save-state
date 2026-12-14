set(TARGET SaveStateMod)

add_library(${TARGET} SHARED
    dllmain.cpp
    src/game.cpp
    src/native_addrs.cpp
    src/core/battle.cpp
    src/dump.cpp
)

target_include_directories(${TARGET} PRIVATE .)
target_link_libraries(${TARGET} PUBLIC UE4SS)

# Copy the DLL to the game's mod directory after building (optional, adjust path as needed)
add_custom_command(TARGET ${TARGET} POST_BUILD
 COMMAND cmake -E copy $<TARGET_FILE:${TARGET}> "E:/SteamLibrary/steamapps/common/Granblue Fantasy Versus Rising/RED/Binaries/Win64/Mods/rich_presence/dlls"
)