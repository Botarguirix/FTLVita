cmake_minimum_required(VERSION 3.16)
project(ftlpsp C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

add_compile_options(-Wall -Wextra
  $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
  $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>)

set(GAME_SRC
  src/main.cpp
  src/core/pak.cpp
  src/core/sha256.cpp
  src/core/owner.cpp
  src/core/xml.cpp
  src/core/memstat.cpp
  src/core/str.cpp
  src/gfx/debug_text.cpp
  src/gfx/texture.cpp
  src/gfx/texture_cache.cpp
  src/gfx/font.cpp
  src/gfx/font_ttf.cpp
  src/data/achievements.cpp
  src/data/anims.cpp
  src/data/blueprints.cpp
  src/data/events.cpp
  src/data/names.cpp
  src/data/ship_layout.cpp
  src/data/text_db.cpp
  src/game/achievements.cpp
  src/game/battle.cpp
  src/game/enemy_gen.cpp
  src/game/profile.cpp
  src/game/run.cpp
  src/game/sector_tree.cpp
  src/game/ship_state.cpp
  src/game/ship_view.cpp
  src/ui/hybrid_input.cpp
  src/ui/touch.cpp
  src/ui/settings.cpp
  src/ui/power_hud.cpp
  src/ui/run_ui.cpp
  src/ui/store_ui.cpp
  src/ui/ship_screen.cpp
  src/ui/credits.cpp
  src/ui/item_info.cpp
  src/ui/skin.cpp
  src/ui/gameover_ui.cpp
  src/ui/score_ui.cpp
  src/ui/hangar.cpp
  src/gfx/button_icons.cpp
  src/audio/audio.cpp
)
# src/third_party/stb_vorbis.c is used only by the converter's audio helper (tools/native).

if(PSP)
  add_executable(ftlpsp ${GAME_SRC} src/platform/psp/platform_psp.cpp)
  target_include_directories(ftlpsp PRIVATE src)
  # RAM test builds: -DFTLPSP_HEAP_LIMIT_KB=16384 leaves only that much heap (PSP-1000 simulation).
  set(FTLPSP_HEAP_LIMIT_KB 0 CACHE STRING "Cap the heap to this many KB (0 = all)")
  target_compile_definitions(ftlpsp PRIVATE FTLPSP_HEAP_LIMIT_KB=${FTLPSP_HEAP_LIMIT_KB})
  # FPU traps (crash on divide-by-zero / invalid op, no log): on for test builds, off for Release.
  if(CMAKE_BUILD_TYPE MATCHES "^(Release|MinSizeRel)$")
    set(_fpu_default OFF)
  else()
    set(_fpu_default ON)
  endif()
  option(FTLPSP_FPU_TRAPS "Keep PSP FPU exception traps enabled (default: off in Release builds)" ${_fpu_default})
  target_compile_definitions(ftlpsp PRIVATE FTLPSP_FPU_TRAPS=$<BOOL:${FTLPSP_FPU_TRAPS}>)
  target_link_libraries(ftlpsp PRIVATE pspgu pspge pspdisplay pspctrl psprtc pspaudio psputility psppower pspdebug pspsdk z)
  # XMB art: made locally by tools/pbp_art.py into local/ (gitignored, never committed).
  set(PBP_ART "")
  if(EXISTS "${CMAKE_SOURCE_DIR}/local/ICON0.PNG")
    list(APPEND PBP_ART ICON_PATH "${CMAKE_SOURCE_DIR}/local/ICON0.PNG")
  endif()
  if(EXISTS "${CMAKE_SOURCE_DIR}/local/PIC1.PNG")
    list(APPEND PBP_ART BACKGROUND_PATH "${CMAKE_SOURCE_DIR}/local/PIC1.PNG")
  endif()
  if(EXISTS "${CMAKE_SOURCE_DIR}/local/SND0.AT3")
    list(APPEND PBP_ART MUSIC_PATH "${CMAKE_SOURCE_DIR}/local/SND0.AT3")
  endif()
  create_pbp_file(
    TARGET ftlpsp
    TITLE "FTL: Faster Than Light"
    VERSION 00.01
    ${PBP_ART}
    # Relocatable PRX: a static ELF must load at 0x08804000 and failed to boot on a PSP-2000
    # (ARK-5 cIPL, 6.61). MEMSIZE 1 asks for the full user memory (pspdev default is 2).
    MEMSIZE 1
    BUILD_PRX
  )
elseif(VITASDK)
  # PS Vita (VitaSDK toolchain): vitaGL fixed function, data in ux0:data/FTLPSP/ (README "PS Vita").
  include("${VITASDK}/share/vita.cmake" REQUIRED)
  # On-device converter (first launch: ftl.dat + game exe -> FTLPSP.PAK, same output as tools/convert.py --hd).
  set(VITA_CONVERT_SRC src/convert/convert_run.cpp src/convert/convert_mem.cpp src/convert/convert_img.cpp src/convert/convert_dat.cpp
      tools/native/ftlaudio.c)
  add_executable(ftlpsp_vita ${GAME_SRC} src/platform/vita/platform_vita.cpp ${VITA_CONVERT_SRC})
  target_include_directories(ftlpsp_vita PRIVATE src)
  target_compile_options(ftlpsp_vita PRIVATE -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard)
  target_link_libraries(ftlpsp_vita PRIVATE
    vitaGL vitashark SceShaccCgExt mathneon taihen_stub SceShaccCg_stub
    z m
    SceGxm_stub SceKernelDmacMgr_stub SceCommonDialog_stub SceAppUtil_stub SceIme_stub ScePower_stub
    SceLibKernel_stub SceKernelThreadMgr_stub SceProcessmgr_stub SceSysmodule_stub
    SceDisplay_stub SceCtrl_stub SceTouch_stub SceAudio_stub SceAppMgr_stub SceIofilemgr_stub
    pthread)
  target_link_options(ftlpsp_vita PRIVATE -Wl,--gc-sections)
  # vita-elf-create appends its import tables (~3.5 KB, more with more imports) right after the code
  # segment. The default script starts the data segment at the next 64 KB boundary, so a build whose
  # code ends within that distance of the boundary gets them written over its data and the tool
  # crashes (0xC0000374). Same script, with at least 16 KB of room before the data segment.
  execute_process(COMMAND ${CMAKE_LINKER} --verbose OUTPUT_VARIABLE VITA_LD_VERBOSE)
  string(REGEX MATCH "=+\n(.*)\n=+" _ "${VITA_LD_VERBOSE}")
  set(VITA_LD "${CMAKE_MATCH_1}")
  string(REPLACE "DATA_SEGMENT_ALIGN (0x10000, 0x10000)" "ALIGN(. + 0x4000, 0x10000)" VITA_LD "${VITA_LD}")
  string(REPLACE ". = DATA_SEGMENT_RELRO_END (0, .);" "" VITA_LD "${VITA_LD}")
  string(REPLACE ". = DATA_SEGMENT_END (.);" "" VITA_LD "${VITA_LD}")
  if(NOT VITA_LD MATCHES "ALIGN\\(\\. \\+ 0x4000")
    message(FATAL_ERROR "vita link script: DATA_SEGMENT_ALIGN not found in the default script")
  endif()
  file(WRITE ${CMAKE_BINARY_DIR}/vita_gap.ld "${VITA_LD}")
  target_link_options(ftlpsp_vita PRIVATE -Wl,-T,${CMAKE_BINARY_DIR}/vita_gap.ld)
  vita_create_self(eboot.bin ftlpsp_vita UNSAFE)
  # MODS > Font: the 15 OFL fonts of res/fuentes/ (licences in res/fuentes/licencias/) as app0:fuentes/.
  file(GLOB VITA_FONTS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/res/fuentes/*.ttf)
  set(VITA_FONT_FILES "")
  foreach(f ${VITA_FONTS})
    get_filename_component(fn ${f} NAME)
    list(APPEND VITA_FONT_FILES FILE ${f} fuentes/${fn})
  endforeach()
  # LiveArea art (optional, the user's own files in local/livearea/, never committed).
  set(VITA_ART "")
  option(FTLPSP_LIVEAREA "Include the LiveArea art from local/livearea/ when present (personal builds; never publish)" ON)
  if(FTLPSP_LIVEAREA AND EXISTS "${CMAKE_SOURCE_DIR}/local/livearea/icon0.png")
    set(LA ${CMAKE_SOURCE_DIR}/local/livearea)
    set(VITA_ART FILE ${LA}/icon0.png sce_sys/icon0.png
      FILE ${LA}/pic0.png sce_sys/pic0.png
      FILE ${LA}/bg0.png sce_sys/livearea/contents/bg0.png
      FILE ${LA}/startup.png sce_sys/livearea/contents/startup.png
      FILE ${LA}/template.xml sce_sys/livearea/contents/template.xml)
  endif()
  vita_create_vpk(FTLVita.vpk FTLP00001 eboot.bin VERSION 00.09 NAME "FTL Vita"
    ${VITA_ART}
    ${VITA_FONT_FILES}
    FILE ${CMAKE_SOURCE_DIR}/res/fuentes/licencias fuentes/licencias)
else()
  find_package(SDL2 REQUIRED)
  find_package(ZLIB REQUIRED)
  add_executable(ftlpsp_desktop ${GAME_SRC} src/platform/sdl/platform_sdl.cpp)
  target_include_directories(ftlpsp_desktop PRIVATE src)
  target_compile_definitions(ftlpsp_desktop PRIVATE FTLPSP_DESKTOP)  # enables FTLPSP_SKIP_OWNER_CHECK
  target_link_libraries(ftlpsp_desktop PRIVATE SDL2::SDL2 ZLIB::ZLIB)

  option(FTLPSP_ASAN "Enable AddressSanitizer/UBSan on desktop" ON)
  if(FTLPSP_ASAN)
    target_compile_options(ftlpsp_desktop PRIVATE -fsanitize=address,undefined)
    target_link_options(ftlpsp_desktop PRIVATE -fsanitize=address,undefined)
  endif()

  enable_testing()
  add_executable(unit_tests tests/test_main.cpp tests/test_audio_clock.cpp tests/test_sim.cpp tests/test_crew.cpp src/core/xml.cpp src/core/str.cpp src/core/pak.cpp src/core/sha256.cpp src/core/owner.cpp tests/test_owner.cpp
    tests/test_combat.cpp tests/test_run.cpp tests/test_run_fixes.cpp tests/test_ship_screen.cpp tests/test_progression.cpp tests/test_score.cpp tests/test_sector_tree.cpp src/game/ship_state.cpp src/game/battle.cpp src/game/enemy_gen.cpp
    src/game/run.cpp src/game/sector_tree.cpp src/data/events.cpp src/data/text_db.cpp src/data/names.cpp
    src/data/ship_layout.cpp src/data/blueprints.cpp tests/test_platform_stub.cpp
    tests/test_meta.cpp src/game/profile.cpp src/game/achievements.cpp src/data/achievements.cpp
    src/ui/hybrid_input.cpp)
  target_include_directories(unit_tests PRIVATE src)
  target_link_libraries(unit_tests PRIVATE ZLIB::ZLIB)
  target_compile_options(unit_tests PRIVATE -fsanitize=address,undefined)
  target_link_options(unit_tests PRIVATE -fsanitize=address,undefined)
  add_test(NAME unit_tests COMMAND unit_tests)

  set(FTLPSP_PYTHON "${CMAKE_SOURCE_DIR}/bin/python" CACHE FILEPATH "Python (venv) for tool tests")
  if(EXISTS "${FTLPSP_PYTHON}")
    add_test(NAME converter_tests COMMAND "${FTLPSP_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tests/test_img.py")
    add_test(NAME converter_owner_tests COMMAND "${FTLPSP_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tests/test_owner.py")
    add_test(NAME converter_audio_tests COMMAND "${FTLPSP_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tests/test_audio.py")
    add_test(NAME converter_e2e_tests COMMAND "${FTLPSP_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tests/test_convert.py")
  endif()
endif()
