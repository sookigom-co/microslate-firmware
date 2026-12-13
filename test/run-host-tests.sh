#!/bin/sh
# Build and run every host test here, with the local g++ (no device, no PlatformIO, no network). CI runs this too.
# The run-on-hinton.sh scripts in each folder run the same suites on a build server.
# Usage (from the repo root):  sh test/run-host-tests.sh
set -e
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
CXX="${CXX:-g++}"
FLAGS="-std=c++17 -Wall -Wextra -g -fsanitize=address,undefined"

run() {   # name, then the compiler arguments
  name=$1
  shift
  echo "== $name"
  $CXX $FLAGS "$@" -o "$out/$name"
  "$out/$name"
}

run button -I src test/button/test_button_latch.cpp src/button_latch.cpp
run bluetooth -I src test/bluetooth/test_bluetooth_device_list.cpp src/bluetooth_device_list.cpp src/small_json.cpp
run editor_layout -O1 -I src test/editor/test_layout.cpp src/editor_layout.cpp
run editor_history -O1 -I src test/editor/test_history.cpp src/edit_history.cpp src/hangul_ime.cpp
run editor_text -O1 -I test/editor/stubs -I src test/editor/test_text_editor.cpp src/editor_layout.cpp \
  src/edit_history.cpp src/hangul_ime.cpp
run editor_note_format -O1 -I src test/editor/test_note_format.cpp src/note_format.cpp
run font -I lib/EpdFont -I lib/Utf8 test/font/test_font_fallback.cpp lib/EpdFont/EpdFont.cpp lib/EpdFont/EpdFontFamily.cpp lib/Utf8/Utf8.cpp
run utf8 -I lib/Utf8 -I src test/font/test_utf8.cpp lib/Utf8/Utf8.cpp src/editor_layout.cpp
run hangul -I src test/hangul/test_hangul_ime.cpp src/hangul_ime.cpp
run i18n -Wno-bidi-chars -I src -I lib/EpdFont -I lib/Utf8 test/i18n/test_i18n.cpp src/i18n.cpp lib/EpdFont/EpdFont.cpp \
  lib/EpdFont/EpdFontFamily.cpp lib/Utf8/Utf8.cpp src/transfer/transfer_rules.cpp
run hid -I lib/HidCore test/hid/test_hid_core.cpp lib/HidCore/HidCore.cpp
run keymap -I lib/Keymap test/keymap/test_keymap.cpp lib/Keymap/Keymap.cpp
run radio -I src test/radio/test_radio_rules.cpp
run sleep -I src/sleep test/sleep/test_sleep.cpp src/sleep/sleep_rules.cpp src/i18n.cpp
run spell -O1 -I src test/spell/test_spell.cpp src/spell/spell_dict.cpp
run transfer -I src/transfer test/transfer/test_transfer.cpp src/transfer/transfer_rules.cpp
run update -I src/update test/update/test_update_rules.cpp src/update/update_rules.cpp
run wifi -I src test/wifi/test_wifi_store.cpp src/wifi_store.cpp src/small_json.cpp
sync_src="$(ls src/sync/sync_*.cpp src/sync/onedrive*.cpp src/sync/google_drive*.cpp src/sync/dropbox*.cpp) src/i18n.cpp"
for t in test/sync/test_*.cpp; do
  # shellcheck disable=SC2086
  run "sync_$(basename "$t" .cpp)" -Wno-unused-parameter -I src/sync -I test/sync "$t" $sync_src
done
echo "All host tests passed."
