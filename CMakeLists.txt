cmake_minimum_required(VERSION 3.20)
project(GrooveCoasterDecomp LANGUAGES CXX)
# The classes keep the sizes and places they have in the original, so pointers must have 32 bits.
if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "This builds with Visual Studio for Win32 only: cmake --preset Win32")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_options(/fp:strict /EHsc /utf-8)

# The game: the decompiled code, and what port/ puts in the place of the cabinet.
file(GLOB game_source CONFIGURE_DEPENDS decomp/src/*.cpp)
list(FILTER game_source EXCLUDE REGEX "/(announcer|shell|drawlist)\\.cpp$") # lamps, memory and program class, draw list of the engine
file(GLOB port_source CONFIGURE_DEPENDS port/flow/*.cpp)
add_executable(gc471_arcade WIN32 ${game_source} ${port_source}
  port/library.cpp port/anim_movie.cpp port/anim_draw.cpp port/shader_compiler.cpp)
set_source_files_properties(${game_source} PROPERTIES COMPILE_OPTIONS
  "/W3;/permissive;/bigobj;/wd4005;/wd4018;/wd4065;/wd4101;/wd4244;/wd4267;/wd4305;/wd4805;/wd4838;/wd4996;/wd5043;/FI${CMAKE_CURRENT_SOURCE_DIR}/port/flow/prefix.h")
set_source_files_properties(${port_source} port/library.cpp port/anim_movie.cpp port/anim_draw.cpp port/shader_compiler.cpp
  PROPERTIES COMPILE_OPTIONS "/W4;/permissive-;/wd4100;/wd4201;/wd4456;/wd4459;/wd4996;/wd5043")
target_link_libraries(gc471_arcade PRIVATE bcrypt d3d9 d3dcompiler dinput8 dxguid dsound winmm user32 gdi32 ole32 shlwapi shell32 gdiplus dbghelp)
target_compile_options(gc471_arcade PRIVATE /Zi)                      # names in the crash log
target_link_options(gc471_arcade PRIVATE /DEBUG /OPT:REF /OPT:ICF /MAP)

# The PC edition: the same sources, with what stands between #ifdef PC_EDITION, and port/pc. gc471_arcade above stays
# the arcade game as it is.
file(GLOB pc_source CONFIGURE_DEPENDS port/pc/*.cpp)
set_source_files_properties(${pc_source} PROPERTIES COMPILE_OPTIONS "/DNOMINMAX;/W4;/permissive-;/wd4100;/wd4201;/wd4456;/wd4459;/wd4996;/wd5043")
get_target_property(arcade_source gc471_arcade SOURCES)
get_target_property(arcade_libraries gc471_arcade LINK_LIBRARIES)
add_executable(gc471_pc WIN32 ${arcade_source} ${pc_source})
target_compile_definitions(gc471_pc PRIVATE PC_EDITION)
target_link_libraries(gc471_pc PRIVATE ${arcade_libraries} avrt d3d11 delayimp dwmapi dxgi iphlpapi mfplat mfuuid normaliz winhttp ws2_32)
target_compile_options(gc471_pc PRIVATE /Zi)
target_link_options(gc471_pc PRIVATE /DEBUG /OPT:REF /OPT:ICF /MAP /PDBALTPATH:%_PDB%)  # no folder of the builder in the EXE
target_link_options(gc471_pc PRIVATE /DELAYLOAD:mfplat.dll)           # only for the music of custom songs, and missing on some editions of Windows

# Play.exe asks for the folders of the game data and starts the game.
add_executable(gc471_launcher WIN32 port/launcher.cpp port/launcher/launcher.rc port/mapper.rc)
set_target_properties(gc471_launcher PROPERTIES OUTPUT_NAME Play)
target_compile_options(gc471_launcher PRIVATE /W4 /permissive-)
target_link_libraries(gc471_launcher PRIVATE bcrypt ole32 shell32 user32 gdiplus gdi32 dinput8 dxguid shlwapi winhttp)

# Controls.exe sets controls.ini and keeps profiles. The game knows nothing of it.
add_executable(gc471_controls WIN32 port/mapper.cpp port/mapper.rc)
set_target_properties(gc471_controls PROPERTIES OUTPUT_NAME Controls)
set_source_files_properties(port/mapper.cpp PROPERTIES COMPILE_OPTIONS "/W4;/permissive-")
target_link_libraries(gc471_controls PRIVATE dinput8 dxguid comctl32 gdiplus gdi32 user32 ole32)

# A tool that plays the movies of the menus without the game.
add_executable(anim_view EXCLUDE_FROM_ALL port/anim_view.cpp port/anim_movie.cpp port/anim_draw.cpp)
target_link_libraries(anim_view PRIVATE d3dcompiler d3d9 user32 gdi32 gdiplus ole32)

# A software Direct3D 9 for tests without a display. Copy it beside a copy of
# the EXE. It has a folder of its own so that the real EXE never loads it.
add_library(soft9 SHARED EXCLUDE_FROM_ALL decomp/tests/soft9.cpp)
target_compile_options(soft9 PRIVATE /arch:AVX2)
target_link_libraries(soft9 PRIVATE user32 gdi32)
set_target_properties(soft9 PROPERTIES OUTPUT_NAME d3d9 ARCHIVE_OUTPUT_NAME soft9
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/soft9")

# A tool that measures how late sound and picture are, on the game's ways and on newer ones of Windows.
add_executable(delays WIN32 EXCLUDE_FROM_ALL port/delays.cpp)
set_target_properties(delays PROPERTIES OUTPUT_NAME Delays)
target_compile_options(delays PRIVATE /W4 /permissive- /wd4100 /wd4456 /wd4459 /wd4996)
target_link_libraries(delays PRIVATE avrt d3d9 d3d11 dxgi dsound dwmapi dxguid ole32 powrprof user32 gdi32 winmm)

# SongCheck.exe looks through custom songs without the game, for tests and for people who make songs.
add_executable(gc471_songcheck port/song_check.cpp)
set_target_properties(gc471_songcheck PROPERTIES OUTPUT_NAME SongCheck)
target_compile_options(gc471_songcheck PRIVATE /W4 /permissive-)
target_link_libraries(gc471_songcheck PRIVATE delayimp mfplat mfuuid ole32 shlwapi user32)
target_link_options(gc471_songcheck PRIVATE /DELAYLOAD:mfplat.dll)

# What the editor of custom songs does, from a command line, for tests.
add_executable(gc471_songmake EXCLUDE_FROM_ALL port/song_make.cpp)
set_target_properties(gc471_songmake PROPERTIES OUTPUT_NAME SongMake)
target_compile_options(gc471_songmake PRIVATE /W4 /permissive- /utf-8)
target_link_libraries(gc471_songmake PRIVATE delayimp mfplat mfreadwrite mfuuid ole32 shlwapi user32)
target_link_options(gc471_songmake PRIVATE /DELAYLOAD:mfplat.dll /DELAYLOAD:mfreadwrite.dll)

# The editor of custom songs. It lies beside Play.exe.
add_executable(gc471_editor WIN32 port/editor.cpp port/editor/editor.rc)
set_target_properties(gc471_editor PROPERTIES OUTPUT_NAME Editor)
target_compile_options(gc471_editor PRIVATE /W4 /permissive- /utf-8)
target_link_libraries(gc471_editor PRIVATE comdlg32 d2d1 delayimp dwrite gdi32 mfplat mfreadwrite mfuuid ole32 oleaut32 propsys shell32 shlwapi user32 uuid windowscodecs)
target_link_options(gc471_editor PRIVATE /DELAYLOAD:mfplat.dll /DELAYLOAD:mfreadwrite.dll)
