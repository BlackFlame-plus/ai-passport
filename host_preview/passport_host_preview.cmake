# Passport OS host-preview recipe (owned by this tree).
# passport-os-devtools includes this file when PASSPORT_PROJECT_ROOT points here.
#
# Edit this list to change what DevTools compiles for preview.
# Do not put application sources into the DevTools repo.

if(NOT DEFINED PASSPORT_PROJECT_ROOT OR PASSPORT_PROJECT_ROOT STREQUAL "")
  message(FATAL_ERROR "PASSPORT_PROJECT_ROOT required before including passport_host_preview.cmake")
endif()

set(_P "${PASSPORT_PROJECT_ROOT}")
set(_HP "${_P}/host_preview")

# Gzip phone_setup.html the same way the device build does (mtime 0).
set(_PHONE_HTML "${_P}/main/apps/home/phone_setup.html")
set(_PHONE_GZ_DIR "${_HP}/.cache")
set(_PHONE_GZ "${_PHONE_GZ_DIR}/phone_setup.html.gz")
file(MAKE_DIRECTORY "${_PHONE_GZ_DIR}")
find_package(Python3 COMPONENTS Interpreter REQUIRED)
add_custom_command(
  OUTPUT "${_PHONE_GZ}"
  COMMAND "${Python3_EXECUTABLE}" -c
          "import gzip,sys;open(sys.argv[2],'wb').write(gzip.compress(open(sys.argv[1],'rb').read(),9,mtime=0))"
          "${_PHONE_HTML}" "${_PHONE_GZ}"
  DEPENDS "${_PHONE_HTML}"
  VERBATIM
  COMMENT "host_preview: gzip phone_setup.html"
)
add_custom_target(host_preview_phone_setup_gz DEPENDS "${_PHONE_GZ}")

set(PASSPORT_HOST_PREVIEW_SOURCES
  # Host-only shims (still this repo)
  "${_HP}/shims/character_embed_host.c"
  "${_HP}/shims/home_network_shims.c"
  "${_HP}/shims/passport_muse_shim.c"
  "${_HP}/shims/bsp_audio_shim.c"
  "${_HP}/shims/game_audio_shim.c"
  "${_HP}/shims/wifi_picker_shim.cc"
  "${_HP}/shims/grok_config_shim.c"
  "${_HP}/shims/phone_assets_host.c"
  "${_HP}/shims/host_preview_setup.cc"
  # Apps not yet listed below (radio/voice/xiaozhi/muse/netease)
  "${_HP}/shims/registry_placeholders.cc"

  # Boot ? home
  "${_P}/main/boot_splash.c"
  "${_P}/main/launcher/launcher.cc"
  "${_P}/main/launcher/app_registry.cc"
  "${_P}/main/launcher/wifi_setup.cc"
  "${_P}/main/launcher/network_diagnostics.cc"
  "${_P}/main/launcher/timer_resume.cc"
  "${_P}/main/launcher/settings.cc"
  "${_P}/main/launcher/power.cc"
  "${_P}/main/launcher/system_overlay.cc"

  "${_P}/main/apps/home/app_home.cc"
  "${_P}/main/apps/home/home_profile.c"
  "${_P}/main/apps/home/home_clock.c"
  "${_P}/main/apps/home/home_upload.cc"
  "${_P}/main/apps/home/character/character_catalog.c"
  "${_P}/main/apps/home/character/character_pack.c"
  "${_P}/main/apps/home/character/character_player.c"
  "${_P}/main/apps/home/character/character_png.c"
  "${_P}/main/apps/home/character/home_layout.c"
  "${_P}/main/apps/home/character/home_triggers.c"
  "${_P}/main/apps/home/character/miniz/miniz_tinfl.c"

  # Local UI apps (no cloud/media stack required)
  "${_P}/main/apps/games/app_games.cc"
  "${_P}/main/apps/game/game_core.c"
  "${_P}/main/apps/game/app_game.cc"
  "${_P}/main/apps/game/tetris_core.c"
  "${_P}/main/apps/game/app_tetris.cc"
  "${_P}/main/apps/sound_jump/jump_core.c"
  "${_P}/main/apps/sound_jump/jump_voice.c"
  "${_P}/main/apps/sound_jump/app_sound_jump.cc"
  "${_P}/main/apps/stopwatch/stopwatch_core.c"
  "${_P}/main/apps/stopwatch/app_stopwatch.cc"
  "${_P}/main/apps/pomodoro/pomodoro_core.c"
  "${_P}/main/apps/pomodoro/app_pomodoro.cc"
  "${_P}/main/apps/pomodoro/pomodoro_font_20.c"
  "${_P}/main/apps/pomodoro/pomodoro_digits_48.c"
  "${_P}/main/apps/reminders/reminder_core.cc"
  "${_P}/main/apps/reminders/reminder_service.cc"
  "${_P}/main/apps/reminders/app_reminders.cc"
  "${_P}/main/apps/lists/list_service.cc"
  "${_P}/main/apps/lists/app_lists.cc"

  "${_P}/main/apps/voice/time_sync.c"
  "${_P}/main/apps/voice/nvs_settings.c"
  "${_P}/main/ui/ui_pixel.c"
  "${_P}/main/fonts/buddy_font_16.c"
  "${_P}/main/fonts/ui_font_20.c"
  "${_P}/main/fonts/ui_digits_32.c"

  # Host cJSON (same vendor tree the unit tests use)
  "${_P}/tests/vendor/cjson/cJSON.c"
)

set(PASSPORT_HOST_PREVIEW_INCLUDE_DIRS
  "${_HP}/include"
  "${_P}/components/passport_muse/include"
  "${_P}/components/esp-wifi-connect/include"
  "${_P}/main"
  "${_P}/main/ui"
  "${_P}/main/fonts"
  "${_P}/main/launcher"
  "${_P}/main/apps"
  "${_P}/main/apps/home"
  "${_P}/main/apps/home/character"
  "${_P}/main/apps/home/character/miniz"
  "${_P}/main/apps/voice"
  "${_P}/main/apps/xiaozhi"
  "${_P}/main/apps/game"
  "${_P}/main/apps/games"
  "${_P}/main/apps/pomodoro"
  "${_P}/main/apps/stopwatch"
  "${_P}/main/apps/reminders"
  "${_P}/main/apps/lists"
  "${_P}/main/apps/sound_jump"
  "${_P}/tests/vendor/cjson"
)

set(PASSPORT_HOST_PREVIEW_DEFINITIONS
  SPIFFS_BASE="/storage"
  PASSPORT_HOST_PREVIEW=1
)

# Exposed so DevTools CMake can depend on the gzipped page before linking.
set(PASSPORT_HOST_PREVIEW_EXTRA_TARGETS host_preview_phone_setup_gz)
set(PASSPORT_HOST_PREVIEW_PHONE_SETUP_GZ "${_PHONE_GZ}")
